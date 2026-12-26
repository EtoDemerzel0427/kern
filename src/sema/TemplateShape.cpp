//===--- TemplateShape.cpp - Types written in templates, compared ---------===//

#include "sema/TemplateShape.h"
#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/TypeRepr.h"
#include "lex/Lexer.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// More aliases inside one another than this and the outer one is not
/// written out.
constexpr unsigned MaxDepth = 512;

const Expr *withoutParens(const Expr *E) {
  while (const auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  return E;
}

/// The name R is, if it is nothing but a name: "Ts" or the value "Is".
llvm::StringRef namesOnly(const TypeRepr *R) {
  if (const auto *Named = dyn_cast<NamedTypeRepr>(R))
    return Named->getQualifier().empty() && !Named->hasTemplateArgs() &&
                   !Named->getOuter() && !Named->isConst()
               ? Named->getName()
               : llvm::StringRef();
  if (const auto *Value = dyn_cast<ValueTypeRepr>(R))
    if (const auto *Ref = dyn_cast<DeclRefExpr>(withoutParens(Value->getValue())))
      return Ref->getQualifier().empty() && !Ref->hasTemplateArgs()
                 ? Ref->getName()
                 : llvm::StringRef();
  return {};
}

} // namespace

std::string ShapeBuilder::keyOf(const Shape *S) {
  std::string Key;
  llvm::raw_string_ostream(Key) << static_cast<const void *>(S);
  return Key;
}

void ShapeBuilder::addParams(const Shape *S,
                             llvm::SmallVectorImpl<unsigned> &Out) {
  if (S->K == Shape::Param)
    Out.push_back(S->Index);
  if (S->K == Shape::Value || S->K == Shape::Decltype)
    Out.append(S->Packs.begin(), S->Packs.end());
  for (const Shape *K : S->Kids)
    addParams(K, Out);
}

void ShapeBuilder::setText(Shape &S, const Expr *E, const Env &Names) {
  S.Text = tokens(E, Names);
  for (const auto &[IsName, Text] : Tokens.find(E)->second)
    if (auto It = IsName ? Names.find(Text) : Names.end(); It != Names.end())
      for (const Shape *For : It->second.Shapes)
        addParams(For, S.Packs);
}

const Shape *ShapeBuilder::of(QualType T) {
  Shape S;
  S.Const = T.isConst();
  if (const auto *B = dyn_cast<BuiltinType>(T.getType())) {
    S.K = Shape::Builtin;
    S.Index = unsigned(B->getBuiltinKind());
  } else if (T->isPointer()) {
    S.K = Shape::Pointer;
    S.Kids.push_back(of(T->getPointee()));
  } else if (T->isReference()) {
    S.K = Shape::Reference;
    S.Flag = T->isRValueReference();
    S.Kids.push_back(of(T->getReferent()));
  } else if (const auto *F = dyn_cast<FunctionType>(T.getType())) {
    S.K = Shape::Function;
    S.Flag = F->isVariadic();
    S.Kids.push_back(of(F->getReturnType()));
    for (QualType P : F->getParams())
      S.Kids.push_back(of(P));
  } else if (T->isEnum()) {
    S.K = Shape::Named;
    S.D = T->getEnumDecl();
  } else if (T->isRecord()) {
    const RecordDecl *R = T->getRecordDecl();
    S.K = Shape::Named;
    S.D = R;
    if (const TemplateDecl *Of = R->getTemplate()) {
      S.D = Of;
      S.Flag = true;
      for (const TemplateArg &A : R->getTemplateArgs()) {
        if (!A.IsValue) {
          S.Kids.push_back(of(A.Ty));
          continue;
        }
        Shape V;
        V.K = Shape::Value;
        V.Text = toString(A);
        S.Kids.push_back(intern(std::move(V)));
      }
    }
  } else {
    S.K = Shape::Unresolved;
    S.Text = toString(T);
  }
  return intern(std::move(S));
}

const Shape *ShapeBuilder::intern(Shape S) {
  std::string Key;
  llvm::raw_string_ostream OS(Key);
  OS << unsigned(S.K) << (S.Const ? 'c' : '-') << (S.Flag ? 'f' : '-')
     << S.Index << ':' << static_cast<const void *>(S.D) << ':' << S.Text.size()
     << ':' << S.Text << '[';
  for (unsigned P : S.Packs)
    OS << P << ',';
  OS << "](";
  for (const Shape *K : S.Kids)
    OS << static_cast<const void *>(K) << ',';
  OS << ')';
  auto [It, New] = Interned.try_emplace(Key);
  if (New)
    It->second = std::make_unique<Shape>(std::move(S));
  return It->second.get();
}

const Shape *ShapeBuilder::withConst(const Shape *S, bool Const) {
  // A reference is never const itself.
  if (S->Const == Const || S->K == Shape::Reference)
    return S;
  Shape Copy = *S;
  Copy.Const = Const;
  return intern(std::move(Copy));
}

const Shape *ShapeBuilder::failed() {
  Failed = true;
  Shape S;
  S.K = Shape::Unresolved;
  return intern(std::move(S));
}

const ShapeBuilder::Env &ShapeBuilder::paramsOf(const TemplateDecl *T) {
  std::unique_ptr<Env> &Slot = Params[T];
  if (Slot)
    return *Slot;
  Slot = std::make_unique<Env>();
  Env &Names = *Slot; // the map may grow below
  for (size_t I = 0; I != T->getParams().size(); ++I) {
    Shape P;
    P.K = Shape::Param;
    P.Index = unsigned(I);
    if (const TypeRepr *Ty = T->getParams()[I].ValueType) {
      P.Flag = true;
      P.Kids.push_back(of(Ty, Names, T->getModule(), T->getFile()));
    }
    Names[T->getParams()[I].Name].Shapes.push_back(intern(std::move(P)));
  }
  return Names;
}

const Shape *ShapeBuilder::of(const TypeRepr *R, const TemplateDecl *T) {
  auto [It, New] = Written.try_emplace({R, T}, nullptr);
  if (New) {
    const RecordDecl *Around = std::exchange(Within, T->getOuterClass());
    const RecordDecl *Before = std::exchange(First, MemberOf.lookup(T));
    const Shape *S = of(R, paramsOf(T), T->getModule(), T->getFile());
    Within = Around;
    First = Before;
    // The map may have grown meanwhile.
    Written[{R, T}] = S;
    return S;
  }
  return It->second;
}

const Shape *ShapeBuilder::of(const TypeRepr *R, const Env &Names,
                              const ModuleDecl *Mod, TranslationUnit *File) {
  Shape S;
  S.Const = R->isConst();
  if (const auto *B = dyn_cast<BuiltinTypeRepr>(R)) {
    S.K = Shape::Builtin;
    S.Index = unsigned(B->getBuiltinKind());
  } else if (const auto *P = dyn_cast<PointerTypeRepr>(R)) {
    S.K = Shape::Pointer;
    S.Kids.push_back(of(P->getPointee(), Names, Mod, File));
  } else if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(R)) {
    S.K = Shape::Reference;
    S.Flag = Ref->isRValue();
    S.Kids.push_back(of(Ref->getReferent(), Names, Mod, File));
  } else if (const auto *Fn = dyn_cast<FunctionTypeRepr>(R)) {
    S.K = Shape::Function;
    S.Flag = Fn->isVariadic();
    S.Kids.push_back(of(Fn->getReturnType(), Names, Mod, File));
    list(Fn->getParams(), Names, Mod, File, S.Kids);
  } else if (const auto *Dt = dyn_cast<DecltypeTypeRepr>(R)) {
    S.K = Shape::Decltype;
    S.Flag = Dt->isAuto();
    if (Dt->getOperand())
      setText(S, Dt->getOperand(), Names);
  } else if (const auto *V = dyn_cast<ValueTypeRepr>(R)) {
    return value(V->getValue(), Names);
  } else if (isa<PackExpansionTypeRepr>(R)) {
    // On its own, not among arguments: one of them all the same.
    TypeRepr *Alone = const_cast<TypeRepr *>(R);
    llvm::SmallVector<const Shape *, 1> One;
    list(llvm::ArrayRef<TypeRepr *>(Alone), Names, Mod, File, One);
    return One.size() == 1 ? One[0] : failed();
  } else if (const auto *Index = dyn_cast<PackIndexTypeRepr>(R)) {
    S.K = Shape::PackIndex;
    auto It = Names.find(Index->getName());
    if (It != Names.end() && !It->second.Pack) {
      S.Kids.push_back(It->second.Shapes[0]);
    } else if (It != Names.end()) {
      return failed();
    } else {
      Shape Name;
      Name.K = Shape::Unresolved;
      Name.Text = Index->getName().str();
      S.Kids.push_back(intern(std::move(Name)));
    }
    S.Kids.push_back(value(Index->getIndex(), Names));
  } else {
    return named(cast<NamedTypeRepr>(R), Names, Mod, File);
  }
  return intern(std::move(S));
}

void ShapeBuilder::list(llvm::ArrayRef<TypeRepr *> Written, const Env &Names,
                        const ModuleDecl *Mod, TranslationUnit *File,
                        llvm::SmallVectorImpl<const Shape *> &Out) {
  for (const TypeRepr *Arg : Written) {
    const auto *X = dyn_cast<PackExpansionTypeRepr>(Arg);
    if (!X) {
      Out.push_back(of(Arg, Names, Mod, File));
      continue;
    }
    // "Ts..." with Ts the pack of an alias being written out: what was
    // given for it, one by one.
    const Binding *Given = nullptr;
    for (llvm::StringRef Pack : X->getPacks())
      if (auto It = Names.find(Pack); It != Names.end() && It->second.Pack)
        Given = &It->second;
    if (Given) {
      if (X->getPacks().size() != 1 || namesOnly(X->getPattern()).empty()) {
        Out.push_back(failed());
        continue;
      }
      Out.append(Given->Shapes.begin(), Given->Shapes.end());
      continue;
    }
    Shape S;
    S.K = Shape::PackExpansion;
    S.Kids.push_back(of(X->getPattern(), Names, Mod, File));
    for (llvm::StringRef Pack : X->getPacks())
      if (auto It = Names.find(Pack);
          It != Names.end() && It->second.Shapes[0]->K == Shape::Param)
        S.Packs.push_back(It->second.Shapes[0]->Index);
    Out.push_back(intern(std::move(S)));
  }
}

const Shape *ShapeBuilder::value(const Expr *V, const Env &Names) {
  V = withoutParens(V);
  if (const auto *Ref = dyn_cast<DeclRefExpr>(V);
      Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs())
    if (auto It = Names.find(Ref->getName()); It != Names.end())
      return It->second.Pack ? failed() : It->second.Shapes[0];
  Shape S;
  S.K = Shape::Value;
  setText(S, V, Names);
  return intern(std::move(S));
}

const Shape *ShapeBuilder::memberType(const RecordDecl *R, llvm::StringRef Name,
                                      const ModuleDecl *Mod,
                                      TranslationUnit *File) {
  if (const AliasDecl *A = R->findAlias(Name)) {
    if (Depth >= MaxDepth)
      return nullptr;
    ++Depth;
    const RecordDecl *Around = std::exchange(Within, R);
    const RecordDecl *Before = std::exchange(First, nullptr);
    const Shape *Target = of(A->getTarget(), Env(), Mod, File);
    Within = Around;
    First = Before;
    --Depth;
    return Target;
  }
  Shape S;
  S.K = Shape::Named;
  S.D = R->findNested(Name);
  if (!S.D)
    S.D = R->findEnum(Name);
  return S.D ? intern(std::move(S)) : nullptr;
}

const Shape *ShapeBuilder::named(const NamedTypeRepr *N, const Env &Names,
                                 const ModuleDecl *Mod, TranslationUnit *File) {
  Shape S;
  S.Const = N->isConst();
  S.Flag = N->hasTemplateArgs();
  const Decl *D = nullptr;
  if (N->getOuter()) {
    const Shape *Outer = of(N->getOuter(), Names, Mod, File);
    // "A::I" with A a class that is not made from a template: which type
    // that is does not depend on anything.
    // "A::Box<T>" is a template found there.
    if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(Outer->D);
        R && Outer->K == Shape::Named && Outer->Kids.empty()) {
      if (N->hasTemplateArgs())
        D = R->findNestedTemplate(N->getName());
      else if (const Shape *Member =
                   memberType(R, N->getName(),
                              R->getModule() ? R->getModule() : Mod, File))
        return S.Const ? withConst(Member, true) : Member;
    }
    if (!D) {
      S.K = Shape::Member;
      S.Text = N->getName().str();
      S.Kids.push_back(Outer);
      list(N->getTemplateArgs(), Names, Mod, File, S.Kids);
      return intern(std::move(S));
    }
  }
  bool Plain = !D && N->getQualifier().empty() && !N->hasTemplateArgs();
  if (Plain)
    if (auto It = Names.find(N->getName()); It != Names.end()) {
      if (It->second.Pack)
        return failed();
      // "const T" with T a pointer is a const pointer.
      const Shape *Arg = It->second.Shapes[0];
      return S.Const ? withConst(Arg, true) : Arg;
    }
  if (Plain)
    for (const RecordDecl *Class : {First, Within})
      for (const RecordDecl *R = Class; R; R = R->getParentClass())
        if (const Shape *Member = memberType(
                R, N->getName(), R->getModule() ? R->getModule() : Mod, File))
          return S.Const ? withConst(Member, true) : Member;
  if (N->getQualifier().empty() && N->hasTemplateArgs())
    for (const RecordDecl *Class : {First, Within})
      for (const RecordDecl *R = Class; R && !D; R = R->getParentClass())
        D = R->findNestedTemplate(N->getName());
  if (!D)
    D = Find(N, Mod, File);
  // An alias is what it stands for, in the module it is written in.
  if (const auto *Alias = llvm::dyn_cast_if_present<AliasDecl>(D);
      Alias && Plain && Depth < MaxDepth) {
    ++Depth;
    const RecordDecl *Around = std::exchange(Within, nullptr);
    const RecordDecl *Before = std::exchange(First, nullptr);
    const Shape *Target =
        of(Alias->getTarget(), Env(), Alias->getModule(), Alias->getFile());
    Within = Around;
    First = Before;
    --Depth;
    return S.Const ? withConst(Target, true) : Target;
  }
  list(N->getTemplateArgs(), Names, Mod, File, S.Kids);
  // So is an alias template, its parameters standing for the arguments.
  // The arguments go one to one with the parameters, those for a pack at
  // the end ("index_sequence<I, Is...>" for "template<size_t... Is>") all
  // going to it; an expansion before the pack would have to be split up.
  if (const auto *Alias = llvm::dyn_cast_if_present<TemplateDecl>(D);
      Alias && Alias->isAliasTemplate() && N->hasTemplateArgs() &&
      Depth < MaxDepth) {
    llvm::ArrayRef<TemplateParam> Ps = Alias->getParams();
    bool HasPack = !Ps.empty() && Ps.back().IsPack;
    size_t Fixed = Ps.size() - (HasPack ? 1 : 0);
    llvm::ArrayRef<const Shape *> Args = S.Kids;
    bool Fits =
        (HasPack ? Args.size() >= Fixed : Args.size() == Ps.size()) &&
        llvm::none_of(Args.take_front(Fixed), [](const Shape *A) {
          return A->K == Shape::PackExpansion;
        });
    if (Fits) {
      Env Inside;
      for (size_t I = 0; I != Fixed; ++I)
        Inside[Ps[I].Name].Shapes.push_back(Args[I]);
      if (HasPack) {
        Binding &Pack = Inside[Ps.back().Name];
        Pack.Pack = true;
        Pack.Shapes.append(Args.begin() + Fixed, Args.end());
      }
      bool Before = std::exchange(Failed, false);
      ++Depth;
      const RecordDecl *Around = std::exchange(Within, Alias->getOuterClass());
      const RecordDecl *First1 = std::exchange(First, nullptr);
      const Shape *Target =
          of(cast<AliasDecl>(Alias->getPattern())->getTarget(), Inside,
             Alias->getModule(), Alias->getFile());
      Within = Around;
      First = First1;
      --Depth;
      bool Wrote = !Failed;
      Failed = Before;
      // One whose parameters are used in a way that cannot be written
      // out is compared as it is named.
      if (Wrote)
        return S.Const ? withConst(Target, true) : Target;
    }
  }
  if (D) {
    S.K = Shape::Named;
    S.D = D;
  } else {
    S.K = Shape::Unresolved;
    S.Text = (N->getQualifier().empty() ? "" : N->getQualifier().str() + "::") +
             N->getName().str();
  }
  return intern(std::move(S));
}

std::string ShapeBuilder::tokens(const Expr *E, const Env &Names) {
  auto [It, New] = Tokens.try_emplace(E);
  if (New) {
    llvm::SMRange R = E->getRange();
    llvm::StringRef Text(R.Start.getPointer(),
                         R.End.getPointer() - R.Start.getPointer());
    std::unique_ptr<llvm::MemoryBuffer> Buffer =
        llvm::MemoryBuffer::getMemBufferCopy(Text);
    Lexer L(*Buffer, Diags);
    std::vector<std::pair<bool, std::string>> Out;
    for (const Token &T : L.lexAll())
      if (!T.is(tok::eof))
        Out.push_back({T.is(tok::identifier), T.getText().str()});
    // The map may have grown meanwhile.
    It = Tokens.find(E);
    It->second = std::move(Out);
  }
  std::string Out;
  for (const auto &[IsName, Text] : It->second) {
    if (!Out.empty())
      Out += ' ';
    auto Found = IsName ? Names.find(Text) : Names.end();
    if (Found == Names.end()) {
      Out += Text;
      continue;
    }
    Out += '{';
    for (const Shape *S : Found->second.Shapes)
      Out += keyOf(S) + ",";
    Out += '}';
  }
  return Out;
}

bool ShapeBuilder::sameConstraint(const Expr *A, const Env &AEnv,
                                  const Expr *B, const Env &BEnv) {
  if (!A || !B)
    return A == B;
  A = withoutParens(A);
  B = withoutParens(B);
  const auto *AB = dyn_cast<BinaryExpr>(A), *BB = dyn_cast<BinaryExpr>(B);
  auto Joins = [](const BinaryExpr *E) {
    return E && (E->getOp() == BinaryOp::LogicalAnd ||
                 E->getOp() == BinaryOp::LogicalOr);
  };
  if (Joins(AB) || Joins(BB))
    return Joins(AB) && Joins(BB) && AB->getOp() == BB->getOp() &&
           sameConstraint(AB->getLHS(), AEnv, BB->getLHS(), BEnv) &&
           sameConstraint(AB->getRHS(), AEnv, BB->getRHS(), BEnv);
  return tokens(A, AEnv) == tokens(B, BEnv);
}
