#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include <functional>
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/Casting.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

class Sema::InstantiationScope {
public:
  /// Instance is what the template arguments belong to. What the code
  /// looks up is written down for Code: the same, or a member function
  /// of the class Instance whose body is being checked.
  InstantiationScope(Sema &S, const Decl *Instance, const Decl *Code = nullptr)
      : S(S), Scopes(std::move(S.Scopes)), Module(S.CurModule),
        File(S.CurFile), Function(S.CurFunction), Record(S.CurRecord),
        LoopDepth(S.LoopDepth),
        Body(S.Body), Uses(S.CurUses), InInstantiation(S.InInstantiation),
        Depth(S.InstantiationDepth), Trap(S.Trap),
        Unevaluated(S.Unevaluated), CanDefer(S.CanWait) {
    S.InInstantiation = true;
    // What waits is decided by each member of the instantiation, not by
    // whoever named it.
    S.CanWait = false;
    // An instantiation is made once: what it reports is reported now.
    S.Held = nullptr;
    // What is checked for an instantiation is checked for good: its
    // errors are errors even if it was first named where the question
    // was only whether some code is valid.
    S.Trap = nullptr;
    S.Unevaluated = false;
    // A class declared inside one made from a template has the arguments
    // of that one.
    const auto *Class = dyn_cast<RecordDecl>(Instance);
    if (Class)
      Instance = Class = Class->getInstantiation();
    S.InstantiationDepth = S.InstantiationDepths.lookup(Instance);
    // A class made from a partial specialization is the code of that.
    const TemplateDecl *T =
        Class ? Class->getPatternTemplate() : Instance->getTemplate();
    llvm::ArrayRef<TemplateArg> Args =
        Class ? Class->getPatternArgs() : Instance->getTemplateArgs();
    if (S.Deps)
      S.CurUses = &S.Deps->of(Code ? Code : Instance);
    S.CurModule = const_cast<ModuleDecl *>(T->getModule());
    S.CurFile = T->getFile();
    S.CurFunction = nullptr;
    S.CurRecord = nullptr;
    S.LoopDepth = 0;

    // Scope 0 is namespace scope, which lives in the module. Scope 1 holds
    // what the template parameters stand for. Local scopes come on top.
    S.Scopes.clear();
    S.Scopes.resize(2);
    // A member template of a class made from a template sees the
    // arguments of its class as well.
    S.bindOuterClass(T->getOuterClass());
    S.bindTemplateParams(T->getParams(), Args, T->getNameLoc());
    // Inside "template<typename T> class vector", "vector" on its own is
    // the class being instantiated. Not for a variable template: there
    // "fact<N - 1>" is the template, and "fact" the variable.
    if (const auto *R = dyn_cast<RecordDecl>(Instance);
        R && !R->isVariableTemplate())
      S.Scopes[1][T->getName()] = S.Ctx.create<TypeAliasDecl>(
          T->getName(), T->getNameLoc(), R->getType());
  }
  ~InstantiationScope() {
    S.Scopes = std::move(Scopes);
    S.CurModule = Module;
    S.CurFile = File;
    S.CurFunction = Function;
    S.CurRecord = Record;
    S.LoopDepth = LoopDepth;
    S.Body = Body;
    S.CurUses = Uses;
    S.InInstantiation = InInstantiation;
    S.InstantiationDepth = Depth;
    S.Trap = Trap;
    S.Unevaluated = Unevaluated;
    S.CanWait = CanDefer;
    S.Held = HeldDiags;
  }

private:
  Sema &S;
  std::vector<llvm::StringMap<Decl *>> Scopes;
  ModuleDecl *Module;
  TranslationUnit *File;
  FunctionDecl *Function;
  const RecordDecl *Record;
  unsigned LoopDepth;
  BodyInfo *Body;
  UseSet *Uses;
  bool InInstantiation;
  unsigned Depth;
  DiagTrap *Trap;
  bool Unevaluated;
  bool CanDefer;
  std::vector<HeldDiag> *HeldDiags = S.Held;
  // Code of its own, not part of default code being checked or used.
  OwnCodeScope Own{S};
};

void Sema::bindTemplateParams(llvm::ArrayRef<TemplateParam> Params,
                              llvm::ArrayRef<TemplateArg> Args,
                              llvm::SMLoc Loc) {
  auto Make = [&](llvm::StringRef Name, const TemplateArg &Arg) -> Decl * {
    if (Arg.IsValue)
      return Ctx.create<ConstantDecl>(Name, Loc, Arg.Ty, Arg.Value);
    return Ctx.create<TypeAliasDecl>(Name, Loc, Arg.Ty);
  };
  auto ByParam = argsByParam(Params, Args);
  for (size_t I = 0; I != Params.size(); ++I) {
    llvm::StringRef Name = Params[I].Name;
    if (!Params[I].IsPack) {
      // Fewer arguments: a default being worked out names the ones before.
      if (!ByParam[I].empty())
        Scopes.back()[Name] = Make(Name, ByParam[I][0]);
      continue;
    }
    llvm::SmallVector<Decl *, 4> Elements;
    for (const TemplateArg &Arg : ByParam[I])
      Elements.push_back(Make(Name, Arg));
    Scopes.back()[Name] =
        Ctx.create<PackDecl>(Name, Loc, Ctx.copyArray<Decl *>(Elements));
  }
}

void Sema::bindOuterClass(const RecordDecl *R) {
  // The operator() of a generic lambda sees the template parameters of
  // the code the lambda is written in.
  if (const ClosureInfo *C = R ? R->getClosure() : nullptr) {
    for (Decl *D : C->Outer)
      Scopes.back()[D->getName()] = D;
    return;
  }
  // For a class declared inside one made from a template: that one.
  if (R)
    R = R->getInstantiation();
  if (!R)
    return;
  const TemplateDecl *T = R->getPatternTemplate();
  bindTemplateParams(T->getParams(), R->getPatternArgs(), T->getNameLoc());
  Scopes.back()[T->getName()] =
      Ctx.create<TypeAliasDecl>(T->getName(), T->getNameLoc(), R->getType());
}

/// While one element of an expansion is checked: the packs being
/// expanded stand for their element number Index.
class Sema::PackElementScope {
public:
  PackElementScope(Sema &S, llvm::ArrayRef<const PackDecl *> Packs,
                   unsigned Index)
      : S(S), Outer(S.PackIndices.size()) {
    for (const PackDecl *Pack : Packs)
      S.PackIndices.push_back({Pack, Index});
  }
  ~PackElementScope() { S.PackIndices.resize(Outer); }

private:
  Sema &S;
  size_t Outer;
};

QualType Sema::resolveFunctionType(const FunctionTypeRepr *T) {
  QualType Ret = resolveType(T->getReturnType());
  bool Valid = !Ret.isNull();
  llvm::SmallVector<QualType, 4> Params;
  auto Add = [&](const TypeRepr *Repr) {
    QualType P = resolveType(Repr);
    if (P && P->isVoid()) {
      error(Repr->getRange().Start,
            "a parameter cannot be 'void'; a function that takes nothing "
            "is written with '()'",
            Repr->getRange());
      P = {};
    }
    Valid &= !P.isNull();
    Params.push_back(P);
  };
  for (const TypeRepr *Param : T->getParams()) {
    // "R(Args...)": a parameter for each element of the pack.
    const auto *X = dyn_cast<PackExpansionTypeRepr>(Param);
    if (!X) {
      Add(Param);
      continue;
    }
    llvm::SmallVector<const PackDecl *, 2> Packs;
    unsigned Size = 0;
    if (!findPacks(X->getPacks(), {}, X->getRange().Start, Packs, Size))
      return {};
    for (unsigned K = 0; K != Size; ++K) {
      PackElementScope Element(*this, Packs, K);
      Add(X->getPattern());
    }
  }
  if (!Valid)
    return {};
  return Ctx.getFunctionType(Ret, Params, T->isVariadic());
}

const PackDecl *Sema::findPack(llvm::StringRef Name) const {
  for (size_t I = Scopes.size(); I-- > 1;)
    if (auto It = Scopes[I].find(Name); It != Scopes[I].end())
      return dyn_cast<PackDecl>(It->second);
  // "Ts... elems;" of the class this code is in, or in a lambda, of the
  // class whose member function it is written in.
  const RecordDecl *Class = currentClass();
  if (!Class)
    return nullptr;
  if (const PackDecl *Pack = Class->findFieldPack(Name))
    return Pack;
  if (const ClosureInfo *C = Class->getClosure(); C && C->Owner)
    return const_cast<Sema *>(this)
        ->memberScope(C->Owner, Name)
        ->findFieldPack(Name);
  return nullptr;
}

Decl *Sema::currentElement(const PackDecl *Pack) const {
  for (size_t J = PackIndices.size(); J-- > 0;)
    if (PackIndices[J].first == Pack)
      return Pack->getElements()[PackIndices[J].second];
  return nullptr;
}

const PackDecl *Sema::memberPackOf(Expr *Candidate) {
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Candidate))
    return Ref->getQualifier().empty() ? findPack(Ref->getName()) : nullptr;
  // "t.elems": what t is decides. It is looked at on its own here, and
  // without complaint: if it is not an object of a class by itself, for
  // one because it names a pack this very expansion goes through, then
  // this is no member pack, and checking the elements says what is wrong.
  auto *Member = cast<MemberExpr>(Candidate);
  DiagTrap Quiet;
  llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
  QualType Object;
  bool ObjectIsLValue;
  const RecordDecl *R = checkMemberObject(Member, Object, ObjectIsLValue);
  return R ? R->findFieldPack(Member->getName()) : nullptr;
}

bool Sema::collectPacks(llvm::ArrayRef<llvm::StringRef> Names,
                        llvm::ArrayRef<Expr *> Candidates, llvm::SMLoc Loc,
                        llvm::SmallVectorImpl<const PackDecl *> &Packs,
                        unsigned &Size) {
  auto Add = [&](const PackDecl *Pack) {
    if (!Pack || llvm::is_contained(Packs, Pack))
      return true;
    if (!Packs.empty() && Pack->getElements().size() != Size) {
      error(Loc, "the packs '" + Packs[0]->getName() + "' and '" +
                     Pack->getName() + "' are expanded together but have " +
                     llvm::Twine(Size) + " and " +
                     llvm::Twine(Pack->getElements().size()) + " elements");
      return false;
    }
    Size = Pack->getElements().size();
    Packs.push_back(Pack);
    return true;
  };
  // The names are those written in this expansion's own pattern. One of
  // them may also be used by an expansion around this one, which then
  // stands for one element out there and for all of them here:
  // "f(args, g(args...))...".
  for (llvm::StringRef Name : Names)
    if (!Add(findPack(Name)))
      return false;
  for (Expr *Candidate : Candidates)
    if (!Add(memberPackOf(Candidate)))
      return false;
  return true;
}

bool Sema::findPacks(llvm::ArrayRef<llvm::StringRef> Names,
                     llvm::ArrayRef<Expr *> Candidates, llvm::SMLoc Loc,
                     llvm::SmallVectorImpl<const PackDecl *> &Packs,
                     unsigned &Size) {
  if (!collectPacks(Names, Candidates, Loc, Packs, Size))
    return false;
  if (!Packs.empty())
    return true;
  error(Loc, "'...' follows something that names no parameter pack");
  return false;
}

std::optional<unsigned> Sema::checkPackIndexValue(Expr *Index,
                                                  const PackDecl *Pack,
                                                  llvm::SMLoc Loc) {
  // Like a template argument (checkValueArg): in the record of the body
  // it is written in, or in one of its own. Any integer will do.
  std::optional<uint64_t> I;
  {
    BodyInfo Own;
    llvm::SaveAndRestore<BodyInfo *> In(
        Body, Body && Body->contains(Index) ? Body : &Own);
    QualType Ty =
        checkExpr(Index, Ctx.getBuiltinType(BuiltinTypeKind::Size));
    if (!Ty)
      return std::nullopt;
    if (!Ty->isInteger()) {
      error(Index->getLoc(),
            "the index of a pack is an integer, not a value of type '" +
                toString(Ty.withoutConst()) + "'",
            Index->getRange());
      return std::nullopt;
    }
    std::optional<llvm::APSInt> V =
        evaluateConstant(Index, "the index of a pack");
    if (!V)
      return std::nullopt;
    if (V->isNegative()) {
      error(Index->getLoc(), "the index of a pack cannot be negative",
            Index->getRange());
      return std::nullopt;
    }
    I = V->getZExtValue();
  }
  size_t Size = Pack->getElements().size();
  if (*I >= Size) {
    error(Index->getLoc(),
          "the pack '" + Pack->getName() + "' has " + llvm::Twine(Size) +
              " element" + (Size == 1 ? "" : "s") + " here, so there is no "
              "element number " + llvm::Twine(*I) +
              (Size == 0 ? "" : "; the first one is number 0"),
          Index->getRange());
    return std::nullopt;
  }
  return unsigned(*I);
}

QualType Sema::checkPackIndex(PackIndexExpr *E) {
  // "args...[I]", "elems...[I]" or "t.elems...[I]".
  const PackDecl *Pack = nullptr;
  llvm::StringRef Name;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E->getPack())) {
    Name = Ref->getName();
    Pack = findPack(Name);
  } else {
    auto *Member = cast<MemberExpr>(E->getPack());
    Name = Member->getName();
    QualType Object;
    bool ObjectIsLValue;
    const RecordDecl *R = checkMemberObject(Member, Object, ObjectIsLValue);
    if (!R)
      return {};
    Pack = R->findFieldPack(Name);
  }
  if (!Pack || (!Pack->getElements().empty() &&
                isa<TypeAliasDecl>(Pack->getElements()[0]))) {
    error(E->getEllipsisLoc(),
          "'...[' takes one element of a pack of values, and '" + Name +
              "' is " + (Pack ? "a pack of types" : "not a pack"),
          E->getPack()->getRange());
    return {};
  }
  std::optional<unsigned> I =
      checkPackIndexValue(E->getIndex(), Pack, E->getEllipsisLoc());
  if (!I)
    return {};
  // The name, with the pack standing for that element.
  PackElementScope Element(*this, Pack, *I);
  if (!checkExpr(E->getPack()))
    return {};
  Body->setTypeFrom(E, E->getPack());
  return typeOf(E);
}

bool Sema::expandArgs(const Expr *Owner, llvm::ArrayRef<Expr *> Written) {
  if (llvm::none_of(Written,
                    [](const Expr *E) { return isa<PackExpansionExpr>(E); }))
    return true;
  if (Body->hasExpansion(Owner))
    return true;
  bool Valid = true;
  llvm::SmallVector<Expr *, 8> Out;
  for (Expr *Arg : Written) {
    const auto *X = dyn_cast<PackExpansionExpr>(Arg);
    if (!X) {
      Out.push_back(Arg);
      continue;
    }
    llvm::SmallVector<const PackDecl *, 2> Packs;
    unsigned Size = 0;
    // After an error the expansion is left out, so that the other
    // arguments can still be checked.
    if (!findPacks(X->getPacks(), X->getCandidates(), X->getEllipsisLoc(),
                   Packs, Size)) {
      Valid = false;
      continue;
    }
    llvm::ArrayRef<const PackDecl *> Kept =
        Ctx.copyArray<const PackDecl *>(Packs);
    for (unsigned K = 0; K != Size; ++K)
      Out.push_back(Ctx.create<PackElementExpr>(X->getPattern(), Kept, K,
                                                elementInfo()));
  }
  Body->setExpansion(Owner, Ctx.copyArray<Expr *>(Out));
  return Valid;
}

BodyInfo *Sema::elementInfo() {
  BodyInfo *Info = Ctx.createBodyInfo(0, 0);
  Info->setEnclosing(Body);
  return Info;
}

QualType Sema::checkPackElement(PackElementExpr *E, QualType Expected) {
  QualType Ty;
  bool IsLValue, IsXValue;
  {
    // The pattern is shared by all elements: what is found out about it
    // for this one goes into the element's own record.
    llvm::SaveAndRestore<BodyInfo *> In(Body, E->getInfo());
    PackElementScope Element(*this, E->getPacks(), E->getIndex());
    if (!checkExpr(E->getPattern(), Expected))
      return {};
    Ty = typeOf(E->getPattern());
    IsLValue = isLValue(E->getPattern());
    IsXValue = isXValue(E->getPattern());
  }
  setType(E, Ty, IsLValue);
  if (IsXValue)
    Body->setXValue(E);
  return typeOf(E);
}

QualType Sema::checkSizeofPack(SizeofPackExpr *E) {
  // Not lookup(): inside an expansion of the pack its name is an element.
  const PackDecl *Pack = findPack(E->getName());
  if (!Pack) {
    error(E->getNameLoc(),
          "'" + E->getName() + "' is not a parameter pack; 'sizeof...' says "
          "how many elements a pack has");
    return {};
  }
  setValue(E, Pack->getElements().size());
  setType(E, Ctx.getBuiltinType(BuiltinTypeKind::Size));
  return typeOf(E);
}

QualType Sema::checkFold(FoldExpr *E) {
  llvm::SmallVector<const PackDecl *, 2> Packs;
  unsigned Size = 0;
  Expr *Pattern = E->getPattern(), *Init = E->getInit();
  bool PackOnLeft = E->isPackOnLeft();
  if (E->isSideOpen()) {
    // "(a + ... + b)" where neither side names a pack of the template:
    // the side with a member pack in it is the one that is expanded.
    if (!collectPacks({}, E->getCandidates(), E->getOpLoc(), Packs, Size))
      return {};
    if (Packs.empty()) {
      std::swap(Pattern, Init);
      PackOnLeft = false;
      if (!findPacks({}, E->getInitCandidates(), E->getOpLoc(), Packs, Size))
        return {};
    }
  } else if (!findPacks(E->getPacks(), E->getCandidates(), E->getOpLoc(),
                        Packs, Size)) {
    return {};
  }
  llvm::ArrayRef<const PackDecl *> Kept = Ctx.copyArray<const PackDecl *>(Packs);
  llvm::SmallVector<Expr *, 8> Elements;
  for (unsigned K = 0; K != Size; ++K)
    Elements.push_back(Ctx.create<PackElementExpr>(Pattern, Kept, K,
                                                   elementInfo()));

  if (!E->getOp()) {
    // "(f(args), ...)": each element in turn, for what it does.
    bool Valid = true;
    for (Expr *Element : Elements)
      Valid &= !checkExpr(Element).isNull();
    if (!Valid)
      return {};
    Body->setExpansion(E, Ctx.copyArray<Expr *>(Elements));
    setType(E, Ctx.getVoidType());
    return typeOf(E);
  }

  // Written out as the expression it stands for, which is then checked
  // like one written by hand.
  BinaryOp Op = *E->getOp();
  Expr *Whole = Init;
  if (Elements.empty() && !Whole) {
    // Nothing to combine: only "and" and "or" have an answer for that.
    if (Op != BinaryOp::LogicalAnd && Op != BinaryOp::LogicalOr) {
      error(E->getOpLoc(),
            "this fold has no elements: the parameter pack is empty here, "
            "and only '&&' and '||' have a value for that; give a starting "
            "value, as in '(args + ... + 0)'",
            E->getRange());
      return {};
    }
    Whole = Ctx.create<BoolLiteral>(Op == BinaryOp::LogicalAnd, E->getRange());
  }
  auto Combine = [&](Expr *L, Expr *R) -> Expr * {
    return Ctx.create<BinaryExpr>(Op, L, R, E->getOpLoc(), E->getRange());
  };
  if (PackOnLeft) {
    // a0 + (a1 + (a2 + init))
    for (size_t K = Elements.size(); K-- > 0;)
      Whole = Whole ? Combine(Elements[K], Whole) : Elements[K];
  } else {
    // ((init + a0) + a1) + a2
    for (Expr *Element : Elements)
      Whole = Whole ? Combine(Whole, Element) : Element;
  }
  if (!checkExpr(Whole))
    return {};
  Expr *One[] = {Whole};
  Body->setExpansion(E, Ctx.copyArray<Expr *>(One));
  Body->setTypeFrom(E, Whole);
  return typeOf(E);
}

llvm::SmallVector<llvm::ArrayRef<TemplateArg>, 4>
Sema::argsByParam(llvm::ArrayRef<TemplateParam> Params,
                  llvm::ArrayRef<TemplateArg> Args) {
  return kern::argsByParam(Params, Args);
}

llvm::SmallVector<llvm::ArrayRef<TemplateArg>, 4>
kern::argsByParam(llvm::ArrayRef<TemplateParam> Params,
                  llvm::ArrayRef<TemplateArg> Args) {
  llvm::SmallVector<llvm::ArrayRef<TemplateArg>, 4> Out;
  size_t J = 0;
  for (size_t I = 0; I != Params.size(); ++I) {
    size_t N = 1;
    if (Params[I].IsPack && I + 1 == Params.size())
      N = Args.size() - std::min(J, Args.size());
    else if (Params[I].IsPack)
      N = J < Args.size() ? Args[J++].Value : 0;
    N = std::min(N, Args.size() - std::min(J, Args.size()));
    Out.push_back(Args.slice(std::min(J, Args.size()), N));
    J += N;
  }
  return Out;
}

PackSizes Sema::packSizes(const TemplateDecl *T,
                          llvm::ArrayRef<TemplateArg> Args) {
  llvm::ArrayRef<TemplateParam> Params = T->getParams();
  PackSizes Sizes(packSize(T, Args));
  auto ByParam = argsByParam(Params, Args);
  for (size_t I = 0; I != Params.size(); ++I)
    if (Params[I].IsPack)
      Sizes.set(Params[I].Name, ByParam[I].size());
  return Sizes;
}

unsigned Sema::packSize(const TemplateDecl *T,
                        llvm::ArrayRef<TemplateArg> Args) {
  llvm::ArrayRef<TemplateParam> Params = T->getParams();
  if (Params.empty() || !Params.back().IsPack)
    return 0;
  return argsByParam(Params, Args).back().size();
}

/// Where a constraint is checked: in the module and file it is written
/// in, with the template parameters standing for the arguments it is
/// asked about. Unlike an instantiation, nothing checked here stays.
class Sema::ConstraintScope {
public:
  ConstraintScope(Sema &S, const ModuleDecl *Module, TranslationUnit *File,
                  llvm::ArrayRef<TemplateParam> Params,
                  llvm::ArrayRef<TemplateArg> Args, llvm::SMLoc Loc)
      : S(S), Scopes(std::move(S.Scopes)), Module(S.CurModule),
        File(S.CurFile), Function(S.CurFunction), Record(S.CurRecord),
        LoopDepth(S.LoopDepth), Body(S.Body),
        InInstantiation(S.InInstantiation) {
    S.CurModule = const_cast<ModuleDecl *>(Module);
    S.CurFile = File;
    S.CurFunction = nullptr;
    S.CurRecord = nullptr;
    S.LoopDepth = 0;
    S.Body = &Own;
    S.InInstantiation = true;
    S.Scopes.clear();
    S.Scopes.resize(2);
    S.bindTemplateParams(Params, Args, Loc);
    ++S.ConstraintDepth;
  }
  ~ConstraintScope() {
    --S.ConstraintDepth;
    S.Scopes = std::move(Scopes);
    S.CurModule = Module;
    S.CurFile = File;
    S.CurFunction = Function;
    S.CurRecord = Record;
    S.LoopDepth = LoopDepth;
    S.Body = Body;
    S.InInstantiation = InInstantiation;
  }

private:
  Sema &S;
  std::vector<llvm::StringMap<Decl *>> Scopes;
  ModuleDecl *Module;
  TranslationUnit *File;
  FunctionDecl *Function;
  const RecordDecl *Record;
  unsigned LoopDepth;
  BodyInfo *Body;
  bool InInstantiation;
  BodyInfo Own;
};

bool Sema::enterInstantiation(const TemplateDecl *T, const Decl *D,
                              llvm::SMLoc Loc) {
  if (InstantiationDepth >= MaxInstantiationDepth) {
    error(Loc, "instantiating '" + T->getName() + "' here is more than " +
                   llvm::Twine(MaxInstantiationDepth) +
                   " instantiations deep; a template probably leads to "
                   "itself with new arguments each time");
    return false;
  }
  InstantiationDepths[D] = InstantiationDepth + 1;
  return true;
}

bool Sema::resolveTemplateArgs(const TemplateDecl *T,
                               llvm::ArrayRef<TypeRepr *> Written,
                               llvm::SMRange Range,
                               llvm::SmallVectorImpl<TemplateArg> &Args) {
  return resolveArgsFor(
      {T->getName(), T->getNameLoc(), T->getParams(),
       T->isClassTemplate() || T->isAliasTemplate(), T},
      Written, Range, Args);
}

bool Sema::isValueParamType(QualType Ty) {
  return Ty->isInteger() || Ty->isBool() || Ty->isChar() || Ty->isEnum();
}

QualType Sema::valueParamType(const TemplateParam &P, const Decl *Owner,
                              llvm::ArrayRef<TemplateArg> Earlier) {
  if (const auto *Builtin = dyn_cast<BuiltinTypeRepr>(P.ValueType))
    return Ctx.getBuiltinType(Builtin->getBuiltinKind());
  if (P.TypeNamesParam) {
    const auto *T = dyn_cast<TemplateDecl>(Owner);
    llvm::ArrayRef<TemplateParam> Params =
        T ? T->getParams() : cast<ConceptDecl>(Owner)->getParams();
    size_t Index = &P - Params.begin();
    // A pack before it is not a type that can be named; the others are
    // what they stand for.
    llvm::SmallVector<TemplateParam, 4> Named;
    llvm::SmallVector<TemplateArg, 4> Values;
    for (size_t J = 0; J != Index; ++J) {
      if (Params[J].IsPack)
        continue;
      if (J >= Earlier.size() || Earlier[J].isNull())
        return {};
      Named.push_back(Params[J]);
      Values.push_back(Earlier[J]);
    }
    ConstraintScope Scope(*this, Owner->getModule(),
                          T ? T->getFile() : cast<ConceptDecl>(Owner)->getFile(),
                          Named, Values, Owner->getNameLoc());
    if (T)
      bindOuterClass(T->getOuterClass());
    llvm::SaveAndRestore<DiagTrap *> Loud(Trap, nullptr);
    QualType Ty = resolveType(P.ValueType);
    return Ty ? Ty.withoutConst() : Ty;
  }
  if (auto It = ValueParamTypes.find(&P); It != ValueParamTypes.end())
    return It->second;
  // In case it leads back here: "template<Tag<A> V>" with A = V's type.
  ValueParamTypes[&P] = {};
  QualType Ty;
  {
    // In the module and the file the template is written in, whoever
    // asks.
    const auto *T = dyn_cast<TemplateDecl>(Owner);
    ConstraintScope Scope(*this, Owner->getModule(),
                          T ? T->getFile() : cast<ConceptDecl>(Owner)->getFile(),
                          {}, {}, Owner->getNameLoc());
    llvm::SaveAndRestore<DiagTrap *> Loud(Trap, nullptr);
    llvm::SaveAndRestore InInst(InInstantiation, false);
    Ty = resolveType(P.ValueType).withoutConst();
  }
  if (Ty && !isValueParamType(Ty)) {
    error(P.ValueType->getRange().Start,
          "a template parameter that is a value has an integer type, 'bool', "
          "'char' or an enum, not '" + toString(Ty) + "'",
          P.ValueType->getRange());
    Ty = {};
  }
  // The values are needed to tell the arguments apart and to print them.
  // Ones that wait for the functions of the module are worked out by
  // then: the arguments are worked out after the values they name.
  if (Ty && Ty->isEnum())
    completeEnumOrWait(const_cast<EnumDecl *>(Ty->getEnumDecl()));
  ValueParamTypes[&P] = Ty;
  return Ty;
}

bool Sema::resolveArgsFor(const TemplateHead &Head,
                          llvm::ArrayRef<TypeRepr *> Written,
                          llvm::SMRange Range,
                          llvm::SmallVectorImpl<TemplateArg> &Args) {
  size_t First = Args.size();
  // The arguments go to the parameters in order, and from the first pack
  // on all of them to it.
  size_t PackAt = llvm::find_if(Head.Params,
                                [](const TemplateParam &P) { return P.IsPack; }) -
                  Head.Params.begin();
  bool HasPack = PackAt != Head.Params.size();

  // "Ts..." among the arguments stands for as many as the pack has.
  struct Expansion {
    llvm::SmallVector<const PackDecl *, 2> Packs;
    unsigned Size = 1;
  };
  llvm::SmallVector<Expansion, 4> Expansions(Written.size());
  size_t Given = 0;
  for (size_t I = 0; I != Written.size(); ++I) {
    if (const auto *X = dyn_cast<PackExpansionTypeRepr>(Written[I]))
      if (!findPacks(X->getPacks(), {}, X->getRange().Start, Expansions[I].Packs,
                     Expansions[I].Size))
        return false;
    Given += Expansions[I].Size;
  }

  // The default of one parameter after a pack: one argument, for it.
  size_t NumParams = Head.Only ? 1 : Head.Params.size() - First;
  size_t Fixed = NumParams - (HasPack && !Head.Only ? 1 : 0);
  // The parameters at the end that have a default can go without.
  size_t Needed = Fixed;
  while (!Head.Only && Needed != 0 && Head.Params[First + Needed - 1].Default)
    --Needed;
  if ((!HasPack && Given > NumParams) || (Head.Exact && Given < Needed)) {
    bool TooMany = Given > NumParams;
    size_t Count = TooMany ? Fixed : Needed;
    error(Range.Start,
          "'" + Head.Name + "' takes " +
              (TooMany ? (Needed != Fixed ? "at most " : "")
                       : (HasPack || Needed != Fixed ? "at least " : "")) +
              llvm::Twine(Count) + " template argument" +
              (Count == 1 ? "" : "s") + ", but " + llvm::Twine(Given) +
              (Given == 1 ? " was" : " were") + " given",
          Range);
    note(Head.NameLoc, "'" + Head.Name + "' is declared here");
    return false;
  }
  bool Valid = true;
  auto Add = [&](const TypeRepr *Repr) {
    const TemplateParam &Param =
        Head.Only ? Head.Params[*Head.Only]
                  : Head.Params[std::min({Args.size(), PackAt,
                                          Head.Params.size() - 1})];
    const auto *Value = dyn_cast<ValueTypeRepr>(Repr);
    if (Param.ValueType || Value) {
      // One of them is a value: then both have to be.
      TemplateArg Arg;
      QualType ParamTy =
          Param.ValueType
              ? valueParamType(Param, Head.Owner,
                               Head.Only ? Head.Slots
                                         : llvm::ArrayRef<TemplateArg>(Args))
              : QualType();
      if (Param.ValueType && !ParamTy)
        ; // the template, or an argument before, is wrong: reported
      else if (Param.TypeNamesParam && !isValueParamType(ParamTy))
        // "template<typename T, T V>" with T = double.
        error(Repr->getRange().Start,
              "template parameter '" + Param.Name + "' of '" + Head.Name +
                  "' would be a value of type '" + toString(ParamTy) +
                  "'; a template parameter that is a value has an integer "
                  "type, 'bool', 'char' or an enum",
              Repr->getRange());
      else if (!Value || !Param.ValueType)
        error(Repr->getRange().Start,
              "template parameter '" + Param.Name + "' of '" + Head.Name +
                  "' is a " +
                  (Value ? llvm::Twine("type, but a value was given")
                         : "value of type '" + toString(ParamTy) +
                               "', but a type was given"),
              Repr->getRange());
      else if (std::optional<uint64_t> V =
                   checkValueArg(Value->getValue(), ParamTy))
        Arg = TemplateArg::value(ParamTy, *V);
      Valid &= !Arg.isNull();
      Args.push_back(Arg);
      return;
    }
    // Any type, void and references included, as in C++: what cannot be
    // done with it is reported where the template does it ("T x;" with
    // T = void).
    QualType Arg = resolveType(Repr, /*AllowAuto=*/false,
                               /*AllowFunction=*/true);
    Valid &= !Arg.isNull();
    Args.push_back(Arg);
  };
  for (size_t I = 0; I != Written.size(); ++I) {
    const auto *X = dyn_cast<PackExpansionTypeRepr>(Written[I]);
    if (!X) {
      Add(Written[I]);
      continue;
    }
    for (unsigned K = 0; K != Expansions[I].Size; ++K) {
      PackElementScope Element(*this, Expansions[I].Packs, K);
      Add(X->getPattern());
    }
  }
  if (Head.Exact && Valid)
    while (Args.size() < Head.Params.size() &&
           Head.Params[Args.size()].Default)
      if (!appendDefaultArg(Head, Args, Range))
        return false;
  return Valid;
}

bool Sema::appendDefaultArg(const TemplateHead &Head,
                            llvm::SmallVectorImpl<TemplateArg> &Args,
                            llvm::SMRange Range,
                            std::optional<unsigned> Index,
                            llvm::ArrayRef<TemplateArg> Slots) {
  size_t I = Index.value_or(Args.size());
  size_t Before = Args.size();
  const auto *T = dyn_cast<TemplateDecl>(Head.Owner);
  ConstraintScope Scope(*this, Head.Owner->getModule(),
                        T ? T->getFile()
                          : cast<ConceptDecl>(Head.Owner)->getFile(),
                        Head.Params.take_front(I), Args, Range.Start);
  if (T)
    bindOuterClass(T->getOuterClass());
  TemplateHead One = Head;
  One.Exact = false;
  if (Index) {
    One.Only = I;
    One.Slots = Slots;
  }
  TypeRepr *Written = Head.Params[I].Default;
  if (resolveArgsFor(One, Written, Range, Args) && Args.size() == Before + 1)
    return true;
  note(Range.Start,
       "the default of template parameter '" + Head.Params[I].Name +
           "' of '" + Head.Name + "' is used here");
  return false;
}

void Sema::noteInstantiation(const Decl *D, unsigned ErrorsBefore) {
  llvm::SMLoc Loc = Ctx.getInstantiationLoc(D);
  if (Diags.getNumErrors() == ErrorsBefore || !Loc.isValid())
    return;
  std::string Name;
  if (const auto *R = dyn_cast<RecordDecl>(D)) {
    Name = R->getQualifiedName();
  } else {
    if (const RecordDecl *Parent = cast<FunctionDecl>(D)->getParent())
      Name = Parent->getQualifiedName() + "::";
    // The arguments without the length kept in front of a pack.
    Name += D->getName().str() + "<";
    bool First = true;
    for (llvm::ArrayRef<TemplateArg> ForParam :
         argsByParam(D->getTemplate()->getParams(), D->getTemplateArgs()))
      for (const TemplateArg &Arg : ForParam) {
        Name += (First ? "" : ", ") + toString(Arg);
        First = false;
      }
    Name += ">";
  }
  note(Loc, "in the instantiation of '" + Name + "' requested here");
}

std::optional<uint64_t> Sema::checkValueArg(Expr *E, QualType ParamTy) {
  // Written in the body being checked, the expression is part of it and
  // can name its constexpr variables. Anywhere else - the type of a
  // parameter, of a member - it has a record of its own.
  BodyInfo Own;
  BodyInfo *Outer = Body;
  if (!Body || !Body->contains(E))
    Body = &Own;
  std::optional<uint64_t> Result;
  llvm::SaveAndRestore<unsigned> Value(CheckingValue, CheckingValue + 1);
  llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly, CompileTimeOnly + 1);
  if (checkExpr(E, ParamTy))
    if (Expr *Converted = convertTo(E, ParamTy, ConversionSite::Argument))
      if (std::optional<llvm::APSInt> V =
              evaluateConstant(Converted, "a template argument"))
        Result = V->getZExtValue();
  Body = Outer;
  return Result;
}

QualType Sema::instantiateClass(const TemplateDecl *T,
                                llvm::ArrayRef<TemplateArg> Args,
                                llvm::SMLoc Loc) {
  // Checking the template's code moves UseLoc; what is used next by the
  // code that asked for this is used where that code is.
  llvm::SaveAndRestore<llvm::SMLoc> KeepUse(UseLoc);
  if (needsNewStack()) {
    QualType Result;
    onNewStack([&] { Result = instantiateClass(T, Args, Loc); });
    return Result;
  }
  // Only for this class: what its members name is used by them.
  bool OnlyNamed = NamedByMemberAlias;
  llvm::SaveAndRestore<bool> Members(NamedByMemberAlias, false);
  RecordDecl *R = nullptr;
  auto Find = [&] {
    for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T))
      if (llvm::ArrayRef<TemplateArg>(I.Args) == Args)
        R = cast<RecordDecl>(I.D);
  };
  Find();
  if (!R && !PendingSpecializations.empty()) {
    declarePendingSpecializations(T->getName());
    Find();
  }
  // Not written out for these arguments: it is made from the partial
  // specialization that fits them best, if any does, or from the template.
  const TemplateDecl *Partial = nullptr;
  llvm::SmallVector<TemplateArg, 4> PartialArgs;
  if (!R && !Ctx.getPartialSpecializations(T).empty() &&
      !choosePartialSpecialization(T, Args, Loc, Partial, PartialArgs))
    return {};
  const TemplateDecl *From = Partial ? Partial : T;

  // What the check of the constraint looks up belongs to the class that
  // is made: it is checked once, and every module that uses the class
  // depends on how the check came out.
  UseSet ConstraintUses;
  if (!R && T->getRequiresClause() && FunctionsDeclared) {
    llvm::SaveAndRestore<UseSet *> Uses(CurUses,
                                        Deps ? &ConstraintUses : nullptr);
    if (!checkClassConstraint(T, Args, Loc, /*IsSpecialization=*/false))
      return {};
  }
  if (!R && !cast<RecordDecl>(From->getPattern())->isDefined()) {
    std::string Name = T->getName().str() + "<";
    for (size_t I = 0; I != Args.size(); ++I)
      Name += (I ? ", " : "") + toString(Args[I]);
    error(Loc, "'" + Name + ">' cannot be used: '" + T->getName() +
                   "' is declared without a definition, and there is no "
                   "specialization for these arguments");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return {};
  }
  // Whoever uses a specialization depends on the module it is written in.
  if (R && R->isSpecialization())
    noteName(R->getModule(), R->getSpecOwner());
  if (Partial)
    noteName(Partial->getModule(),
             cast<RecordDecl>(Partial->getPattern())->getSpecOwner());
  if (!R) {
    llvm::ArrayRef<TemplateArg> FromArgs = Partial ? PartialArgs : Args;
    R = cast<RecordDecl>(
        cloneSignature(From->getPattern(), Ctx, packSizes(From, FromArgs)));
    R->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
    if (Partial)
      R->setPartialSpecialization(Partial,
                                  Ctx.copyArray<TemplateArg>(PartialArgs));
    // The code of the class means what it means where it is written.
    R->setModule(From->getModule());
    R->setExported(T->isExported());
    R->setType(Ctx.createRecordType(R));
    declareMemberEnums(R, From->getFile());
    if (!enterInstantiation(T, R, Loc))
      return {};
    // Entered before its members are looked at: they may name the class
    // itself, as in "vector<T>* next".
    Ctx.addInstantiation(T, Args, R, Loc);
    if (T->getRequiresClause() && !FunctionsDeclared)
      AwaitingConstraint.push_back({R, Loc});
    if (Deps) {
      UseSet &Own = Deps->of(R);
      for (const UseSet::Name &N : ConstraintUses.Names)
        Own.addName(N.first, N.second);
      for (const Decl *D : ConstraintUses.Instances)
        Own.addInstance(D);
    }
    unsigned ErrorsBefore = Diags.getNumErrors();
    // The classes declared inside it first: a member of the class can
    // be an object of one, as in C++, where they are complete by then.
    forEachClassInside(R, [&](RecordDecl *C) {
      InstantiationScope Scope(*this, C);
      resolveFriendClasses(C);
      resolveMemberEnumTypes(C);
      checkRecordFields(C);
      resolveUsings(C);
      declareMemberTemplates(C, From->getFile());
    });
    noteInstantiation(R, ErrorsBefore);
    // Its aliases, as C++ makes them with the class: a mistake in one is
    // reported for these arguments. One may ask decltype about the
    // functions of the module, so they wait for those. A class only named
    // by a member alias is not made in C++: its aliases are resolved when
    // they are used.
    if (OnlyNamed)
      ;
    else if (FunctionsDeclared || T->getModule() != CheckedModule)
      forEachClassInside(R, [&](RecordDecl *C) {
        for (AliasDecl *A : C->getAliases())
          resolveAlias(A, Loc);
      });
    else
      AwaitingAliases.push_back(R);
    if (MembersDeclared)
      declareInstantiatedMembers(R);
    else
      AwaitingMembers.push_back(R);
  }
  noteInstance(R);
  return R->getType();
}

bool Sema::matchPartialSpecialization(const TemplateDecl *PS,
                                     llvm::ArrayRef<TemplateArg> Args,
                                     llvm::SmallVectorImpl<TemplateArg> &Own) {
  // As for a call of a function template: what the parameters stand for
  // is worked out from the arguments, and put into what is written after
  // the name. It is for the arguments if that gives them back exactly.
  llvm::ArrayRef<TypeRepr *> Written =
      cast<RecordDecl>(PS->getPattern())->getSpecArgs();
  const auto *Tail = Written.empty()
                         ? nullptr
                         : dyn_cast<PackExpansionTypeRepr>(Written.back());
  size_t Head = Written.size() - (Tail ? 1 : 0);
  if (Tail ? Args.size() < Head : Args.size() != Written.size())
    return false;
  size_t N = PS->getParams().size();
  bool HasPack = llvm::any_of(PS->getParams(), [](const TemplateParam &P) {
    return P.IsPack;
  });
  llvm::SmallVector<TemplateArg, 4> Deduced(N);
  PackDeduction Whole;
  unsigned Conflict;
  TemplateArg Other;
  if (!deduceArgList(PS, Written, Args, Deduced, Conflict, Other,
                     HasPack ? &Whole : nullptr))
    return false;
  // In the order of the parameters, a pack before the last parameter
  // with its length in front (argsByParam).
  Own.clear();
  for (size_t I = 0; I != N; ++I) {
    if (!PS->getParams()[I].IsPack) {
      if (Deduced[I].isNull())
        return false;
      Own.push_back(Deduced[I]);
      continue;
    }
    const PackDeduction &Pack = Whole.of(PS, I);
    if (!Pack.Found)
      return false;
    if (I + 1 != N)
      Own.push_back(TemplateArg::value(Ctx.getBuiltinType(BuiltinTypeKind::Size),
                                       Pack.Elements.size()));
    Own.append(Pack.Elements.begin(), Pack.Elements.end());
  }

  llvm::SmallVector<TemplateArg, 4> Substituted;
  DiagTrap Quiet;
  {
    ConstraintScope Scope(*this, PS->getModule(), PS->getFile(),
                          PS->getParams(), Own, PS->getNameLoc());
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    llvm::SMRange Range(PS->getNameLoc(), PS->getNameLoc());
    if (!resolveTemplateArgs(PS->getPrimary(), Written, Range, Substituted))
      return false;
  }
  return !Quiet.Errors &&
         llvm::ArrayRef<TemplateArg>(Substituted) == Args;
}

bool Sema::choosePartialSpecialization(const TemplateDecl *T,
                                       llvm::ArrayRef<TemplateArg> Args,
                                       llvm::SMLoc Loc,
                                       const TemplateDecl *&Chosen,
                                       llvm::SmallVectorImpl<TemplateArg> &Own) {
  Chosen = nullptr;
  struct Fit {
    const TemplateDecl *PS;
    llvm::SmallVector<TemplateArg, 4> Args;
  };
  llvm::SmallVector<Fit, 2> Fits;
  for (const TemplateDecl *PS : Ctx.getPartialSpecializations(T)) {
    Fit F{PS, {}};
    if (!matchPartialSpecialization(PS, Args, F.Args))
      continue;
    // One whose requires clause does not hold is not for these arguments
    // (spec §8.7).
    if (PS->getRequiresClause()) {
      if (!constraintsUsable(Loc, {}))
        return false;
      if (!checkTemplateConstraint(PS, F.Args, nullptr))
        continue;
    }
    Fits.push_back(std::move(F));
  }
  if (Fits.empty())
    return true;

  // The most specialized: whatever arguments it is for, the other ones
  // are for as well. Of two that are for the same arguments, the one
  // whose constraint says more.
  auto Better = [&](const TemplateDecl *A, const TemplateDecl *B) {
    int C = comparePartialSpecialization(A, B, aliasExpander());
    if (C == 0 && isPartialAtLeastAsSpecialized(A, B, aliasExpander()) &&
        isPartialAtLeastAsSpecialized(B, A, aliasExpander()))
      C = compareConstraints(A, B);
    return C < 0;
  };
  size_t Best = 0;
  for (size_t I = 1; I != Fits.size(); ++I)
    if (Better(Fits[I].PS, Fits[Best].PS))
      Best = I;
  for (size_t I = 0; I != Fits.size(); ++I) {
    if (I == Best || Better(Fits[Best].PS, Fits[I].PS))
      continue;
    std::string Name = T->getName().str() + "<";
    for (size_t J = 0; J != Args.size(); ++J)
      Name += (J ? ", " : "") + toString(Args[J]);
    error(Loc, "'" + Name + ">' is ambiguous: more than one partial "
                   "specialization of '" + T->getName() +
                   "' is for these arguments, and none of them is more "
                   "specialized than the others");
    for (const Fit &F : Fits)
      note(F.PS->getNameLoc(), "a partial specialization that fits is here");
    return false;
  }
  Chosen = Fits[Best].PS;
  Own.assign(Fits[Best].Args.begin(), Fits[Best].Args.end());
  return true;
}

/// Calls Visit with each name written in a type, also in its template
/// arguments, and says whether it is in a place from which deduction can
/// tell what it stands for (deduceTemplateArgs).
static void forEachNameIn(const TypeRepr *T,
                          llvm::function_ref<void(const NamedTypeRepr *)> Type,
                          llvm::function_ref<void(llvm::StringRef)> Value,
                          bool Everywhere = false);

/// The same for a list of arguments or parameters. An expansion that is
/// not the last of them is not looked at by deduction ("list<As...,
/// Bs...>" says nothing about As), as in C++ ([temp.deduct.type]/9),
/// unless Everywhere.
static void forEachNameInList(
    llvm::ArrayRef<TypeRepr *> List,
    llvm::function_ref<void(const NamedTypeRepr *)> Type,
    llvm::function_ref<void(llvm::StringRef)> Value, bool Everywhere = false) {
  for (size_t I = 0; I != List.size(); ++I)
    if (Everywhere || I + 1 == List.size() ||
        !isa<PackExpansionTypeRepr>(List[I]))
      forEachNameIn(List[I], Type, Value, Everywhere);
}

static void forEachNameIn(const TypeRepr *T,
                          llvm::function_ref<void(const NamedTypeRepr *)> Type,
                          llvm::function_ref<void(llvm::StringRef)> Value,
                          bool Everywhere) {
  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(T))
    return forEachNameIn(Ref->getReferent(), Type, Value, Everywhere);
  if (const auto *Ptr = dyn_cast<PointerTypeRepr>(T))
    return forEachNameIn(Ptr->getPointee(), Type, Value, Everywhere);
  if (const auto *Exp = dyn_cast<PackExpansionTypeRepr>(T))
    return forEachNameIn(Exp->getPattern(), Type, Value, Everywhere);
  if (const auto *Fn = dyn_cast<FunctionTypeRepr>(T)) {
    forEachNameIn(Fn->getReturnType(), Type, Value, Everywhere);
    forEachNameInList(Fn->getParams(), Type, Value, Everywhere);
    return;
  }
  if (const auto *V = dyn_cast<ValueTypeRepr>(T)) {
    const auto *Ref = dyn_cast<DeclRefExpr>(V->getValue());
    if (Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs())
      Value(Ref->getName());
    return;
  }
  const auto *Named = dyn_cast<NamedTypeRepr>(T);
  if (!Named || Named->getOuter())
    return;
  Type(Named);
  forEachNameInList(Named->getTemplateArgs(), Type, Value, Everywhere);
}

void Sema::declarePartialSpecialization(TemplateDecl *PS) {
  auto *Pattern = cast<RecordDecl>(PS->getPattern());
  llvm::SMRange NameRange(PS->getNameLoc(), PS->getNameLoc());
  const ModuleDecl *Mod = CurModule;
  if (!Pattern->getSpecQualifier().empty()) {
    if (!findModule(Pattern->getSpecQualifier(), NameRange, Mod))
      return;
    noteName(Mod, PS->getName());
  }
  auto *T = llvm::dyn_cast_if_present<TemplateDecl>(
      Mod->Names.lookup(PS->getName()));
  if (!T || !T->isClassTemplate()) {
    error(PS->getNameLoc(), "'" + PS->getName() +
                                "' is not a class template, so there is "
                                "nothing to specialize");
    return;
  }
  if (Mod != CurModule && !T->isExported()) {
    error(PS->getNameLoc(),
          "'" + PS->getName() + "' is not exported from module '" +
              Mod->getName() + "'; only declarations marked 'export' can be "
              "used from another module");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return;
  }
  std::string Written;
  {
    llvm::raw_string_ostream OS(Written);
    OS << T->getName() << '<';
    for (size_t I = 0; I != Pattern->getSpecArgs().size(); ++I) {
      if (I)
        OS << ", ";
      printTypeRepr(Pattern->getSpecArgs()[I], OS);
    }
    OS << '>';
  }

  // The arguments have to be ones the template takes: as many, and a type
  // where it takes a type. A pack expansion stands for the rest of them,
  // which only a parameter pack takes.
  llvm::ArrayRef<TemplateParam> Params = T->getParams();
  llvm::ArrayRef<TypeRepr *> Args = Pattern->getSpecArgs();
  bool PrimaryPack = !Params.empty() && Params.back().IsPack;
  const auto *Tail =
      Args.empty() ? nullptr : dyn_cast<PackExpansionTypeRepr>(Args.back());
  size_t Head = Args.size() - (Tail ? 1 : 0);
  size_t Fixed = Params.size() - PrimaryPack;
  if (Tail ? !PrimaryPack || Head < Fixed
           : PrimaryPack ? Head < Fixed : Head != Fixed) {
    error(PS->getNameLoc(),
          "'" + Written + "' has " + llvm::Twine(Args.size()) +
              " template argument" + (Args.size() == 1 ? "" : "s") +
              ", but '" + T->getName() + "' takes " +
              (PrimaryPack ? "at least " : "") + llvm::Twine(Fixed),
          NameRange);
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return;
  }
  for (size_t I = 0; I != Head; ++I) {
    const TemplateParam &P = Params[std::min(I, Params.size() - 1)];
    if (isa<ValueTypeRepr>(Args[I]) == (P.ValueType != nullptr))
      continue;
    error(PS->getNameLoc(),
          "template argument " + llvm::Twine(I + 1) + " of '" + Written +
              "' has to be " + (P.ValueType ? "a value" : "a type") +
              ", as parameter '" + P.Name + "' of '" + T->getName() + "' is",
          NameRange);
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return;
  }

  // Each parameter is worked out from the arguments, so each has to be
  // written among them where deduction looks (C++ [temp.class.spec]/8).
  llvm::StringSet<> Seen, Anywhere;
  for (bool Everywhere : {false, true}) {
    llvm::StringSet<> &Set = Everywhere ? Anywhere : Seen;
    forEachNameInList(
        Args,
        [&](const NamedTypeRepr *N) {
          if (N->getQualifier().empty() && !N->hasTemplateArgs())
            Set.insert(N->getName());
        },
        [&](llvm::StringRef Name) { Set.insert(Name); }, Everywhere);
  }
  for (const TemplateParam &P : PS->getParams()) {
    if (Seen.contains(P.Name))
      continue;
    error(PS->getNameLoc(),
          "'" + P.Name + "' cannot be worked out from the arguments of '" +
              Written + "': every template parameter of a partial "
              "specialization has to appear in them" +
              (Anywhere.contains(P.Name)
                   ? ", and not in a '...' that other arguments follow"
                   : ""),
          NameRange);
    return;
  }

  // "template<typename T> class box<T>" is the template once more: its
  // parameters, each in the place of one of the template's.
  bool Same = !Tail == !PrimaryPack && Args.size() == Params.size() &&
              Args.size() == PS->getParams().size();
  for (size_t I = 0; Same && I != Args.size(); ++I) {
    const TypeRepr *A = Args[I];
    if (const auto *Exp = dyn_cast<PackExpansionTypeRepr>(A))
      A = Exp->getPattern();
    const TemplateParam &P = PS->getParams()[I];
    if (const auto *V = dyn_cast<ValueTypeRepr>(A)) {
      const auto *Ref = dyn_cast<DeclRefExpr>(V->getValue());
      Same = Ref && Ref->getQualifier().empty() && Ref->getName() == P.Name;
    } else {
      const auto *N = dyn_cast<NamedTypeRepr>(A);
      Same = N && !N->isConst() && !N->getOuter() &&
             N->getQualifier().empty() && !N->hasTemplateArgs() &&
             N->getName() == P.Name;
    }
  }
  if (Same && !PS->getRequiresClause()) {
    error(PS->getNameLoc(),
          "'" + Written + "' is for every argument list, like '" +
              T->getName() + "' itself; a partial specialization has to "
              "be for fewer of them",
          NameRange);
    return;
  }

  // Where it may be written: as for a specialization (declareSpecialization),
  // with the template or with a class, class template or enum that the
  // arguments are made of. The latter is found by its name: what the
  // arguments stand for is only known for given arguments.
  llvm::StringRef Owner;
  if (T->getModule() == CurModule)
    Owner = T->getName();
  auto IsParam = [&](llvm::StringRef Name) {
    return llvm::any_of(PS->getParams(), [&](const TemplateParam &P) {
      return P.Name == Name;
    });
  };
  for (const TypeRepr *Arg : Args)
    forEachNameIn(
        Arg,
        [&](const NamedTypeRepr *N) {
          if (!Owner.empty() || IsParam(N->getName()) ||
              (!N->getQualifier().empty() &&
               N->getQualifier() != CurModule->getNamespace()))
            return;
          const Decl *D = CurModule->Names.lookup(N->getName());
          const auto *Class = llvm::dyn_cast_if_present<TemplateDecl>(D);
          if (llvm::isa_and_present<RecordDecl>(D) ||
              llvm::isa_and_present<EnumDecl>(D) ||
              (Class && Class->isClassTemplate()))
            Owner = D->getName();
        },
        [](llvm::StringRef) {});
  if (Owner.empty()) {
    error(PS->getNameLoc(),
          "'" + Written + "' cannot be specialized here: a partial "
              "specialization is written in the module of the template or "
              "in the module of a class or enum that its arguments are made "
              "of",
          NameRange);
    return;
  }

  // Two for the same arguments, with the same constraint.
  for (const TemplateDecl *Other : Ctx.getPartialSpecializations(T)) {
    if (!isPartialAtLeastAsSpecialized(PS, Other, aliasExpander()) ||
        !isPartialAtLeastAsSpecialized(Other, PS, aliasExpander()) ||
        !sameConstraint(PS->getRequiresClause(), Other->getRequiresClause()))
      continue;
    error(PS->getNameLoc(), "'" + Written + "' is partially specialized twice",
          NameRange);
    note(Other->getNameLoc(), "the other partial specialization is here");
    return;
  }

  // Nobody can have used the template for arguments it is for: those are
  // made of this module's classes, or the template is this module's, and
  // the partial specializations come before anything else in it.
  PS->setPrimary(T);
  PS->setExported(T->isExported());
  Pattern->setSpecOwner(Owner);
  Ctx.addPartialSpecialization(T, PS);
  CurModule->PartialSpecializations.push_back(PS);
}

void Sema::declarePendingSpecializations(llvm::StringRef Name) {
  std::vector<std::pair<RecordDecl *, TranslationUnit *>> Now;
  llvm::erase_if(PendingSpecializations, [&](const auto &P) {
    if (P.first->getName() != Name)
      return false;
    Now.push_back(P);
    return true;
  });
  if (Now.empty())
    return;
  // The class may be asked for in the middle of an instantiation; the
  // specializations are declared the way they are at the top of their
  // module.
  const ModuleDecl *Mod = Now.front().first->getModule();
  llvm::SaveAndRestore SavedScopes(Scopes);
  llvm::SaveAndRestore SavedModule(CurModule, const_cast<ModuleDecl *>(Mod));
  llvm::SaveAndRestore SavedFile(CurFile);
  llvm::SaveAndRestore<FunctionDecl *> SavedFunction(CurFunction, nullptr);
  llvm::SaveAndRestore<const RecordDecl *> SavedRecord(CurRecord, nullptr);
  llvm::SaveAndRestore<BodyInfo *> SavedBody(Body, nullptr);
  llvm::SaveAndRestore SavedLoops(LoopDepth, 0u);
  llvm::SaveAndRestore SavedIn(InInstantiation, false);
  llvm::SaveAndRestore SavedDepth(InstantiationDepth, 0u);
  llvm::SaveAndRestore<UseSet *> SavedUses(CurUses,
                                           Deps ? &Deps->of(Mod) : nullptr);
  llvm::SaveAndRestore<DiagTrap *> SavedTrap(Trap, nullptr);
  llvm::SaveAndRestore SavedUnevaluated(Unevaluated, false);
  Scopes.clear();
  Scopes.resize(1);
  for (auto [R, File] : Now) {
    CurFile = File;
    declareSpecialization(R);
  }
}

/// The name of a class, class template or enum of module M that T is
/// made of (forEachUserTypeIn). Empty if there is none.
static llvm::StringRef findUserTypeOf(QualType T, const ModuleDecl *M) {
  llvm::StringRef Found;
  forEachUserTypeIn(T, [&](const ModuleDecl *Home, llvm::StringRef Name) {
    if (Home != M)
      return false;
    Found = Name;
    return true;
  });
  return Found;
}

void Sema::declareSpecialization(RecordDecl *R) {
  llvm::SMRange NameRange(R->getNameLoc(), R->getNameLoc());
  const ModuleDecl *Mod = CurModule;
  if (!R->getSpecQualifier().empty()) {
    if (!findModule(R->getSpecQualifier(), NameRange, Mod))
      return;
    noteName(Mod, R->getName());
  }
  Decl *D = Mod->Names.lookup(R->getName());
  auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
  if (!T || !T->isClassTemplate()) {
    error(R->getNameLoc(), "'" + R->getName() +
                               "' is not a class template, so there is "
                               "nothing to specialize");
    return;
  }
  if (Mod != CurModule && !T->isExported()) {
    error(R->getNameLoc(),
          "'" + R->getName() + "' is not exported from module '" +
              Mod->getName() + "'; only declarations marked 'export' can be "
              "used from another module");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return;
  }
  // A class template is specialized with a class, a variable template
  // with a variable.
  if (cast<RecordDecl>(T->getPattern())->isVariableTemplate() !=
      R->isVariableTemplate()) {
    error(R->getNameLoc(),
          R->isVariableTemplate()
              ? "'" + R->getName() + "' is a class template; it is "
                    "specialized with a class, not a variable"
              : "'" + R->getName() + "' is a variable template; it is "
                    "specialized with a variable, not a class");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return;
  }
  llvm::SmallVector<TemplateArg, 2> Args;
  if (!resolveTemplateArgs(T, R->getSpecArgs(), NameRange, Args))
    return;
  std::string Name = T->getName().str() + "<";
  for (size_t I = 0; I != Args.size(); ++I)
    Name += (I ? ", " : "") + toString(Args[I]);
  Name += ">";

  // Where it may be written: with the template, or with a class or class
  // template that the arguments are made of ("hash<Point*>" and
  // "hash<pair<Point, Point>>" with Point). Whoever can write the
  // specialized type down has named that class, so it has read this
  // module and cannot miss the specialization. And two modules can each
  // write one only if each can name a class of the other, which takes
  // imports in a circle.
  //
  // The name found is also the one the specialization is filed under for
  // incremental builds: code that uses the type depends on that name.
  llvm::StringRef Owner;
  if (T->getModule() == CurModule)
    Owner = T->getName();
  for (const TemplateArg &Arg : Args)
    if (Owner.empty() && !Arg.IsValue)
      Owner = findUserTypeOf(Arg.Ty, CurModule);
  if (Owner.empty()) {
    error(R->getNameLoc(),
          "'" + Name + "' cannot be specialized here: a specialization is "
              "written in the module of the template or in the module of a "
              "class or enum that its arguments are made of");
    return;
  }

  for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T)) {
    if (llvm::ArrayRef<TemplateArg>(I.Args) != llvm::ArrayRef<TemplateArg>(Args))
      continue;
    const auto *Earlier = cast<RecordDecl>(I.D);
    if (Earlier->isSpecialization()) {
      error(R->getNameLoc(), "'" + Name + "' is specialized twice");
      note(Earlier->getNameLoc(), "the other specialization is here");
    } else {
      error(R->getNameLoc(), "'" + Name + "' is specialized after it has "
                                 "been used");
      note(Ctx.getInstantiationLoc(Earlier), "it is used here");
    }
    return;
  }

  R->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
  R->setExported(T->isExported());
  R->setSpecOwner(Owner);
  Ctx.addSpecialization(T, Args, R);
  // A specialization is for arguments the template accepts. Whether it
  // is can only be told when the functions of the module are known.
  if (T->getRequiresClause())
    AwaitingConstraint.push_back({R, R->getNameLoc()});
  CurModule->Specializations.push_back(R);
}

void Sema::inClassOf(const RecordDecl *R, llvm::function_ref<void()> Fn) {
  if (!R) {
    Fn();
    return;
  }
  if (!R->isInstantiated()) {
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
    Fn();
    return;
  }
  unsigned ErrorsBefore = Diags.getNumErrors();
  {
    InstantiationScope Scope(*this, R);
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
    Fn();
  }
  noteInstantiation(R->getInstantiation(), ErrorsBefore);
}

void Sema::forEachClassInside(RecordDecl *R,
                              llvm::function_ref<void(RecordDecl *)> Fn) {
  for (RecordDecl *N : R->getNested())
    forEachClassInside(N, Fn);
  Fn(R);
}

void Sema::declareInstantiatedMembers(RecordDecl *R) {
  unsigned ErrorsBefore = Diags.getNumErrors();
  forEachClassInside(R, [&](RecordDecl *C) {
    InstantiationScope Scope(*this, C);
    declareConstructors(C);
    for (FunctionDecl *Method : C->getMethods())
      declareMethod(C, Method);
    for (FunctionDecl *Friend : C->getFriends())
      declareMethod(C, Friend);
    if (FunctionsDeclared || C->getModule() != CheckedModule)
      resolveFriendFunctions(C);
    else
      AwaitingFriendFunctions.push_back(C);
    declareSpecialMembers(C);
  });
  noteInstantiation(R, ErrorsBefore);
}

FunctionDecl *Sema::instantiateFunction(const TemplateDecl *T,
                                        llvm::ArrayRef<TemplateArg> Args,
                                        llvm::SMLoc Loc) {
  // Checking the template's code moves UseLoc; what is used next by the
  // code that asked for this is used where that code is.
  llvm::SaveAndRestore<llvm::SMLoc> KeepUse(UseLoc);
  if (needsNewStack()) {
    FunctionDecl *Result = nullptr;
    onNewStack([&] { Result = instantiateFunction(T, Args, Loc); });
    return Result;
  }
  FunctionDecl *F = nullptr;
  for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T))
    if (llvm::ArrayRef<TemplateArg>(I.Args) == Args)
      F = cast<FunctionDecl>(I.D);

  if (!F) {
    const auto *Pattern = cast<FunctionDecl>(T->getPattern());
    const RecordDecl *Outer = T->getOuterClass();
    // A parameter pack of the function stands for a pack of the template
    // or, in a member template, for one of its class:
    // "template<typename U> void f(U u, Ts... rest)".
    PackSizes Sizes = packSizes(T, Args);
    if (Outer && Outer->getTemplate())
      Sizes.append(
          packSizes(Outer->getPatternTemplate(), Outer->getPatternArgs()));
    F = cast<FunctionDecl>(cloneSignature(Pattern, Ctx, Sizes));
    F->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
    F->setModule(T->getModule());
    F->setExported(T->isExported());
    F->setParent(Outer);
    if (!enterInstantiation(T, F, Loc))
      return nullptr;
    Ctx.addInstantiation(T, Args, F, Loc);
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, F);
      llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, Outer);
      // The rules of an operator that depend on the types.
      // A friend is not a member: it takes every operand.
      if (resolveSignature(F) && F->isOperator())
        checkOperatorDecl(F, F->isFriend() ? nullptr
                                           : const_cast<RecordDecl *>(Outer));
    }
    noteInstantiation(F, ErrorsBefore);
  }
  noteInstance(F);
  // A signature that failed leaves the return type null.
  return F->getReturnType() ? F : nullptr;
}

void Sema::checkInstantiatedMemberInits() {
  // A module read for its declarations checks a body only for its return
  // type, or to run it while compiling (prepareBody). Then it becomes
  // code, which evaluates the initializers of the classes it creates.
  if (InterfaceOnly && OnlyForReturnType)
    return;
  // Every instantiated class, not only those of this module: one may have
  // been created by a module that was only read for its declarations.
  // Checking an initializer can instantiate more classes, so the list is
  // walked by index.
  for (size_t I = 0; I != Ctx.getAllInstantiations().size(); ++I) {
    if (auto *R = dyn_cast<RecordDecl>(Ctx.getAllInstantiations()[I]))
      checkInstantiatedMemberInits(R);
  }
}

void Sema::checkInstantiatedMemberInits(RecordDecl *R) {
  // Members whose types wait for the functions of the module: checked
  // once they are known. A value that runs code can get here first.
  if (R->isLateChecked() || hasPending(R))
    return;
  R->setLateChecked();
  unsigned ErrorsBefore = Diags.getNumErrors();
  {
    InstantiationScope Scope(*this, R);
    checkDefaultMemberInits(R);
  }
  noteInstantiation(R->getInstantiation(), ErrorsBefore);
  for (RecordDecl *N : R->getNested())
    checkInstantiatedMemberInits(N);
}

void Sema::checkInstantiatedBody(FunctionDecl *F) {
  // Checking the template's code moves UseLoc; what is used next by the
  // code that asked for this is used where that code is.
  llvm::SaveAndRestore<llvm::SMLoc> KeepUse(UseLoc);
  if (F->isLateChecked())
    return;
  if (needsNewStack()) {
    onNewStack([&] { checkInstantiatedBody(F); });
    return;
  }
  F->setLateChecked();
  // An instance's code is made by the module that uses it, also when it
  // is first used inside a body checked only for its return type (one of
  // another module, or of this one asked for by a constraint).
  llvm::SaveAndRestore<bool> MakeCode(OnlyForReturnType, false);
  // A member function is checked with the template arguments of its class.
  const Decl *Instance = F->getTemplate() ? static_cast<const Decl *>(F)
                                          : F->getParent();
  unsigned ErrorsBefore = Diags.getNumErrors();
  {
    InstantiationScope Scope(*this, Instance, F);
    if (F->getBody() && F->getReturnType())
      checkFunctionBody(F);
  }
  // The initializers of classes that the body was the first to name.
  checkInstantiatedMemberInits();
  // For a member of a class template: the code that called it, which
  // says more than where the class was first named.
  if (Diags.getNumErrors() != ErrorsBefore && F->getParent() &&
      Ctx.getFirstUse(F).Loc.isValid())
    noteUses(F);
  else
    noteInstantiation(Instance, ErrorsBefore);
}

void Sema::checkUsedInstantiations() {
  checkInstantiatedMemberInits();
  // In the order they were first used, which is the order their errors
  // are best reported in. Checking one body adds the functions it uses.
  while (FunctionDecl *F = Ctx.takeUsedInstantiation())
    checkInstantiatedBody(F);
}

//===----------------------------------------------------------------------===//
// Which functions are used
//===----------------------------------------------------------------------===//

/// The class of a member of class type, null for any other member.
static const RecordDecl *getMemberClass(const FieldDecl *F) {
  return F->getType() && F->getType()->isRecord()
             ? F->getType()->getRecordDecl()
             : nullptr;
}

void Sema::markUsed(const FunctionDecl *F) {
  if (!F || Unevaluated)
    return;
  const RecordDecl *R = F->getParent();
  // "~T() = default;" is a function with an empty body, called like any
  // destructor; the members are destroyed after its body.
  if (R && F->isDefaulted() && !F->isDestructor()) {
    // A constructor of a class with virtual bases is a function even when
    // the compiler writes it; one of a class made from a template is
    // written where it is first used.
    if (F->isSynthesized() && R->isInstantiated())
      checkSynthesizedBody(const_cast<FunctionDecl *>(F));
    // Copying a class the compiler's way copies each member its own way,
    // and so on for the other special members.
    bool IsCopy = F == R->getCopyConstructor();
    bool IsMove = F == R->getMoveConstructor();
    // Default code it uses is computed with its own body
    // (checkSynthesizedBody), not with the code that uses it.
    llvm::SaveAndRestore<bool> Elsewhere(DefaultUsesElsewhere, true);
    for (const FieldDecl *Field : R->getFields()) {
      const RecordDecl *M = getMemberClass(Field);
      if (!M)
        continue;
      if (IsCopy || IsMove)
        markCopyOrMoveUsed(M, IsMove);
      else if (F->isConstructor()) {
        if (!Field->getDefaultInit())
          markDefaultInitUsed(M);
      } else if (F->isDestructor())
        markDestroyUsed(Field->getType());
      else
        markAssignUsed(M, F == R->getMoveAssignment());
    }
    return;
  }
  bool FromTemplate = F->isInstantiated();
  if (!FromTemplate || !F->getBody())
    return;
  // Whoever uses the function depends on what its body looks up.
  noteInstance(F);
  if (F->isUsed())
    return;
  auto *Fn = const_cast<FunctionDecl *>(F);
  Fn->setUsed();
  Ctx.setFirstUse(F, {UseLoc, CurFunction});
  Ctx.addUsedInstantiation(Fn);
}

void Sema::noteUses(const FunctionDecl *F) {
  for (unsigned Depth = 0; F && Depth != 8; ++Depth) {
    ASTContext::FirstUse Use = Ctx.getFirstUse(F);
    if (!Use.Loc.isValid())
      return;
    const RecordDecl *R = F->getParent();
    if (R && (F->isConstructor() || F->isDestructor()))
      note(Use.Loc, llvm::Twine("the ") +
                        (F->isConstructor() ? "constructor" : "destructor") +
                        " of '" + R->getQualifiedName() + "' is used here");
    else
      note(Use.Loc, "'" + (R ? R->getQualifiedName() + "::" : std::string()) +
                        F->getName() + "' is used here");
    F = Use.In;
  }
}

void Sema::markCopyOrMoveUsed(const RecordDecl *R, bool IsMove) {
  markDestroyUsed(R->getType());
  if (R->hasTrivialCopy())
    return;
  // A class without a move constructor is copied instead.
  const FunctionDecl *Ctor = IsMove ? R->getMoveConstructor() : nullptr;
  if (!Ctor) {
    Ctor = R->getCopyConstructor();
    IsMove = false;
  }
  if (!Ctor) // not possible at all, which is reported where it is asked for
    return;
  if (!Ctor->isDefaulted() || Ctor->isSynthesized()) {
    markUsed(Ctor);
    if (!Unevaluated)
      checkImmediateCopy(Ctor, /*Assign=*/false);
    // "T(const T&, int32_t n = 0)": every copy passes the default, at
    // what is copied.
    checkDefaultArgs(Ctor, 1, UseLoc);
    return;
  }
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = getMemberClass(F))
      markCopyOrMoveUsed(M, IsMove);
}

void Sema::markAssignUsed(const RecordDecl *R, bool IsMove) {
  if (R->hasTrivialCopy())
    return;
  const FunctionDecl *Op = IsMove ? R->getMoveAssignment() : nullptr;
  if (!Op) {
    Op = R->getCopyAssignment();
    IsMove = false;
  }
  if (!Op)
    return;
  if (!Op->isDefaulted()) {
    markUsed(Op);
    if (!Unevaluated)
      checkImmediateCopy(Op, /*Assign=*/true);
    // An operator= that returns an object leaves a temporary behind.
    if (Op->getReturnType())
      markDestroyUsed(Op->getReturnType());
    return;
  }
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = getMemberClass(F))
      markAssignUsed(M, IsMove);
}

void Sema::inDefaultArgScope(const FunctionDecl *F,
                             llvm::function_ref<void()> Check) {
  const RecordDecl *R = F->getParent();
  // Code of its own, not part of whatever is being checked: no local
  // variables, no 'this' (C++ allows neither), its own record. It runs in
  // the program, whatever asked for it.
  auto InOwnScope = [&] {
    llvm::SaveAndRestore<FunctionDecl *> NoFunction(CurFunction, nullptr);
    llvm::SaveAndRestore<unsigned> NotCompiling(CompileTimeOnly, 0);
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, R);
    llvm::SaveAndRestore<unsigned> Loops(LoopDepth, 0);
    llvm::SaveAndRestore<DiagTrap *> NoTrap(Trap, nullptr);
    llvm::SaveAndRestore<bool> Evaluated(Unevaluated, false);
    Check();
  };
  if (F->getTemplate()) {
    // Made from a function template: with what its parameters stand for.
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, F, F);
      InOwnScope();
    }
    noteInstantiation(F, ErrorsBefore);
  } else if (R && R->isInstantiated()) {
    // A member of a class made from a template: with the class's.
    llvm::SaveAndRestore<UseSet *> Uses(CurUses, Deps ? &Deps->of(R)
                                                      : CurUses);
    inClassOf(R, InOwnScope);
  } else {
    // Looked up where any code of the module sees it, and part of the
    // interface of the class or of the function's name: a call in
    // another module evaluates it.
    llvm::SaveAndRestore<UseSet *> Uses(
        CurUses, Deps ? &Deps->of(R ? static_cast<const Decl *>(R) : F)
                      : CurUses);
    llvm::SaveAndRestore SavedScopes(Scopes);
    Scopes.resize(std::min<size_t>(Scopes.size(), 1));
    InOwnScope();
  }
}

bool Sema::checkDefaultArg(const FunctionDecl *F, ParamDecl *P,
                           llvm::SMLoc Loc) {
  if (P->getBodyInfo())
    return true;
  if (P->isLateChecked())
    return false; // reported when it was checked
  if (P->isCheckingDefault()) {
    // "void f(int32_t n = f())": the call needs the value being worked out.
    error(Loc,
          "the default argument of parameter '" + P->getName() + "' of '" +
              F->getName() + "' is needed to work out itself");
    note(P->getDefaultArg()->getLoc(), "the default argument is here");
    return false;
  }
  if (!P->getType())
    return false;
  P->setCheckingDefault(true);
  BodyInfo *Info = Ctx.createBodyInfo(P->getFirstExpr(), P->getNumExprs());
  bool Valid = false;
  bool PerUse = false;
  inDefaultArgScope(F, [&] {
    // Its immediate invocations are computed where it is used (CWG2631):
    // here only whether there are any is found out.
    llvm::SaveAndRestore<BodyInfo *> In(Body, Info);
    DeferScope Defer(*this, P);
    unsigned Before = Diags.getNumErrors();
    Expr *E = P->getDefaultArg();
    QualType T = P->getType();
    bool Checked =
        checkExpr(E, T) && convertTo(E, T, ConversionSite::Argument);
    Valid = Checked && Diags.getNumErrors() == Before;
    PerUse = Defer.found();
  });
  P->setCheckingDefault(false);
  P->setLateChecked();
  if (PerUse)
    P->setComputedPerUse();
  if (Valid)
    P->setBodyInfo(Info);
  return Valid;
}

void Sema::markDefaultInitUsed(const RecordDecl *R, llvm::SMLoc Loc,
                               bool FromList) {
  // Where the object is made: where the default arguments of its
  // constructor, and of those of its members, are used.
  if (!Loc.isValid())
    Loc = UseLoc;
  markDestroyUsed(R->getType());
  if (!Unevaluated)
    checkImmediateDefault(R, Loc);
  if (const FunctionDecl *Ctor = R->getDefaultConstructor()) {
    markUsed(Ctor);
    // "T(int32_t n = 0)": its default arguments, which the creation of
    // every such object passes.
    checkDefaultArgs(Ctor, 0, Loc);
    return;
  }
  // Without a constructor, the members get their default values, and
  // are made, as the constructor the compiler would write in C++ does:
  // where that is, the class. The elements of a std::array are made where
  // the array is, as those of a C array.
  bool Elements = R->getFields().size() == 1 && R->getFields()[0]->isArray();
  llvm::SaveAndRestore<UseSite> Implicit(CurrentSite);
  // What the members cannot compute is in the constructor the compiler
  // writes, at the class; it is reported where the object is made, as C++
  // does, with a note at the class.
  bool AtClass = !FromList && !Elements && !Unevaluated && !DeferImmediates;
  llvm::SMLoc MadeAt = Loc;
  size_t Before = PendingImmediates.size();
  llvm::scope_exit Blame([&] {
    if (!AtClass)
      return;
    for (size_t I = Before; I < PendingImmediates.size(); ++I) {
      PendingImmediate &P = PendingImmediates[I];
      if (P.Diags.empty())
        P.Diags.push_back(
            {HeldDiag::Error, P.Loc, immediateNameMessage(P.Callee), {P.Range}});
      P.Diags.push_back({HeldDiag::Note, MadeAt,
                         "in the object of '" + R->getName().str() +
                             "' made here without a value",
                         {}});
      P.AtUse = true;
      P.Loc = MadeAt;
      P.Range = llvm::SMRange(MadeAt, MadeAt);
    }
  });
  // Left out of "T{...}", it is made as from "{}": its default values are
  // part of that initialization, at its '}' (Loc).
  if (!Unevaluated)
    useMemberDefaults(R, FromList ? Loc : R->getNameLoc(),
                      /*Fresh=*/!FromList, nullptr);
  if (AtClass) {
    CurrentSite = {R->getNameLoc(), nullptr, R, Body};
    Loc = R->getNameLoc();
  }
  // A union holds one member: the one with a default value, or else the
  // first.
  if (R->isUnion()) {
    if (!R->getDefaultUnionMember() && !R->getFields().empty())
      if (const RecordDecl *M = getMemberClass(R->getFields()[0]))
        markDefaultInitUsed(M, Loc, FromList);
    return;
  }
  // No constructor: the members are created from their defaults, whose
  // expressions were checked with the class.
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = getMemberClass(F); M && !F->getDefaultInit())
      markDefaultInitUsed(M, Loc, FromList);
}

void Sema::markDestroyUsed(QualType T) {
  // In a requires-clause nothing is used (markUsed), and the class must
  // not be remembered as done.
  if (!T || !T->isRecord() || Unevaluated)
    return;
  const RecordDecl *R = T->getRecordDecl();
  if (!DestroyMarked.insert(R).second)
    return;
  if (const FunctionDecl *D = R->getDestructor())
    markUsed(D);
  // With or without a destructor of its own, the members go as well.
  // Those of a union only where its destructor says so.
  if (R->isUnion())
    return;
  for (const FieldDecl *F : R->getFields())
    markDestroyUsed(F->getType());
}

//===----------------------------------------------------------------------===//
// Calls of function templates
//===----------------------------------------------------------------------===//

QualType Sema::resolveOrDeduceType(const TypeRepr *Written,
                                   llvm::ArrayRef<Expr *> Args,
                                   bool AllowAuto) {
  QualType Ty;
  const TemplateDecl *Template;
  {
    llvm::SaveAndRestore For(BareFor, Written);
    llvm::SaveAndRestore<const TemplateDecl *> Found(BareTemplate, nullptr);
    Ty = resolveType(Written, AllowAuto);
    Template = BareTemplate;
  }
  if (!Template)
    return Ty;
  Ty = deduceClassTemplate(Template, Args, Written);
  const auto *Named = dyn_cast<NamedTypeRepr>(Written);
  return Ty && Named && Named->isConst() ? Ty.withConst() : Ty;
}

QualType Sema::deduceClassTemplate(const TemplateDecl *T,
                                   llvm::ArrayRef<Expr *> Args,
                                   const TypeRepr *Written) {
  // "std::vector v = {1, 2, 3};": the elements are the values, and the
  // ways of creating the object are its constructors that take a
  // std::initializer_list, each element against the type of the elements.
  InitListExpr *List = nullptr;
  if (Args.size() == 1)
    if (auto *L = dyn_cast<InitListExpr>(Args[0]); L && L->isBracedList()) {
      List = L;
      if (!expandArgs(L, L->getArgs()))
        return {};
      Args = argsOf(L);
      for (Expr *Arg : Args)
        if (auto *Inner = dyn_cast<InitListExpr>(Arg);
            Inner && Inner->isBracedList()) {
          error(Arg->getLoc(),
                "the template arguments of '" + T->getName() +
                    "' cannot be worked out from an element written "
                    "'{...}'; write them: '" + T->getName() + "<...>'",
                Arg->getRange());
          return {};
        }
    }
  // The values first: their types are what there is to go by. A literal
  // has the type it has on its own.
  bool Valid = true;
  for (Expr *Arg : Args) {
    if (isa<PackExpansionExpr>(Arg)) {
      error(Arg->getLoc(),
            "the template arguments of '" + T->getName() +
                "' cannot be worked out from a pack; write them: '" +
                T->getName() + "<...>'",
            Arg->getRange());
      Valid = false;
    } else if (!typeOf(Arg)) {
      Valid &= !checkExpr(Arg).isNull();
    }
  }
  if (!Valid)
    return {};
  llvm::SMLoc Loc = Written->getRange().Start;
  // "Box{b}" with b a Box<int32_t> is a copy of b, as in C++.
  if (!List && Args.size() == 1 && typeOf(Args[0])->isRecord()) {
    const RecordDecl *R = typeOf(Args[0])->getRecordDecl();
    if (R->getTemplate() == T)
      return R->getType();
  }

  const auto *Pattern = cast<RecordDecl>(T->getPattern());
  size_t NumParams = T->getParams().size();
  bool HasPack = NumParams != 0 && T->getParams().back().IsPack;
  // What one way of creating an object says the arguments are: the
  // parameters of a constructor, or the members of a class without
  // constructors, against the values.
  llvm::SmallVector<llvm::SmallVector<TemplateArg, 2>, 2> Found;
  // Guide: for a constructor template, the parameters of the class and
  // then its own, which are worked out as well and then dropped.
  // Known: a parameter that is not worked out from a value, as its index
  // and what it stands for.
  auto Try = [&](llvm::ArrayRef<const TypeRepr *> Params,
                 const TemplateDecl *Guide = nullptr,
                 const TemplateDecl *CtorTemplate = nullptr,
                 std::optional<std::pair<unsigned, TemplateArg>> Known = {}) {
    if (Params.size() != Args.size() || HasPack)
      return;
    if (!Guide)
      Guide = T;
    llvm::SmallVector<TemplateArg, 2> Deduced(Guide->getParams().size());
    if (Known)
      Deduced[Known->first] = Known->second;
    for (size_t I = 0; I != Args.size(); ++I) {
      // Passing by value or to "const T&" drops the const of the value.
      QualType A = typeOf(Args[I]);
      const auto *Ref = dyn_cast<ReferenceTypeRepr>(Params[I]);
      if (!Ref || Ref->isRValue())
        A = A.withoutConst();
      unsigned Conflict;
      TemplateArg Other;
      if (!deduceTemplateArgs(Guide, Params[I], A, Deduced, Conflict, Other))
        return;
    }
    for (const TemplateArg &Arg : Deduced)
      if (Arg.isNull())
        return;
    llvm::SmallVector<TemplateArg, 2> ClassArgs(Deduced.begin(),
                                                Deduced.begin() + NumParams);
    // What the constructor template requires holds for these arguments,
    // or it is not a way of creating the object. That is asked of the
    // class it would be a member of.
    if (CtorTemplate && CtorTemplate->getRequiresClause()) {
      QualType Class = instantiateClass(T, ClassArgs, Loc);
      if (!Class)
        return;
      const RecordDecl *R = Class->getRecordDecl();
      size_t Index = llvm::find(Pattern->getConstructorTemplates(),
                                CtorTemplate) -
                     Pattern->getConstructorTemplates().begin();
      llvm::ArrayRef<TemplateArg> Own(Deduced);
      if (!checkTemplateConstraint(R->getConstructorTemplates()[Index],
                                   Own.drop_front(NumParams), nullptr))
        return;
    }
    if (!llvm::is_contained(Found, ClassArgs))
      Found.push_back(std::move(ClassArgs));
  };
  llvm::SmallVector<const TypeRepr *, 4> Params;
  // The element type in "initializer_list<T>", "const initializer_list<T>&".
  auto ListElement = [](const FunctionDecl *Ctor) -> const TypeRepr * {
    if (!Ctor->takesOneArgument())
      return nullptr;
    const TypeRepr *P = Ctor->getParams()[0]->getTypeRepr();
    if (const auto *Ref = llvm::dyn_cast_or_null<ReferenceTypeRepr>(P))
      P = Ref->getReferent();
    const auto *Named = llvm::dyn_cast_or_null<NamedTypeRepr>(P);
    if (!Named || Named->getName() != "initializer_list" ||
        Named->getTemplateArgs().size() != 1 ||
        (!Named->getQualifier().empty() && Named->getQualifier() != "std"))
      return nullptr;
    return Named->getTemplateArgs()[0];
  };
  for (const FunctionDecl *Ctor : Pattern->getConstructors()) {
    if (List) {
      if (const TypeRepr *Elem = ListElement(Ctor)) {
        Params.assign(Args.size(), Elem);
        Try(Params);
      }
      continue;
    }
    if (Ctor->hasParamPacks())
      continue;
    Params.clear();
    for (const ParamDecl *P : Ctor->getParams())
      Params.push_back(P->getTypeRepr());
    Try(Params);
  }
  for (const TemplateDecl *CT : Pattern->getConstructorTemplates()) {
    const auto *Ctor = cast<FunctionDecl>(CT->getPattern());
    if (List || Ctor->hasParamPacks())
      continue;
    TemplateDecl *&Guide = DeductionGuides[CT];
    if (!Guide) {
      llvm::SmallVector<TemplateParam, 4> Both(T->getParams().begin(),
                                               T->getParams().end());
      Both.append(CT->getParams().begin(), CT->getParams().end());
      Guide = Ctx.create<TemplateDecl>(T->getName(), T->getNameLoc(),
                                       Ctx.copyArray<TemplateParam>(Both),
                                       const_cast<Decl *>(T->getPattern()),
                                       T->getRange());
      Guide->setModule(T->getModule());
      Guide->setFile(T->getFile());
    }
    Params.clear();
    for (const ParamDecl *P : Ctor->getParams())
      Params.push_back(P->getTypeRepr());
    Try(Params, Guide, CT);
  }
  // "std::array a{1, 2, 3}", "std::array a = {1, 2, 3}": each value
  // against the type of the elements, and N is how many there are, as
  // C++'s deduction guide for std::array says.
  const FieldDecl *Elements =
      Pattern->getFields().size() == 1 && Pattern->getFields()[0]->isArray()
          ? Pattern->getFields()[0]
          : nullptr;
  if (Elements && !Pattern->hasConstructors()) {
    const auto *Bound = dyn_cast<DeclRefExpr>(Elements->getBound());
    for (unsigned I = 0; Bound && I != NumParams; ++I) {
      const TemplateParam &P = T->getParams()[I];
      if (P.Name != Bound->getName() || !P.ValueType || P.TypeNamesParam)
        continue;
      if (QualType CountTy = valueParamType(P, T); CountTy && !Args.empty()) {
        Params.assign(Args.size(), Elements->getTypeRepr());
        Try(Params, nullptr, nullptr,
            std::pair{I, TemplateArg::value(CountTy, Args.size())});
      }
    }
  } else if (!List && !Pattern->hasConstructors() && !Pattern->isUnion() &&
             HasPack) {
    // "overloaded{f, g}", "tuple{1, 2.5}": an aggregate whose last member
    // (or base) is a pack takes the values left after the others, each
    // against its type, as C++20 does. A pack anywhere else, or a second
    // one, says nothing.
    llvm::ArrayRef<FieldDecl *> Fields = Pattern->getFields();
    llvm::StringRef PackName = T->getParams().back().Name;
    size_t Head = Fields.size() - (Fields.empty() ? 0 : 1);
    bool Shape = !Fields.empty() && Fields.back()->isPack() &&
                 Fields.back()->getPacks().size() == 1 &&
                 Fields.back()->getPacks()[0] == PackName &&
                 Args.size() >= Head &&
                 llvm::none_of(Fields.drop_back(), [](const FieldDecl *F) {
                   return F->isPack();
                 });
    llvm::SmallVector<TemplateArg, 4> Deduced(NumParams);
    llvm::SmallVector<TemplateArg, 4> Elements;
    size_t Slot = NumParams - 1;
    unsigned Conflict;
    TemplateArg Other;
    for (size_t I = 0; Shape && I != Args.size(); ++I) {
      // Each value is passed by value, so its const is dropped.
      QualType A = typeOf(Args[I]).withoutConst();
      if (I < Head) {
        Shape = deduceTemplateArgs(T, Fields[I]->getTypeRepr(), A, Deduced,
                                   Conflict, Other);
        continue;
      }
      Deduced[Slot] = {};
      Shape = deduceTemplateArgs(T, Fields.back()->getTypeRepr(), A, Deduced,
                                 Conflict, Other) &&
              !Deduced[Slot].isNull();
      if (Shape)
        Elements.push_back(Deduced[Slot]);
    }
    for (size_t I = 0; Shape && I != Slot; ++I)
      Shape = !Deduced[I].isNull();
    if (Shape) {
      llvm::SmallVector<TemplateArg, 4> ClassArgs(Deduced.begin(),
                                                  Deduced.begin() + Slot);
      ClassArgs.append(Elements.begin(), Elements.end());
      Found.push_back(std::move(ClassArgs));
    }
  } else if (!List && !Pattern->hasConstructors() && !Pattern->isUnion()) {
    // The first members, one for each value.
    Params.clear();
    for (const FieldDecl *F : Pattern->getFields())
      if (Params.size() != Args.size())
        Params.push_back(F->getTypeRepr());
    Try(Params);
  }

  auto Name = [&](llvm::ArrayRef<TemplateArg> List) {
    std::string Out = T->getName().str() + "<";
    for (const TemplateArg &Arg : List)
      Out += (Out.back() == '<' ? "" : ", ") + toString(Arg);
    return Out + ">";
  };
  if (Found.empty()) {
    if (Args.empty())
      error(Loc,
            "'" + T->getName() + "' is a class template, and there are no "
            "values here to work out which one from; write its template "
            "arguments: '" + T->getName() + "<...>'",
            Written->getRange());
    else
      error(Loc,
            "the template arguments of '" + T->getName() +
                "' cannot be worked out from " +
                (Args.size() == 1 ? "this value" : "these values") +
                "; write them: '" + T->getName() + "<...>'",
            Written->getRange());
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return {};
  }
  if (Found.size() > 1) {
    error(Loc,
          "'" + T->getName() + "' could be '" + Name(Found[0]) + "' or '" +
              Name(Found[1]) + "' here; write the template arguments",
          Written->getRange());
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return {};
  }
  return instantiateClass(T, Found[0], Loc);
}

Sema::PackDeduction &Sema::PackDeduction::of(const TemplateDecl *T,
                                             unsigned Param) {
  if (Param + 1 == T->getParams().size())
    return *this;
  for (size_t I = 0; I != EarlierParams.size(); ++I)
    if (EarlierParams[I] == Param)
      return Earlier[I];
  EarlierParams.push_back(Param);
  return Earlier.emplace_back();
}

llvm::SmallVector<unsigned, 2>
Sema::packsExpanded(const TemplateDecl *T, const PackExpansionTypeRepr *X) {
  llvm::SmallVector<unsigned, 2> Out;
  for (size_t I = 0; I != T->getParams().size(); ++I)
    if (T->getParams()[I].IsPack &&
        llvm::is_contained(X->getPacks(), T->getParams()[I].Name))
      Out.push_back(I);
  return Out;
}

bool Sema::deduceArgList(const TemplateDecl *T,
                         llvm::ArrayRef<TypeRepr *> WrittenArgs,
                         llvm::ArrayRef<TemplateArg> Actual,
                         llvm::MutableArrayRef<TemplateArg> Deduced,
                         unsigned &Conflict, TemplateArg &Other,
                         PackDeduction *Whole) {
  auto Record = [&](unsigned Index, const TemplateArg &Arg) {
    if (Deduced[Index].isNull()) {
      Deduced[Index] = Arg;
      return true;
    }
    if (Deduced[Index] == Arg)
      return true;
    Conflict = Index;
    Other = Arg;
    return false;
  };
  auto FindParam = [&](llvm::StringRef Name) -> const TemplateParam * {
    for (const TemplateParam &P : T->getParams())
      if (P.Name == Name)
        return &P;
    return nullptr;
  };
  const auto *Tail =
      WrittenArgs.empty()
          ? nullptr
          : dyn_cast<PackExpansionTypeRepr>(WrittenArgs.back());
  size_t Head = WrittenArgs.size() - (Tail ? 1 : 0);
  // The places of the packs among the arguments are where one element at
  // a time is worked out; what they held is put back afterwards. Several
  // packs expanded together ("pair<As, Bs>...") get one element each
  // time.
  llvm::SmallVector<unsigned, 2> Slots;
  if (Tail) {
    Slots = packsExpanded(T, Tail);
    if (Slots.empty())
      Slots.push_back(T->getParams().size() - 1);
  }
  llvm::SmallVector<TemplateArg, 2> Kept;
  for (unsigned Slot : Slots)
    Kept.push_back(Deduced[Slot]);
  llvm::SmallVector<llvm::SmallVector<TemplateArg, 4>, 2> Elements(
      Slots.size());
  bool AllFound = true;
  llvm::scope_exit PutBack([&] {
    for (size_t K = 0; K != Slots.size(); ++K)
      Deduced[Slots[K]] = Kept[K];
  });
  for (size_t I = 0; I != Actual.size(); ++I) {
    const TypeRepr *Written =
        I < Head ? WrittenArgs[I] : Tail->getPattern();
    if (I >= Head)
      for (unsigned Slot : Slots)
        Deduced[Slot] = {};
    llvm::scope_exit Collect([&] {
      if (I < Head)
        return;
      for (size_t K = 0; K != Slots.size(); ++K) {
        AllFound &= !Deduced[Slots[K]].isNull();
        Elements[K].push_back(Deduced[Slots[K]]);
      }
    });
    const TemplateArg &Arg = Actual[I];
    const auto *Value = dyn_cast<ValueTypeRepr>(Written);
    if (!Arg.IsValue) {
      // A pack inside an argument that is not itself one more element of
      // a pack: "function<R(Args...)>".
      if (!Value &&
          !deduceTemplateArgs(T, Written, Arg.Ty, Deduced, Conflict, Other,
                              I < Head ? Whole : nullptr))
        return false;
      continue;
    }
    // "buffer<T, N>" matched against "buffer<int32_t, 4>" gives N = 4,
    // if N is a parameter of the same type as the 4. Any other
    // expression, "N + 1", says nothing, as in C++.
    const auto *Ref =
        Value ? dyn_cast<DeclRefExpr>(Value->getValue()) : nullptr;
    if (!Ref || !Ref->getQualifier().empty() || Ref->hasTemplateArgs())
      continue;
    const TemplateParam *Param = FindParam(Ref->getName());
    if (!Param || !Param->ValueType)
      continue;
    // "T... Is" before T is known: whether the types agree is checked when
    // everything has been deduced (deducedValuesHaveTheirTypes).
    if (QualType Ty = valueParamType(*Param, T, Deduced);
        (Ty || !Param->TypeNamesParam) && Ty != Arg.Ty)
      continue;
    if (!Record(Param - T->getParams().begin(), Arg))
      return false;
  }
  if (Tail && AllFound) {
    for (size_t K = 0; K != Slots.size(); ++K) {
      PackDeduction &W = Whole->of(T, Slots[K]);
      if (!W.Found) {
        W.Found = true;
        W.Elements = Elements[K];
      } else if (W.Elements != Elements[K]) {
        W.Conflict = true;
        W.Other = Elements[K];
        return false;
      }
    }
  }
  return true;
}

bool Sema::deduceTemplateArgs(const TemplateDecl *T, const TypeRepr *P,
                              QualType A,
                              llvm::MutableArrayRef<TemplateArg> Deduced,
                              unsigned &Conflict, TemplateArg &Other,
                              PackDeduction *Whole) {
  // What a parameter stands for has been found; false if something else
  // was found for it before.
  auto Record = [&](unsigned Index, const TemplateArg &Arg) {
    if (Deduced[Index].isNull()) {
      Deduced[Index] = Arg;
      return true;
    }
    if (Deduced[Index] == Arg)
      return true;
    Conflict = Index;
    Other = Arg;
    return false;
  };
  auto FindParam = [&](llvm::StringRef Name) -> const TemplateParam * {
    for (const TemplateParam &P : T->getParams())
      if (P.Name == Name)
        return &P;
    return nullptr;
  };

  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(P)) {
    // A type against a type, "U&&" in "tag<U&&>" against "int32_t&": the
    // same kind of reference, and the referents match. Here "U&&" is no
    // forwarding reference (that is for the parameters of a function,
    // whose arguments are not references), so it says nothing about U.
    if (A->isReference()) {
      if (A->isRValueReference() != Ref->isRValue())
        return true;
      return deduceTemplateArgs(T, Ref->getReferent(), A->getReferent(),
                                Deduced, Conflict, Other, Whole);
    }
    return deduceTemplateArgs(T, Ref->getReferent(), A, Deduced, Conflict,
                              Other, Whole);
  }
  if (const auto *Ptr = dyn_cast<PointerTypeRepr>(P)) {
    // An argument that is not a pointer says nothing here; converting it
    // to the parameter type reports the mismatch.
    if (!A->isPointer())
      return true;
    return deduceTemplateArgs(T, Ptr->getPointee(), A->getPointee(), Deduced,
                              Conflict, Other, Whole);
  }
  // "R(Args...)" matched against "int32_t(int32_t, bool)": the return
  // type, and the parameters as template arguments are matched.
  if (const auto *Fn = dyn_cast<FunctionTypeRepr>(P)) {
    const auto *G = dyn_cast<FunctionType>(A.getType());
    if (!G || G->isVariadic() != Fn->isVariadic())
      return true;
    if (!deduceTemplateArgs(T, Fn->getReturnType(), G->getReturnType(),
                            Deduced, Conflict, Other))
      return false;
    llvm::ArrayRef<TypeRepr *> Written = Fn->getParams();
    const auto *Tail = Written.empty()
                           ? nullptr
                           : dyn_cast<PackExpansionTypeRepr>(Written.back());
    size_t Head = Written.size() - (Tail ? 1 : 0);
    bool HasPack = Tail && !packsExpanded(T, Tail).empty();
    if (Tail ? !HasPack || !Whole || G->getParams().size() < Head
             : G->getParams().size() != Written.size())
      return true;
    llvm::SmallVector<TemplateArg, 4> Params(G->getParams().begin(),
                                             G->getParams().end());
    return deduceArgList(T, Written, Params, Deduced, Conflict, Other, Whole);
  }
  const auto *Named = dyn_cast<NamedTypeRepr>(P);
  // "typename T::Kind" says nothing about T: any number of classes can
  // have a member type that is the argument's type.
  if (!Named || Named->getOuter())
    return true;
  // "const T" matched against "const int32_t" gives T = int32_t.
  if (Named->isConst())
    A = A.withoutConst();

  if (Named->hasTemplateArgs()) {
    // "Vec<T>" where Vec is an alias template: what it stands for.
    if (const TypeRepr *Expanded = expandAliasRepr(Named, T))
      return deduceTemplateArgs(T, Expanded, A, Deduced, Conflict, Other,
                                Whole);
    // "vector<T>" matched against "vector<int32_t>", or against a class
    // derived from one, as in C++ ([temp.deduct.call]/4.3): the base of
    // that template, if there is one; more than one say nothing.
    const RecordDecl *R = A->isRecord() ? A->getRecordDecl() : nullptr;
    if (R && !(R->getTemplate() &&
               R->getTemplate()->getName() == Named->getName())) {
      llvm::SmallVector<const RecordDecl *, 2> Found;
      llvm::SmallVector<const RecordDecl *, 4> Work{R};
      while (!Work.empty()) {
        const RecordDecl *C = Work.pop_back_val();
        for (const FieldDecl *Base : C->getBaseFields()) {
          if (!Base->getType()->isRecord())
            continue;
          const RecordDecl *B = Base->getType()->getRecordDecl();
          if (B->getTemplate() && B->getTemplate()->getName() == Named->getName()) {
            if (!llvm::is_contained(Found, B))
              Found.push_back(B);
          } else {
            Work.push_back(B);
          }
        }
      }
      R = Found.size() == 1 ? Found[0] : nullptr;
    }
    // "tuple<Ts...>" matched against "tuple<int32_t, bool>": the pattern
    // before the "..." against each of the remaining arguments, which
    // gives the elements of the pack one at a time.
    llvm::ArrayRef<TypeRepr *> WrittenArgs = Named->getTemplateArgs();
    const auto *Tail =
        WrittenArgs.empty()
            ? nullptr
            : dyn_cast<PackExpansionTypeRepr>(WrittenArgs.back());
    size_t Head = WrittenArgs.size() - (Tail ? 1 : 0);
    bool HasPack = Tail && !packsExpanded(T, Tail).empty();
    if (!R || !R->getTemplate() || R->getTemplate()->getName() != Named->getName() ||
        (Tail ? !HasPack || !Whole || R->getTemplateArgs().size() < Head
              : R->getTemplateArgs().size() != WrittenArgs.size()))
      return true;
    return deduceArgList(T, WrittenArgs, R->getTemplateArgs(), Deduced,
                         Conflict, Other, Whole);
  }

  if (!Named->getQualifier().empty())
    return true;
  const TemplateParam *Param = FindParam(Named->getName());
  if (!Param || Param->ValueType)
    return true;
  return Record(Param - T->getParams().begin(), A);
}

bool Sema::isForwardingReference(const TemplateDecl *T, const TypeRepr *P) {
  const auto *Ref = dyn_cast<ReferenceTypeRepr>(P);
  if (!Ref || !Ref->isRValue())
    return false;
  const auto *Named = dyn_cast<NamedTypeRepr>(Ref->getReferent());
  if (!Named || Named->isConst() || Named->getOuter() ||
      Named->hasTemplateArgs() || !Named->getQualifier().empty())
    return false;
  for (const TemplateParam &Param : T->getParams())
    if (Param.Name == Named->getName())
      return !Param.ValueType;
  return false;
}

Sema::TemplateCall::TemplateCall(const DeclRefExpr *Callee, const CallExpr *E,
                                 llvm::ArrayRef<Expr *> Args)
    : Written(Callee->getTemplateArgs()), NameLoc(Callee->getLoc()),
      NameRange(Callee->getRange()), Args(Args), Loc(E->getLoc()),
      Range(E->getRange()) {}

Sema::TemplateCall::TemplateCall(llvm::ArrayRef<TypeRepr *> Written,
                                 llvm::SMLoc NameLoc, llvm::SMRange NameRange,
                                 const CallExpr *E, llvm::ArrayRef<Expr *> Args)
    : Written(Written), NameLoc(NameLoc), NameRange(NameRange), Args(Args),
      Loc(E->getLoc()), Range(E->getRange()) {}

/// Whether a type written in template T names one of T's parameters
/// for which Open holds somewhere, so that deduction looks at it.
static bool mentionsParam(const TypeRepr *R, const TemplateDecl *T,
                          llvm::function_ref<bool(size_t)> Open) {
  auto IsParam = [&](llvm::StringRef Name) {
    for (size_t I = 0; I != T->getParams().size(); ++I)
      if (T->getParams()[I].Name == Name)
        return Open(I);
    return false;
  };
  if (!R)
    return false;
  if (const auto *Named = dyn_cast<NamedTypeRepr>(R)) {
    if (Named->getQualifier().empty() && !Named->getOuter() &&
        IsParam(Named->getName()))
      return true;
    return mentionsParam(Named->getOuter(), T, Open) ||
           llvm::any_of(Named->getTemplateArgs(), [&](const TypeRepr *A) {
             return mentionsParam(A, T, Open);
           });
  }
  if (const auto *Value = dyn_cast<ValueTypeRepr>(R)) {
    const auto *Ref = dyn_cast<DeclRefExpr>(Value->getValue());
    return Ref && Ref->getQualifier().empty() && IsParam(Ref->getName());
  }
  if (const auto *X = dyn_cast<PackExpansionTypeRepr>(R))
    return mentionsParam(X->getPattern(), T, Open);
  if (const auto *I = dyn_cast<PackIndexTypeRepr>(R))
    return IsParam(I->getName());
  if (const auto *Ptr = dyn_cast<PointerTypeRepr>(R))
    return mentionsParam(Ptr->getPointee(), T, Open);
  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(R))
    return mentionsParam(Ref->getReferent(), T, Open);
  if (const auto *Fn = dyn_cast<FunctionTypeRepr>(R))
    return mentionsParam(Fn->getReturnType(), T, Open) ||
           llvm::any_of(Fn->getParams(), [&](const TypeRepr *P) {
             return mentionsParam(P, T, Open);
           });
  return false;
}

/// Whether class R, or one of its bases, is made from the class template
/// named Name.
static bool isMadeFrom(const RecordDecl *R, llvm::StringRef Name) {
  if (R->getTemplate() && R->getTemplate()->getName() == Name)
    return true;
  for (const FieldDecl *Base : R->getBaseFields()) {
    QualType B = Base->getType();
    if (B->isRecord() && isMadeFrom(B->getRecordDecl(), Name))
      return true;
  }
  return false;
}

bool Sema::findCallTemplateArgs(const TemplateDecl *T, const TemplateCall &Call,
                                bool Quiet,
                                llvm::SmallVectorImpl<TemplateArg> &Args,
                                DeductionFailure &Failure) {
  const auto *Pattern = cast<FunctionDecl>(T->getPattern());
  llvm::ArrayRef<TemplateParam> TParams = T->getParams();
  size_t NumParams = TParams.size();
  // Args has a place for each parameter. The elements of a pack,
  // "typename... Ts", are collected apart in Packs; its place in Args is
  // where one element at a time is worked out. At the end they are put
  // together as an instance keeps them (argsByParam).
  // What is written goes to the parameters in order, and from the first
  // pack on all of it to that pack, as in C++: "f<int32_t, bool>" of
  // "template<typename... As, typename B>" makes As <int32_t, bool>.
  size_t PackAt =
      llvm::find_if(TParams, [](const TemplateParam &P) { return P.IsPack; }) -
      TParams.begin();
  bool HasPack = PackAt != NumParams;
  llvm::SmallVector<llvm::SmallVector<TemplateArg, 4>, 4> Packs(NumParams);
  auto Fail = [&](llvm::SMLoc Loc, llvm::SMRange Range, std::string Message,
                  bool NoteDecl = false) {
    Failure = {Loc, Range, std::move(Message), NoteDecl, false};
    return false;
  };

  // What is written, "max<int64_t>", comes first; the rest is worked out
  // from the arguments.
  if (!Call.Written.empty()) {
    llvm::ArrayRef<TypeRepr *> Written = Call.Written;
    if (Quiet) {
      if (Written.size() > NumParams && !HasPack)
        return Fail(Call.NameLoc, Call.NameRange,
                    "it takes " + llvm::utostr(NumParams) +
                        " template argument" + (NumParams == 1 ? "" : "s"));
      for (size_t I = 0; I != Written.size(); ++I) {
        // An expansion is looked at when it is resolved.
        if (isa<PackExpansionTypeRepr>(Written[I]))
          break;
        const TemplateParam &Param =
            TParams[std::min({I, PackAt, NumParams - 1})];
        if (isa<ValueTypeRepr>(Written[I]) != (Param.ValueType != nullptr))
          return Fail(Written[I]->getRange().Start, Written[I]->getRange(),
                      "its template parameter '" + Param.Name.str() +
                          "' is a " + (Param.ValueType ? "value" : "type"));
      }
    }
    if (!resolveTemplateArgs(T, Written, Call.NameRange, Args)) {
      Failure.Reported = true;
      return false;
    }
  }
  if (Args.size() > PackAt) {
    Packs[PackAt].append(Args.begin() + PackAt, Args.end());
    Args.resize(PackAt);
  }
  // With a pack the arguments of the call can add elements to what is
  // written.
  bool Complete = Args.size() == NumParams && !HasPack;
  Args.resize(NumParams);
  llvm::ArrayRef<ParamDecl *> Params = Pattern->getParams();
  const ParamDecl *ParamPack = Pattern->getParamPack();
  // The packs of the template that the parameter pack takes one element
  // of for each argument: "pair<As, Bs>... ps" one of As and one of Bs.
  llvm::SmallVector<unsigned, 2> Expanded;
  if (ParamPack)
    for (size_t I = 0; I != NumParams; ++I)
      if (TParams[I].IsPack &&
          llvm::is_contained(ParamPack->getPacks(), TParams[I].Name))
        Expanded.push_back(I);
  // In a member template the parameter pack can be one of the class,
  // "template<typename F> R call(F f, Ts... rest)": its length is that of
  // the class's pack, and nothing is worked out from it.
  std::optional<size_t> ClassPack;
  if (ParamPack && Expanded.empty()) {
    const RecordDecl *Outer = T->getOuterClass();
    ClassPack = Outer && Outer->getTemplate()
                    ? packSizes(Outer->getPatternTemplate(),
                                Outer->getPatternArgs())
                          .of(ParamPack->getPacks())
                    : 0;
  }
  if (ParamPack)
    Params = Params.drop_back();
  // The arguments of the first End parameters as an instance keeps them:
  // a pack that is not the last of them with its length in front.
  auto Layout = [&](size_t End) {
    llvm::SmallVector<TemplateArg, 4> Out;
    for (size_t I = 0; I != End; ++I) {
      if (!TParams[I].IsPack) {
        Out.push_back(Args[I]);
        continue;
      }
      if (I + 1 != End)
        Out.push_back(TemplateArg::value(
            Ctx.getBuiltinType(BuiltinTypeKind::Size), Packs[I].size()));
      Out.append(Packs[I].begin(), Packs[I].end());
    }
    return Out;
  };
  // With the arguments known: what the template requires of them.
  auto Constrained = [&] {
    if (HasPack) {
      llvm::SmallVector<TemplateArg, 4> Final = Layout(NumParams);
      Args.assign(Final.begin(), Final.end());
    }
    // "template<typename T, T... Is> f(seq<long, Is...>, T)" called with
    // T = int32_t.
    std::string Why;
    if (!deducedValuesHaveTheirTypes(T, Args, Why))
      return Fail(Call.NameLoc, Call.NameRange, Why);
    if (checkTemplateConstraint(T, Args, &Why))
      return true;
    return Fail(Call.Loc, Call.Range,
                "the constraint of '" + T->getName().str() +
                    "' is not satisfied: " + Why,
                /*NoteDecl=*/true);
  };
  if (Complete && !Quiet)
    return Constrained();
  size_t NumArgs = Call.Args.size();
  // "Ts... xs, int32_t n": a parameter pack before other parameters.
  // Which parameter each argument is for depends on its length, known
  // only on the way (Place below), and so is how many there are.
  bool Interior = llvm::any_of(
      Params, [](const ParamDecl *P) { return P->isPack(); });
  size_t Needed = Params.size() + ClassPack.value_or(0);
  bool AtLeast = ParamPack && !ClassPack;
  // Default arguments: a call may leave out the parameters from the
  // first one that has one, as long as no element of a class's pack
  // follows (those are always passed). Nothing is worked out from them,
  // as in C++.
  size_t MinNeeded = Needed;
  if (!ClassPack.value_or(0))
    for (size_t I = 0; I != Params.size(); ++I)
      if (Params[I]->getDefaultArg()) {
        MinNeeded = I;
        break;
      }
  NumArgs += Call.MarkerParams;
  bool Fits = Interior || (AtLeast ? NumArgs >= MinNeeded
                                   : NumArgs >= MinNeeded && NumArgs <= Needed);
  NumArgs -= Call.MarkerParams;
  if (!Fits)
    return Fail(Call.Loc, Call.Range,
                "'" + T->getName().str() + "' takes " +
                    (AtLeast ? "at least " : "") +
                    (!AtLeast && MinNeeded != Needed
                         ? llvm::utostr(MinNeeded) + " to "
                         : std::string()) +
                    llvm::utostr(AtLeast ? MinNeeded : Needed) +
                    " argument" + (Needed == 1 ? "" : "s") + ", but " +
                    llvm::utostr(NumArgs) +
                    (NumArgs == 1 ? " was" : " were") + " given",
                /*NoteDecl=*/true);
  if (Complete && !Interior)
    return Constrained();

  PackDeduction Whole;
  llvm::SmallVector<bool, 4> WholeUsed(NumParams);
  // Which parameters were written, not worked out from the arguments.
  llvm::SmallVector<bool, 4> WrittenArg(NumParams);
  for (size_t I = 0; I != NumParams; ++I)
    WrittenArg[I] = TParams[I].IsPack ? !Packs[I].empty() : !Args[I].isNull();
  // A pack of the template that a parameter pack before other parameters
  // expands has the length it had there; nothing makes it longer.
  llvm::SmallVector<bool, 4> Fixed(NumParams);
  auto List = [&](llvm::ArrayRef<TemplateArg> Elements) {
    std::string Out = "<";
    for (const TemplateArg &Element : Elements)
      Out += (Out.size() > 1 ? ", " : "") + toString(Element);
    return Out + ">";
  };
  // How many arguments the parameter pack Params[J], which other
  // parameters follow, takes. As in C++ it is a context that nothing is
  // worked out from ([temp.deduct.call]/1): what is known of its packs
  // when the call gets to it, written or from "list<Ts...>" before it,
  // and otherwise none ([temp.arg.explicit]/4).
  bool Unwritten = false;
  auto InteriorLength = [&](size_t J) -> std::optional<size_t> {
    const ParamDecl *Pack = Params[J];
    std::optional<size_t> Length;
    size_t First = 0;
    for (size_t Q = 0; Q != NumParams; ++Q) {
      if (!TParams[Q].IsPack ||
          !llvm::is_contained(Pack->getPacks(), TParams[Q].Name))
        continue;
      if (Length && *Length != Packs[Q].size()) {
        Fail(Call.Loc, Call.Range,
             "the parameter pack '" + Pack->getName().str() + "' of '" +
                 T->getName().str() + "' expands packs of different lengths "
                 "here: '" + TParams[First].Name.str() + "' is " +
                 List(Packs[First]) + " and '" + TParams[Q].Name.str() +
                 "' is " + List(Packs[Q]),
             /*NoteDecl=*/true);
        return std::nullopt;
      }
      if (!Length)
        First = Q;
      Length = Packs[Q].size();
      Fixed[Q] = true;
      Unwritten |= Packs[Q].empty();
    }
    if (Length)
      return *Length;
    // "Ts... xs" with Ts a pack of the class.
    const RecordDecl *Outer = T->getOuterClass();
    return Outer && Outer->getTemplate()
               ? packSizes(Outer->getPatternTemplate(), Outer->getPatternArgs())
                     .of(Pack->getPacks())
               : 0;
  };
  // Where the next argument goes: Params[J] (element K of it if it is a
  // pack), or past them, the pack at the end (element TK).
  size_t J = 0, K = 0, TK = 0;
  std::optional<size_t> Length;
  bool Overflow = false;
  auto Place = [&]() {
    while (J < Params.size() && Params[J]->isPack()) {
      if (!Length && !(Length = InteriorLength(J)))
        return false;
      if (K < *Length)
        return true;
      ++J;
      K = 0;
      Length.reset();
    }
    return true;
  };
  for (size_t I = 0; I != NumArgs; ++I) {
    const Expr *Arg = Call.Args[I];
    if (!Place())
      return false;
    bool InPack = J >= Params.size();
    if (InPack && !ParamPack) {
      Overflow = true;
      break;
    }
    if (InPack && ClassPack)
      break;
    // An element of a pack before other parameters: converted to its
    // type once that is known.
    if (!InPack && Params[J]->isPack()) {
      ++K;
      continue;
    }
    size_t Index = InPack ? 0 : J++;
    // All was written; only where the arguments go is looked at.
    if (Complete)
      continue;
    // Which element of the packs this argument is.
    size_t E = InPack ? TK++ : 0;
    if (InPack) {
      // An element that is known, written, "f<int32_t, bool>(a, b)", or
      // from "tuple<Ts...>", is not worked out again.
      if (llvm::all_of(Expanded,
                       [&](unsigned Q) { return E < Packs[Q].size(); }))
        continue;
      for (unsigned Q : Expanded)
        Args[Q] = E < Packs[Q].size() ? Packs[Q][E] : TemplateArg();
    }
    const TypeRepr *P =
        InPack ? ParamPack->getTypeRepr() : Params[Index]->getTypeRepr();
    // Passing by value or to "const T&" or "X<T>&&" drops the argument's
    // own const; "T&" refers to the argument as it is.
    QualType A = typeOf(Arg);
    const auto *Ref = dyn_cast<ReferenceTypeRepr>(P);
    if (isForwardingReference(T, P)) {
      // "T&&" with T a parameter of this template takes anything, as in
      // C++: for an object that is still in use T is "X&", and "T&&"
      // then is "X&" as well; for anything else T is "X".
      if (isLValue(Arg)) {
        P = Ref->getReferent();
        A = Ctx.getReferenceType(A);
      } else if (!isXValue(Arg)) {
        A = A.withoutConst();
      }
    } else if (!Ref || Ref->isRValue()) {
      A = A.withoutConst();
    }
    // "tuple<Ts...>&" against a pair: as in C++, deduction fails, so this
    // template does not take part, unless the class is derived from a
    // tuple. Conversions are not looked for: the parameter's type is not
    // known yet. When what it names was written ("f<int32_t>(x)"), the
    // argument is converted instead.
    auto Open = [&](size_t I) { return !WrittenArg[I]; };
    if (const auto *Named = dyn_cast<NamedTypeRepr>(Ref ? Ref->getReferent() : P);
        Named && Named->hasTemplateArgs() && !Named->getOuter() &&
        mentionsParam(Named, T, Open) && namesClassTemplate(Named, T)) {
      QualType Object = A->isReference() ? A->getReferent() : A;
      if (Object->isRecord() &&
          !isMadeFrom(Object->getRecordDecl(), Named->getName()))
        return Fail(Arg->getLoc(), Arg->getRange(),
                    "'" + T->getName().str() + "' takes a '" +
                        Named->getName().str() + "<...>' here, and '" +
                        toString(Object.withoutConst()) +
                        "' is not one and has no base class that is one");
    }
    unsigned Conflict;
    TemplateArg Other;
    bool Deduced = deduceTemplateArgs(T, P, A, Args, Conflict, Other, &Whole);
    // "tuple<Ts...>" gave a whole pack. It has to agree with what was
    // found before. What was written only starts it, as in C++
    // ([temp.arg.explicit]/9): "n<int32_t>(list<int32_t, char>{})" makes
    // Ts <int32_t, char>.
    for (size_t Q = 0; Q != NumParams; ++Q) {
      if (!TParams[Q].IsPack)
        continue;
      PackDeduction &W = Whole.of(T, Q);
      bool OnlyWritten = !WholeUsed[Q] && WrittenArg[Q] && !Fixed[Q];
      if (W.Found && !W.Conflict && !WholeUsed[Q]) {
        WholeUsed[Q] = true;
        llvm::ArrayRef<TemplateArg> Known = Packs[Q];
        if (Fixed[Q] ? Known == llvm::ArrayRef<TemplateArg>(W.Elements)
            : OnlyWritten
                ? llvm::ArrayRef<TemplateArg>(W.Elements).take_front(
                      Known.size()) == Known
                : Known.empty() ||
                      Known == llvm::ArrayRef<TemplateArg>(W.Elements)) {
          Packs[Q] = W.Elements;
        } else {
          W.Conflict = true;
          W.Other = W.Elements;
          W.Elements = Packs[Q];
        }
      }
      if (!W.Conflict)
        continue;
      if (Fixed[Q])
        return Fail(Arg->getLoc(), Arg->getRange(),
                    "the parameter pack '" + TParams[Q].Name.str() +
                        "' of '" + T->getName().str() + "' is " +
                        List(W.Elements) + " where a parameter pack before "
                        "other parameters expands it, and this argument "
                        "makes it " + List(W.Other));
      if (OnlyWritten)
        return Fail(Arg->getLoc(), Arg->getRange(),
                    "the parameter pack '" + TParams[Q].Name.str() +
                        "' of '" + T->getName().str() + "' starts with " +
                        List(W.Elements) + " as written, and this argument "
                        "makes it " + List(W.Other));
      return Fail(Arg->getLoc(), Arg->getRange(),
                  "the parameter pack '" + TParams[Q].Name.str() + "' of '" +
                      T->getName().str() + "' would be " +
                      List(W.Elements) + " for an earlier argument and " +
                      List(W.Other) + " for this one");
    }
    if (!Deduced)
      return Fail(Arg->getLoc(), Arg->getRange(),
                  "template parameter '" + TParams[Conflict].Name.str() +
                      "' of '" + T->getName().str() + "' would be '" +
                      toString(Args[Conflict]) +
                      "' for an earlier argument and '" + toString(Other) +
                      "' for this one; say which: '" + T->getName().str() +
                      "<...>(...)'");
    if (!InPack)
      continue;
    for (unsigned Q : Expanded) {
      if (E < Packs[Q].size())
        continue;
      if (Fixed[Q])
        return Fail(Arg->getLoc(), Arg->getRange(),
                    "the parameter pack '" + TParams[Q].Name.str() +
                        "' of '" + T->getName().str() + "' is " +
                        List(Packs[Q]) + " where a parameter pack before "
                        "other parameters expands it, so this argument is "
                        "one too many for '" + ParamPack->getName().str() +
                        "'");
      if (Args[Q].isNull())
        return Fail(Arg->getLoc(), Arg->getRange(),
                    "an element of the parameter pack '" +
                        TParams[Q].Name.str() + "' of '" +
                        T->getName().str() +
                        "' cannot be worked out from this argument");
      Packs[Q].push_back(Args[Q]);
    }
  }
  if (Interior) {
    // The parameters the arguments did not get to: those with a default
    // can go without, the others are missing.
    size_t Taken = NumArgs, Missing = 0;
    if (Overflow) {
      Taken = 0;
      for (size_t I = 0; I != Params.size(); ++I)
        Taken += Params[I]->isPack()
                     ? *InteriorLength(I) // known: the call got past it
                     : 1;
    } else {
      if (!Place())
        return false;
      for (; J < Params.size(); ++J) {
        if (Params[J]->isPack()) {
          if (!Length && !(Length = InteriorLength(J)))
            return false;
          Missing += *Length - K;
          K = 0;
          Length.reset();
        } else if (!Params[J]->getDefaultArg()) {
          ++Missing;
        }
      }
    }
    if (Overflow || Missing) {
      size_t N = Overflow ? Taken : NumArgs + Missing;
      return Fail(Call.Loc, Call.Range,
                  "'" + T->getName().str() + "' takes " +
                      (ParamPack && !ClassPack ? "at least " : "") +
                      llvm::utostr(N) + " argument" + (N == 1 ? "" : "s") +
                      " here, but " + llvm::utostr(NumArgs) +
                      (NumArgs == 1 ? " was" : " were") + " given" +
                      (Unwritten
                           ? "; a parameter pack before other parameters "
                             "takes only as many as its packs have, and they "
                             "are not worked out from the arguments: write "
                             "them, '" + T->getName().str() + "<...>(...)'"
                           : std::string()),
                  /*NoteDecl=*/true);
    }
    if (Complete)
      return Constrained();
  }
  // A pack nothing says anything about is empty, as in C++
  // ([temp.arg.explicit]/4).
  for (size_t I = 0; I != NumParams; ++I) {
    if (TParams[I].IsPack)
      continue;
    // "template<typename T, typename U = T>": what the arguments did not
    // say is the default. After a pack the earlier arguments are laid
    // out with the pack's length in front.
    if (Args[I].isNull() && TParams[I].Default) {
      llvm::SmallVector<TemplateArg, 4> Known = Layout(I);
      std::optional<unsigned> Index;
      if (I > PackAt)
        Index = I;
      if (!appendDefaultArg({T->getName(), T->getNameLoc(), TParams, false, T},
                            Known, Call.NameRange, Index, Args)) {
        Failure.Reported = true;
        return false;
      }
      Args[I] = Known.back();
    }
    // One after a pack cannot be written.
    if (Args[I].isNull())
      return Fail(Call.NameLoc, Call.NameRange,
                  "template parameter '" + TParams[I].Name.str() + "' of '" +
                      T->getName().str() +
                      "' cannot be worked out from the arguments" +
                      (I < PackAt ? "; write it: '" + T->getName().str() +
                                        "<...>(...)'"
                                  : std::string()));
  }
  return Constrained();
}

bool Sema::deducedValuesHaveTheirTypes(const TemplateDecl *T,
                                       llvm::ArrayRef<TemplateArg> Args,
                                       std::string &Why) {
  llvm::ArrayRef<TemplateParam> Params = T->getParams();
  auto ByParam = argsByParam(Params, Args);
  // One argument per parameter, for the types of those after them.
  llvm::SmallVector<TemplateArg, 4> Slots;
  for (size_t I = 0; I != Params.size(); ++I)
    Slots.push_back(!Params[I].IsPack && !ByParam[I].empty() ? ByParam[I][0]
                                                             : TemplateArg());
  for (size_t I = 0; I != Params.size(); ++I) {
    if (!Params[I].TypeNamesParam)
      continue;
    QualType Ty = valueParamType(Params[I], T,
                                 llvm::ArrayRef<TemplateArg>(Slots).take_front(I));
    // A pack: each of its elements.
    for (const TemplateArg &Arg : ByParam[I]) {
      if (Ty && Arg.IsValue && Arg.Ty == Ty)
        continue;
      Why = "template parameter '" + Params[I].Name.str() + "' of '" +
            T->getName().str() + "' is a value of type '" +
            (Ty ? toString(Ty) : std::string("?")) +
            "' here, and the value worked out for it is " +
            (Arg.IsValue ? "of type '" + toString(Arg.Ty) + "'"
                         : std::string("a type"));
      return false;
    }
  }
  return true;
}

FunctionDecl *Sema::resolveTemplateCall(const TemplateDecl *T,
                                        const TemplateCall &Call) {
  auto CheckArgs = [&] {
    bool Valid = true;
    for (Expr *Arg : Call.Args)
      if (!typeOf(Arg))
        Valid &= !checkExpr(Arg).isNull();
    return Valid;
  };
  // Everything written, "max<int64_t>(a, b)" with one parameter: the
  // arguments are checked against the parameter types afterwards, so a
  // literal takes the type of its parameter.
  bool AllWritten = !Call.Written.empty() &&
                    Call.Written.size() == T->getParams().size() &&
                    llvm::none_of(T->getParams(),
                                  [](const TemplateParam &P) {
                                    return P.IsPack;
                                  }) &&
                    !isa<PackExpansionTypeRepr>(Call.Written.back());
  if (!AllWritten && !CheckArgs())
    return nullptr;
  llvm::SmallVector<TemplateArg, 2> Args;
  DeductionFailure Failure;
  if (!findCallTemplateArgs(T, Call, /*Quiet=*/false, Args, Failure)) {
    // The advice to write the template arguments out does not apply to a
    // constructor, which has nowhere to write them.
    if (cast<FunctionDecl>(T->getPattern())->isConstructor())
      Failure.Message = llvm::StringRef(Failure.Message).split(';').first.str();
    if (!Failure.Reported) {
      error(Failure.Loc, Failure.Message, Failure.Range);
      if (Failure.NoteDecl)
        note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    }
    CheckArgs();
    return nullptr;
  }
  FunctionDecl *F = instantiateFunction(T, Args, Call.NameLoc);
  if (!F)
    CheckArgs();
  return F;
}

bool Sema::collectCallCandidates(const ModuleDecl *Mod, DeclRefExpr *Callee,
                                 CallExpr *E,
                                 llvm::SmallVectorImpl<FunctionDecl *> &Out,
                                 CallSite &Site,
                                 llvm::ArrayRef<TemplateDecl *> FriendTemplates) {
  llvm::StringRef Name = Callee->getName();
  auto Visible = [&](const Decl *D) {
    return Mod == CurModule || D->isExported();
  };
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  for (TemplateDecl *T : Mod->FunctionTemplates.lookup(Name))
    if (Visible(T))
      Templates.push_back(T);
  // Those defined in the classes of the arguments (collectHiddenFriends),
  // already in Out if they are functions.
  if (!FriendTemplates.empty() || !Out.empty()) {
    Templates.append(FriendTemplates.begin(), FriendTemplates.end());
    llvm::SmallVector<FunctionDecl *, 2> Friends(Out.begin(), Out.end());
    Out.clear();
    if (!Callee->hasTemplateArgs())
      for (FunctionDecl *F : Mod->Functions.lookup(Name))
        if (Visible(F->getCanonical()))
          Friends.push_back(F);
    return chooseCallCandidates(Templates, Friends, {Callee, E, argsOf(E)},
                                Out, Site);
  }
  // "f<int32_t>(x)" can only mean a template.
  llvm::SmallVector<FunctionDecl *, 2> Functions;
  if (!Callee->hasTemplateArgs())
    for (FunctionDecl *F : Mod->Functions.lookup(Name))
      if (Visible(F->getCanonical()))
        Functions.push_back(F);

  if (Templates.empty() && Functions.empty()) {
    const Decl *D = Mod->Names.lookup(Name);
    error(Callee->getLoc(),
          "'" + Name + "' is not exported from module '" + Mod->getName() +
              "'; only declarations marked 'export' can be used from another "
              "module",
          Callee->getRange());
    note(D->getNameLoc(), "'" + Name + "' is declared here");
    return false;
  }
  return chooseCallCandidates(Templates, Functions, {Callee, E, argsOf(E)},
                              Out, Site);
}

bool Sema::collectMemberCandidates(const RecordDecl *R, llvm::StringRef Name,
                                   const TemplateCall &Call,
                                   bool HasTemplateArgs,
                                   llvm::SmallVectorImpl<FunctionDecl *> &Out,
                                   CallSite &Site) {
  // The nearest class, R or a base, that has a member of the name.
  R = memberScope(R, Name);
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(R, Name, nullptr, &Templates);
  // "o.f<int32_t>(x)" can only mean a template.
  llvm::SmallVector<FunctionDecl *, 2> Functions;
  if (!HasTemplateArgs)
    collectMethods(R, Name, Functions);
  if (Templates.empty()) {
    if (HasTemplateArgs) {
      error(Call.NameLoc,
            "'" + Name + "' is not a member template of '" +
                R->getQualifiedName() + "', so it takes no template arguments",
            Call.NameRange);
      if (const FunctionDecl *M = R->findMethod(Name))
        note(M->getNameLoc(), "'" + Name + "' is declared here");
      return false;
    }
    Out.append(Functions.begin(), Functions.end());
    return true;
  }
  return chooseCallCandidates(Templates, Functions, Call, Out, Site);
}

bool Sema::chooseCallCandidates(llvm::ArrayRef<TemplateDecl *> Templates,
                                llvm::ArrayRef<FunctionDecl *> Functions,
                                const TemplateCall &Call,
                                llvm::SmallVectorImpl<FunctionDecl *> &Out,
                                CallSite &Site) {
  // One template and nothing else: there is no choice, and what is wrong
  // with the call can be said precisely.
  if (Templates.size() == 1 && Functions.empty()) {
    FunctionDecl *F = resolveTemplateCall(Templates[0], Call);
    if (F)
      Out.push_back(F);
    return F;
  }

  // The template arguments come from the types of the arguments, so
  // those are checked on their own first. An integer literal is then an
  // int32_t (or int64_t) for the templates, but goes back to having no
  // type afterwards: passed to a function that takes a size_t it is a
  // size_t (spec §6).
  bool Valid = true;
  llvm::SmallVector<Expr *, 4> CheckedHere;
  for (Expr *Arg : Call.Args)
    if (!typeOf(Arg)) {
      Valid &= !checkExpr(Arg).isNull();
      CheckedHere.push_back(Arg);
    }
  if (!Valid)
    return false;
  struct Forget {
    Sema &S;
    llvm::SmallVector<Expr *, 4> &Args;
    ~Forget() {
      for (Expr *Arg : Args)
        S.forgetLiteralType(Arg);
    }
  } ForgetLiterals{*this, CheckedHere};
  Out.append(Functions.begin(), Functions.end());
  for (TemplateDecl *T : Templates) {
    llvm::SmallVector<TemplateArg, 2> Args;
    DeductionFailure Failure;
    if (!findCallTemplateArgs(T, Call, /*Quiet=*/true, Args, Failure)) {
      if (Failure.Reported)
        return false;
      // Without the advice that only fits a name with one template.
      Site.Notes.push_back(
          {T->getNameLoc(),
           "this template is not a candidate: " +
               llvm::StringRef(Failure.Message).split(';').first.str()});
      continue;
    }
    // A template whose signature does not work with these arguments is an
    // error, not a candidate less: what a template accepts is said with a
    // constraint (spec §8.2), not by failing.
    FunctionDecl *F = instantiateFunction(T, Args, Call.NameLoc);
    if (!F)
      return false;
    Out.push_back(F);
  }
  if (Out.empty()) {
    error(Site.Loc,
          Site.NoMatch.empty()
              ? "no overload of " + Site.Name + " accepts these arguments"
              : Site.NoMatch,
          Site.Range);
    for (const auto &[Loc, Message] : Site.Notes)
      note(Loc, Message);
    return false;
  }
  return true;
}

//===----------------------------------------------------------------------===//
// Which of two function templates is more specialized (spec §8.6)
//===----------------------------------------------------------------------===//

static std::string sourceText(llvm::SMRange Range);

namespace {

std::string textOf(const TypeRepr *T, bool WithConst) {
  std::string Text;
  llvm::raw_string_ostream OS(Text);
  printTypeRepr(T, OS);
  if (T->isConst() && !WithConst) {
    // "const X" in front, or " const" after a pointer.
    if (isa<PointerTypeRepr>(T))
      Text.resize(Text.size() - 6);
    else
      Text.erase(0, 6);
  }
  return Text;
}

/// Matches the types written in one template, P, against those written in
/// another, A: finds what the parameters of P would have to stand for so
/// that P's type becomes A's. The parameters of A stand for themselves,
/// as types nothing else is known about.
///
/// The comparison is of what is written. Two spellings of one type, such
/// as an alias and what it stands for, do not match; the templates are
/// then not ordered, and a call that fits both is reported as ambiguous.
class ReprMatcher {
public:
  ReprMatcher(const TemplateDecl *P, const TemplateDecl *A,
              AliasExpandFn Expand)
      : P(P), A(A), Expand(Expand), Bound(P->getParams().size()) {}

  bool match(const TypeRepr *Pr, const TypeRepr *Ar, bool IgnoreConst) {
    // "index_sequence<I, Is...>" is "integer_sequence<size_t, I, Is...>".
    if (Expand) {
      auto Expanded = [&](const TypeRepr *R, const TemplateDecl *Where) {
        const auto *N = dyn_cast<NamedTypeRepr>(R);
        return N && N->hasTemplateArgs() && !N->isConst() ? Expand(N, Where)
                                                          : nullptr;
      };
      if (const TypeRepr *E = Expanded(Pr, P))
        return match(E, Ar, IgnoreConst);
      if (const TypeRepr *E = Expanded(Ar, A))
        return match(Pr, E, IgnoreConst);
    }
    bool PConst = !IgnoreConst && Pr->isConst();
    bool AConst = !IgnoreConst && Ar->isConst();
    if (const auto *Value = dyn_cast<ValueTypeRepr>(Pr)) {
      // "N" on its own is a parameter; any other expression is compared
      // as it is written.
      const auto *Ref = dyn_cast<DeclRefExpr>(Value->getValue());
      int I = Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs()
                  ? find(P, Ref->getName())
                  : -1;
      if (I >= 0 && P->getParams()[I].ValueType)
        return isa<ValueTypeRepr>(Ar) && bind(I, textOf(Ar, true));
      return textOf(Pr, true) == textOf(Ar, true);
    }
    if (const auto *Index = dyn_cast<PackIndexTypeRepr>(Pr)) {
      // "Ts...[I]" against "Us...[J]": the pack as a parameter of its own,
      // and the index as a value is.
      const auto *Other = dyn_cast<PackIndexTypeRepr>(Ar);
      if (!Other || PConst != AConst)
        return false;
      int Pack = find(P, Index->getName());
      if (Pack < 0 ? Index->getName() != Other->getName()
                   : !bind(unsigned(Pack), Other->getName().str()))
        return false;
      const auto *Ref = dyn_cast<DeclRefExpr>(Index->getIndex());
      int I = Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs()
                  ? find(P, Ref->getName())
                  : -1;
      std::string AIndex = sourceText(Other->getIndex()->getRange());
      if (I >= 0 && P->getParams()[I].ValueType)
        return bind(unsigned(I), AIndex);
      return sourceText(Index->getIndex()->getRange()) == AIndex;
    }
    if (isa<DecltypeTypeRepr>(Pr))
      // Compared as it is written, as a value is.
      return isa<DecltypeTypeRepr>(Ar) && PConst == AConst &&
             textOf(Pr, true) == textOf(Ar, true);
    if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(Pr)) {
      const auto *Other = dyn_cast<ReferenceTypeRepr>(Ar);
      return Other && Ref->isRValue() == Other->isRValue() &&
             match(Ref->getReferent(), Other->getReferent(), false);
    }
    if (const auto *Fn = dyn_cast<FunctionTypeRepr>(Pr)) {
      const auto *Other = dyn_cast<FunctionTypeRepr>(Ar);
      return Other && Fn->isVariadic() == Other->isVariadic() &&
             match(Fn->getReturnType(), Other->getReturnType(), false) &&
             matchList(Fn->getParams(), Other->getParams());
    }
    if (const auto *Ptr = dyn_cast<PointerTypeRepr>(Pr)) {
      const auto *Other = dyn_cast<PointerTypeRepr>(Ar);
      return Other && PConst == AConst &&
             match(Ptr->getPointee(), Other->getPointee(), false);
    }
    if (const auto *Named = dyn_cast<NamedTypeRepr>(Pr)) {
      if (Named->getQualifier().empty() && !Named->hasTemplateArgs()) {
        int I = find(P, Named->getName());
        if (I >= 0 && !P->getParams()[I].ValueType) {
          // "const T" against "const X" gives T = X; against a type that
          // is not const it gives nothing.
          if (isa<ValueTypeRepr>(Ar) || (PConst && !AConst))
            return false;
          return bind(I, (AConst && !PConst ? "const " : "") +
                             textOf(Ar, false));
        }
      }
      const auto *Other = dyn_cast<NamedTypeRepr>(Ar);
      // "T::Kind" against "U::Kind": the same member of what T and U
      // match as.
      if (Other && (Named->getOuter() || Other->getOuter()))
        return Named->getOuter() && Other->getOuter() && PConst == AConst &&
               Named->getName() == Other->getName() &&
               match(Named->getOuter(), Other->getOuter(), false);
      if (!Other || PConst != AConst || Named->getName() != Other->getName() ||
          Named->getQualifier() != Other->getQualifier() ||
          Named->hasTemplateArgs() != Other->hasTemplateArgs())
        return false;
      // A parameter of A is a type of its own, whatever it is called.
      if (Other->getQualifier().empty() && !Other->hasTemplateArgs() &&
          find(A, Other->getName()) >= 0)
        return false;
      // "list<Ts...>" against "list<int32_t, Us...>": the pack takes the
      // rest, as at the top.
      return matchList(Named->getTemplateArgs(), Other->getTemplateArgs());
    }
    return isa<BuiltinTypeRepr>(Ar) && PConst == AConst &&
           textOf(Pr, false) == textOf(Ar, false);
  }

private:
  static int find(const TemplateDecl *T, llvm::StringRef Name) {
    for (size_t I = 0; I != T->getParams().size(); ++I)
      if (T->getParams()[I].Name == Name)
        return int(I);
    return -1;
  }
public:
  /// Forgets what parameter I was found to stand for: a pack stands for
  /// something else in each position.
  void unbind(unsigned I) { Bound[I].clear(); }

  /// Lists of template arguments or of parameter types. The last one of
  /// P may be a pack expansion, which takes the rest of A's, one at a
  /// time; A's own expansion only matches it.
  bool matchList(llvm::ArrayRef<TypeRepr *> PL, llvm::ArrayRef<TypeRepr *> AL) {
    auto TailOf = [](llvm::ArrayRef<TypeRepr *> L) {
      return L.empty() ? nullptr : dyn_cast<PackExpansionTypeRepr>(L.back());
    };
    const PackExpansionTypeRepr *PTail = TailOf(PL), *ATail = TailOf(AL);
    size_t PHead = PL.size() - (PTail ? 1 : 0);
    size_t AHead = AL.size() - (ATail ? 1 : 0);
    if (!PTail) {
      if (ATail || PL.size() != AL.size())
        return false;
      for (size_t I = 0; I != PL.size(); ++I)
        if (!match(PL[I], AL[I], false))
          return false;
      return true;
    }
    // The packs of P that the expansion is of; each element of A stands
    // for one element of each.
    llvm::SmallVector<unsigned, 2> Packs;
    for (size_t I = 0; I != P->getParams().size(); ++I)
      if (P->getParams()[I].IsPack &&
          llvm::is_contained(PTail->getPacks(), P->getParams()[I].Name))
        Packs.push_back(I);
    if (AHead < PHead || Packs.empty())
      return false;
    for (size_t I = 0; I != PHead; ++I)
      if (!match(PL[I], AL[I], false))
        return false;
    auto Unbind = [&] {
      for (unsigned Pack : Packs)
        unbind(Pack);
    };
    for (size_t I = PHead; I != AHead; ++I) {
      Unbind();
      if (!match(PTail->getPattern(), AL[I], false))
        return false;
    }
    if (ATail) {
      Unbind();
      return match(PTail->getPattern(), ATail->getPattern(), false);
    }
    return true;
  }

private:
  bool bind(unsigned I, std::string Text) {
    if (Bound[I].empty()) {
      Bound[I] = std::move(Text);
      return true;
    }
    return Bound[I] == Text;
  }

  const TemplateDecl *P, *A;
  AliasExpandFn Expand;
  std::vector<std::string> Bound;
};

const TypeRepr *withoutReference(const TypeRepr *T) {
  const auto *Ref = dyn_cast<ReferenceTypeRepr>(T);
  return Ref ? Ref->getReferent() : T;
}

/// Whether every list of arguments that A's parameters accept is also
/// accepted by B's. Exact: references and const count; otherwise they are
/// left out of the comparison, as they are when a call is matched.
bool isAtLeastAsSpecialized(const TemplateDecl *A, const TemplateDecl *B,
                            bool Exact, AliasExpandFn Expand = {},
                            bool WithReturnType = false) {
  const auto *AF = cast<FunctionDecl>(A->getPattern());
  const auto *BF = cast<FunctionDecl>(B->getPattern());
  llvm::ArrayRef<ParamDecl *> AP = AF->getParams(), BP = BF->getParams();
  // A parameter pack takes any number of arguments. A's lists are then
  // of every length from its other parameters up, which B only accepts
  // with a pack of its own that starts no later. Without a pack A's
  // lists have one length, which B accepts with as many parameters, or
  // with a pack for those it has not got.
  // The return types of the same function type, with what the
  // parameters stand for found.
  auto SameReturn = [&](ReprMatcher &Matcher) {
    if (!WithReturnType)
      return true;
    const TypeRepr *Pr = BF->getReturnTypeRepr(), *Ar = AF->getReturnTypeRepr();
    if (!Pr || !Ar)
      return !Pr && !Ar;
    return Matcher.match(Pr, Ar, /*IgnoreConst=*/false);
  };
  auto FirstPack = [](llvm::ArrayRef<ParamDecl *> Ps) {
    return size_t(llvm::find_if(Ps, [](const ParamDecl *P) {
                    return P->isPack();
                  }) -
                  Ps.begin());
  };
  size_t AK = FirstPack(AP), BK = FirstPack(BP);
  if (AK + 1 < AP.size() || BK + 1 < BP.size()) {
    // A parameter pack before other parameters.
    ReprMatcher Matcher(B, A, Expand);
    auto Match = [&](const ParamDecl *Bp, const ParamDecl *Ap) {
      const TypeRepr *Pr = Bp->getTypeRepr(), *Ar = Ap->getTypeRepr();
      if (!Exact) {
        Pr = withoutReference(Pr);
        Ar = withoutReference(Ar);
      }
      return Matcher.match(Pr, Ar, /*IgnoreConst=*/!Exact);
    };
    // B's pack stands for something else in each place it is matched.
    auto Unbind = [&](const ParamDecl *Pack) {
      for (size_t K = 0; K != B->getParams().size(); ++K)
        if (B->getParams()[K].IsPack &&
            llvm::is_contained(Pack->getPacks(), B->getParams()[K].Name))
          Matcher.unbind(K);
    };
    if (Exact) {
      // The same parameters: the packs in the same places.
      if (AP.size() != BP.size())
        return false;
      for (size_t I = 0; I != AP.size(); ++I) {
        if (AP[I]->isPack() != BP[I]->isPack())
          return false;
        if (BP[I]->isPack())
          Unbind(BP[I]);
        if (!Match(BP[I], AP[I]))
          return false;
      }
      return SameReturn(Matcher);
    }
    // For a call: which parameter an argument is for is known up to the
    // first pack, so the parameters to there are compared, as clang
    // does ([temp.deduct.partial]/3). B's pack takes the rest of A's
    // ones; without a pack B takes as many as A has.
    size_t AN = std::min(AK + 1, AP.size()), BN = std::min(BK + 1, BP.size());
    bool BEndsInPack = BK < BP.size();
    size_t BHead = BEndsInPack ? BK : BN;
    if (BEndsInPack ? AN < BHead : AN != BN)
      return false;
    for (size_t I = 0; I != BHead; ++I)
      if (AP[I]->isPack() || !Match(BP[I], AP[I]))
        return false;
    for (size_t I = BHead; I != AN; ++I) {
      Unbind(BP[BK]);
      if (!Match(BP[BK], AP[I]))
        return false;
    }
    // A parameter of B named only after its pack stands for nothing
    // here, and B does not take A's arguments ("template<typename...
    // Ts, typename T> void b(Ts..., T)" against "b(T*)").
    for (size_t Q = 0; Q != B->getParams().size(); ++Q) {
      auto Names = [&](llvm::ArrayRef<ParamDecl *> Ps) {
        return llvm::any_of(Ps, [&](const ParamDecl *P) {
          return mentionsParam(P->getTypeRepr(), B,
                               [&](size_t I) { return I == Q; });
        });
      };
      if (Names(BP.drop_front(BN)) && !Names(BP.take_front(BN)))
        return false;
    }
    return true;
  }
  bool APack = AF->getParamPack(), BPack = BF->getParamPack();
  size_t AFixed = AP.size() - APack, BFixed = BP.size() - BPack;
  if (APack ? !BPack || AFixed < BFixed
            : BPack ? AFixed < BFixed : AFixed != BFixed)
    return false;
  ReprMatcher Matcher(B, A, Expand);
  for (size_t I = 0; I != AP.size(); ++I) {
    // Position I of B: its own parameter, or one more element of its
    // pack, which stands for a type of its own each time.
    bool InBPack = I >= BFixed;
    if (InBPack)
      for (size_t K = 0; K != B->getParams().size(); ++K)
        if (B->getParams()[K].IsPack &&
            llvm::is_contained(BP.back()->getPacks(), B->getParams()[K].Name))
          Matcher.unbind(K);
    const TypeRepr *Pr = BP[InBPack ? BFixed : I]->getTypeRepr(),
                   *Ar = AP[I]->getTypeRepr();
    if (!Exact) {
      Pr = withoutReference(Pr);
      Ar = withoutReference(Ar);
    }
    if (!Matcher.match(Pr, Ar, /*IgnoreConst=*/!Exact))
      return false;
  }
  // The same function type: the return types too, with what the
  // parameters stand for found above.
  return SameReturn(Matcher);
}

} // namespace

bool kern::isPartialAtLeastAsSpecialized(const TemplateDecl *A,
                                         const TemplateDecl *B,
                                         AliasExpandFn Expand) {
  // B's arguments, with B's parameters standing for anything, can be
  // made into A's, with A's standing for types nothing is known about.
  ReprMatcher Matcher(B, A, Expand);
  return Matcher.matchList(cast<RecordDecl>(B->getPattern())->getSpecArgs(),
                           cast<RecordDecl>(A->getPattern())->getSpecArgs());
}

int kern::comparePartialSpecialization(const TemplateDecl *A,
                                       const TemplateDecl *B,
                                       AliasExpandFn Expand) {
  bool AB = isPartialAtLeastAsSpecialized(A, B, Expand);
  bool BA = isPartialAtLeastAsSpecialized(B, A, Expand);
  return AB == BA ? 0 : AB ? -1 : 1;
}

int kern::compareSpecialization(const TemplateDecl *A, const TemplateDecl *B,
                                AliasExpandFn Expand) {
  bool AB = isAtLeastAsSpecialized(A, B, /*Exact=*/false, Expand);
  bool BA = isAtLeastAsSpecialized(B, A, /*Exact=*/false, Expand);
  if (AB != BA)
    return AB ? -1 : 1;
  if (!AB)
    return 0;
  // The same without references and const. Then "const T&" is more
  // specialized than "T&": the latter also takes what is not const. And
  // "T&" or "const T&" is more specialized than "T&&", which as a
  // forwarding reference takes everything (C++ [temp.deduct.partial]/9).
  llvm::ArrayRef<ParamDecl *> AP = cast<FunctionDecl>(A->getPattern())->getParams();
  llvm::ArrayRef<ParamDecl *> BP = cast<FunctionDecl>(B->getPattern())->getParams();
  bool ABetter = false, BBetter = false;
  for (size_t I = 0; I != std::min(AP.size(), BP.size()); ++I) {
    const auto *AR = dyn_cast<ReferenceTypeRepr>(AP[I]->getTypeRepr());
    const auto *BR = dyn_cast<ReferenceTypeRepr>(BP[I]->getTypeRepr());
    if (!AR || !BR)
      continue;
    if (AR->isRValue() != BR->isRValue()) {
      (AR->isRValue() ? BBetter : ABetter) = true;
      continue;
    }
    bool AC = AR->getReferent()->isConst(), BC = BR->getReferent()->isConst();
    ABetter |= AC && !BC;
    BBetter |= BC && !AC;
  }
  return ABetter == BBetter ? 0 : ABetter ? -1 : 1;
}

/// The source text of an expression or a requirement, on one line.
static std::string sourceText(llvm::SMRange Range) {
  llvm::StringRef Text(Range.Start.getPointer(),
                       Range.End.getPointer() - Range.Start.getPointer());
  std::string Out;
  bool Space = false;
  for (char C : Text) {
    if (C == ' ' || C == '\n' || C == '\t' || C == '\r') {
      Space = !Out.empty();
      continue;
    }
    if (Space)
      Out += ' ';
    Space = false;
    Out += C;
  }
  return Out;
}

void Sema::checkOperatorTemplate(TemplateDecl *T) {
  auto *F = cast<FunctionDecl>(T->getPattern());
  auto &List = CurModule->FunctionTemplates[T->getName()];
  if (!llvm::is_contained(List, T))
    return; // not declared: an error was reported
  auto Drop = [&] { llvm::erase(List, T); };
  if (!checkOperatorDecl(F, nullptr, /*IsPattern=*/true))
    return Drop();

  // It is found through its operands, in the modules of the classes and
  // enums they are made of. Which ones a parameter such as "const T&"
  // stands for is not known here, so the template has to name one of this
  // module: "const vector<T>&". A template for every type of every module
  // would not be found for them anyway.
  auto IsParam = [&](llvm::StringRef Name) {
    return llvm::any_of(T->getParams(), [&](const TemplateParam &P) {
      return P.Name == Name;
    });
  };
  std::function<bool(const TypeRepr *)> NamesClassHere =
      [&](const TypeRepr *Repr) -> bool {
    if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(Repr))
      return NamesClassHere(Ref->getReferent());
    if (const auto *Ptr = dyn_cast<PointerTypeRepr>(Repr))
      return NamesClassHere(Ptr->getPointee());
    const auto *Named = dyn_cast<NamedTypeRepr>(Repr);
    if (!Named)
      return false;
    if (Named->getOuter())
      return NamesClassHere(Named->getOuter());
    if (Named->getQualifier().empty() && !IsParam(Named->getName())) {
      const Decl *D = CurModule->Names.lookup(Named->getName());
      if (D && (isa<RecordDecl>(D) || isa<EnumDecl>(D)))
        return true;
      if (const auto *Template = llvm::dyn_cast_if_present<TemplateDecl>(D);
          Template && Template->isClassTemplate())
        return true;
      if (const auto *Alias = llvm::dyn_cast_if_present<TypeAliasDecl>(D))
        if (!findUserTypeOf(Alias->getType(), CurModule).empty())
          return true;
      // An alias names what it stands for.
      if (const auto *Alias = llvm::dyn_cast_if_present<AliasDecl>(D))
        if (Alias->getType() &&
            !findUserTypeOf(Alias->getType(), CurModule).empty())
          return true;
      if (const auto *Template = llvm::dyn_cast_if_present<TemplateDecl>(D);
          Template && Template->isAliasTemplate() &&
          NamesClassHere(cast<AliasDecl>(Template->getPattern())->getTarget()))
        return true;
    }
    return llvm::any_of(Named->getTemplateArgs(), NamesClassHere);
  };
  for (const ParamDecl *P : F->getParams())
    if (NamesClassHere(P->getTypeRepr()))
      return;
  error(F->getNameLoc(),
        "'" + F->getName() + "' cannot be declared here: an operator function "
            "that is a template names a class or enum of its module in a "
            "parameter, as in 'const vector<T>&'; it is found through its "
            "operands");
  Drop();
}

bool Sema::haveSameSignature(const TemplateDecl *A, const TemplateDecl *B) {
  llvm::ArrayRef<TemplateParam> AP = A->getParams(), BP = B->getParams();
  if (AP.size() != BP.size())
    return false;
  for (size_t I = 0; I != AP.size(); ++I)
    if ((AP[I].ValueType != nullptr) != (BP[I].ValueType != nullptr) ||
        (AP[I].ValueType &&
         textOf(AP[I].ValueType, true) != textOf(BP[I].ValueType, true)))
      return false;
  return isAtLeastAsSpecialized(A, B, /*Exact=*/true) &&
         isAtLeastAsSpecialized(B, A, /*Exact=*/true);
}

bool Sema::isSameFunctionTemplate(const TemplateDecl *A,
                                  const TemplateDecl *B) {
  llvm::ArrayRef<TemplateParam> AP = A->getParams(), BP = B->getParams();
  if (AP.size() != BP.size())
    return false;
  for (size_t I = 0; I != AP.size(); ++I)
    if (AP[I].IsPack != BP[I].IsPack)
      return false;
  return haveSameSignature(A, B) &&
         isAtLeastAsSpecialized(A, B, /*Exact=*/true, aliasExpander(),
                                /*WithReturnType=*/true) &&
         isAtLeastAsSpecialized(B, A, /*Exact=*/true, aliasExpander(),
                                /*WithReturnType=*/true) &&
         sameConstraint(A->getRequiresClause(), B->getRequiresClause());
}

void Sema::declareFunctionTemplate(TemplateDecl *T) {
  auto &List = CurModule->FunctionTemplates[T->getName()];
  if (List.empty()) {
    declare(T); // reports the clash with a class of the same name
    if (CurModule->Names.lookup(T->getName()) != T)
      return;
  }
  // Another template that takes exactly the same arguments, whatever its
  // parameters are called, is the same template written twice.
  for (const TemplateDecl *Prev : List) {
    if (!haveSameSignature(Prev, T))
      continue;
    // Templates that require different things are different templates.
    if (!sameConstraint(Prev->getRequiresClause(), T->getRequiresClause()))
      continue;
    error(T->getNameLoc(), "redefinition of '" + T->getName() +
                               "': there is already a template of this name "
                               "with the same parameters");
    note(Prev->getNameLoc(), "previous definition is here");
    return;
  }
  List.push_back(T);
}

FunctionDecl *Sema::deduceConversion(const TemplateDecl *T, const Expr *E) {
  const auto *Pattern = cast<FunctionDecl>(T->getPattern());
  if (!Pattern->takesOneArgument() || !typeOf(E))
    return nullptr;
  Expr *Arg[] = {const_cast<Expr *>(E)};
  TemplateCall Call;
  Call.NameLoc = Call.Loc = E->getLoc();
  Call.NameRange = Call.Range = E->getRange();
  Call.Args = Arg;
  llvm::SmallVector<TemplateArg, 2> Args;
  DeductionFailure Failure;
  if (!findCallTemplateArgs(T, Call, /*Quiet=*/true, Args, Failure))
    return nullptr;
  return instantiateFunction(T, Args, E->getLoc());
}

void Sema::declareMemberTemplates(RecordDecl *R, TranslationUnit *File) {
  for (TemplateDecl *T : R->getConstructorTemplates()) {
    T->setModule(R->getModule());
    T->setFile(File);
    T->setExported(R->isExported());
  }
  llvm::ArrayRef<TemplateDecl *> Ctors = R->getConstructorTemplates();
  for (size_t I = 0; I != Ctors.size(); ++I) {
    TemplateDecl *T = Ctors[I];
    if (!CheckedMemberTemplates.insert(T->getPattern()).second)
      continue;
    for (size_t J = 0; J != I; ++J) {
      const TemplateDecl *Prev = Ctors[J];
      if (!haveSameSignature(Prev, T) ||
          !sameConstraint(Prev->getRequiresClause(), T->getRequiresClause()))
        continue;
      error(T->getNameLoc(), "redefinition of a constructor template of '" +
                                 R->getName() + "' with the same parameters");
      note(Prev->getNameLoc(), "previous definition is here");
      break;
    }
  }

  llvm::ArrayRef<TemplateDecl *> Templates = R->getMemberTemplates();
  for (size_t I = 0; I != Templates.size(); ++I) {
    TemplateDecl *T = Templates[I];
    T->setModule(R->getModule());
    T->setFile(File);
    T->setExported(R->isExported());
    // What is written is the same for every class made from a class
    // template, and is checked for the first one.
    if (!CheckedMemberTemplates.insert(T->getPattern()).second)
      continue;
    auto *F = cast<FunctionDecl>(T->getPattern());
    if (const FieldDecl *Clash = R->findField(T->getName())) {
      error(T->getNameLoc(), "'" + T->getName() + "' is already a data member "
                             "of '" + R->getName() + "'");
      note(Clash->getNameLoc(), "previous declaration is here");
      continue;
    }
    if (const EnumDecl *Clash = R->findEnum(T->getName());
        Clash && !F->isOperator()) {
      error(T->getNameLoc(), "'" + T->getName() + "' is already a member type "
                             "of '" + R->getName() + "'");
      note(Clash->getNameLoc(), "previous declaration is here");
      continue;
    }
    // As at namespace scope: the same parameters, whatever they are
    // called, and the same requirements make the same template.
    for (size_t J = 0; J != I; ++J) {
      const TemplateDecl *Prev = Templates[J];
      if (Prev->getName() != T->getName() ||
          cast<FunctionDecl>(Prev->getPattern())->isConst() != F->isConst() ||
          cast<FunctionDecl>(Prev->getPattern())->getRefQualifier() !=
              F->getRefQualifier() ||
          !haveSameSignature(Prev, T) ||
          !sameConstraint(Prev->getRequiresClause(), T->getRequiresClause()))
        continue;
      error(T->getNameLoc(), "redefinition of '" + T->getName() +
                                 "': '" + R->getName() + "' already has a "
                                 "member template of this name with the "
                                 "same parameters");
      note(Prev->getNameLoc(), "previous definition is here");
      break;
    }
    if (F->isOperator())
      checkOperatorDecl(F, R, /*IsPattern=*/true);
  }

  // "template <typename T> friend void f(T) { ... }": a template of its
  // own, which the module of the class owns.
  llvm::ArrayRef<TemplateDecl *> Friends = R->getFriendFunctionTemplates();
  for (size_t I = 0; I != Friends.size(); ++I) {
    TemplateDecl *T = Friends[I];
    T->setModule(R->getModule());
    T->setFile(File);
    T->setExported(R->isExported());
    if (!CheckedMemberTemplates.insert(T->getPattern()).second)
      continue;
    auto *F = cast<FunctionDecl>(T->getPattern());
    if (F->isOperator())
      checkOperatorDecl(F, nullptr, /*IsPattern=*/true);
    if (!F->getBody())
      continue;
    for (size_t J = 0; J != I; ++J) {
      const TemplateDecl *Prev = Friends[J];
      if (Prev->getName() != T->getName() ||
          !cast<FunctionDecl>(Prev->getPattern())->getBody() ||
          !isSameFunctionTemplate(Prev, T))
        continue;
      error(T->getNameLoc(), "'" + R->getName() + "' already defines a "
                             "friend function template '" + T->getName() +
                                 "' with these parameters");
      note(Prev->getNameLoc(), "previous definition is here");
      break;
    }
  }
}

//===----------------------------------------------------------------------===//
// The memory functions (spec §11)
//===----------------------------------------------------------------------===//

QualType Sema::checkBuiltinCall(BuiltinCallExpr *E) {
  if (!expandArgs(E, E->getArgs())) {
    for (Expr *Arg : argsOf(E))
      checkExpr(Arg);
    return {};
  }
  llvm::ArrayRef<Expr *> Args = argsOf(E);
  std::string Name = getBuiltinName(E->getFn());
  bool Valid = true;

  auto RequireArgs = [&](size_t Min, size_t Max, const char *Usage) {
    if (Args.size() >= Min && Args.size() <= Max)
      return true;
    error(E->getLoc(), "'" + Name + "' is called as '" + Usage + "'",
          E->getRange());
    for (Expr *Arg : Args)
      checkExpr(Arg);
    return false;
  };
  // The pointer argument: what it points to is the type the call works on.
  auto CheckPointer = [&](bool NeedsObjectType) {
    QualType Ty = checkExpr(Args[0]).withoutConst();
    if (!Ty)
      return QualType();
    QualType Pointee = Ty->isPointer() ? Ty->getPointee() : QualType();
    if (!Pointee || (NeedsObjectType && (Pointee->isVoid() || Pointee.isConst()))) {
      error(Args[0]->getLoc(),
            "the first argument of '" + Name + "' has to be a pointer to " +
                (NeedsObjectType ? "an object that is not const"
                                 : "the memory") +
                ", not a '" + toString(Ty) + "'",
            Args[0]->getRange());
      return QualType();
    }
    return Pointee;
  };
  auto ConvertCount = [&](unsigned I) {
    QualType SizeTy = Ctx.getBuiltinType(BuiltinTypeKind::Size);
    return checkExpr(Args[I], SizeTy) &&
           convertTo(Args[I], SizeTy, ConversionSite::Argument);
  };

  QualType Result;
  switch (E->getFn()) {
  case BuiltinFn::Allocate: {
    QualType Ty = resolveType(E->getTypeArg());
    if (Ty && (Ty->isVoid() || Ty->isReference())) {
      error(E->getTypeArg()->getRange().Start,
            "cannot allocate memory for objects of type '" + toString(Ty) + "'",
            E->getTypeArg()->getRange());
      Ty = {};
    }
    if (!RequireArgs(1, 1, "std::allocate<T>(count)"))
      return {};
    Valid = ConvertCount(0) && !Ty.isNull();
    if (Valid) {
      setObjectType(E, Ty.withoutConst());
      Result = Ctx.getPointerType(Ty.withoutConst());
    }
    break;
  }
  case BuiltinFn::Deallocate: {
    if (!RequireArgs(2, 2, "std::deallocate(pointer, count)"))
      return {};
    QualType Pointee = CheckPointer(/*NeedsObjectType=*/false);
    Valid = ConvertCount(1) && !Pointee.isNull();
    setObjectType(E, Pointee);
    Result = Ctx.getVoidType();
    break;
  }
  case BuiltinFn::ConstructAt: {
    if (!RequireArgs(1, ~size_t(0), "std::construct_at(pointer, values...)"))
      return {};
    QualType Pointee = CheckPointer(/*NeedsObjectType=*/true);
    // The new object is created exactly as "T{values...}" would be.
    auto *Init = Ctx.create<InitListExpr>(nullptr, Args.drop_front(),
                                          E->getRange());
    if (Pointee) {
      setType(Init, Pointee);
      Valid = !checkInitList(Init).isNull();
    } else {
      for (Expr *Arg : Args.drop_front())
        checkExpr(Arg);
      Valid = false;
    }
    setObjectType(E, Pointee);
    Body->builtin(E).Init = Init;
    if (Valid)
      Result = Ctx.getPointerType(Pointee);
    break;
  }
  case BuiltinFn::DestroyAt: {
    if (!RequireArgs(1, 1, "std::destroy_at(pointer)"))
      return {};
    QualType Pointee = CheckPointer(/*NeedsObjectType=*/true);
    Valid = !Pointee.isNull();
    setObjectType(E, Pointee);
    Valid = Valid && checkDestroy(Pointee, E->getLoc(), E->getRange());
    markDestroyUsed(Pointee);
    Result = Ctx.getVoidType();
    break;
  }
  case BuiltinFn::IsWithinLifetime: {
    if (!RequireArgs(1, 1, "std::is_within_lifetime(pointer)"))
      return {};
    QualType Ty = checkExpr(Args[0]);
    if (!Ty)
      return {};
    if (!Ty->isPointer() || Ty->getPointee()->isVoid() ||
        Ty->getPointee()->isFunction()) {
      error(Args[0]->getLoc(),
            "the argument of 'std::is_within_lifetime' has to be a pointer "
            "to an object, not a '" + toString(Ty) + "'",
            Args[0]->getRange());
      return {};
    }
    setObjectType(E, Ty->getPointee());
    Result = Ctx.getBoolType();
    break;
  }
  case BuiltinFn::BitCast: {
    QualType To = resolveType(E->getTypeArg());
    if (!RequireArgs(1, 1, "std::bit_cast<To>(from)"))
      return {};
    QualType From = checkExpr(Args[0]);
    if (!To || !From)
      return {};
    From = From.withoutConst();
    // The object's bytes are copied: each type has to be one whose
    // objects are nothing but their bytes, and the sizes have to match.
    auto Copyable = [&](QualType T, const char *Role) {
      if (T->isVoid() || T->isReference() || T->isFunction()) {
        error(Role[0] == 'm' ? E->getTypeArg()->getRange().Start
                             : Args[0]->getLoc(),
              "'std::bit_cast' " + llvm::Twine(Role) + " objects, not a '" +
                  toString(T) + "'",
              Role[0] == 'm' ? E->getTypeArg()->getRange()
                             : Args[0]->getRange());
        return false;
      }
      if (!requireComplete(T, E) || !hasLayout(T))
        return false;
      const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
      if (R && !settleSpecialMembers(R, E))
        return false;
      if (R && !R->isTriviallyCopyable()) {
        error(Role[0] == 'm' ? E->getTypeArg()->getRange().Start
                             : Args[0]->getLoc(),
              "'std::bit_cast' copies bytes, so it " + llvm::Twine(Role) +
                  " trivially copyable types only, and '" + toString(T) +
                  "' is not: copying one runs code (spec §5.4)",
              Role[0] == 'm' ? E->getTypeArg()->getRange()
                             : Args[0]->getRange());
        note(R->getNameLoc(), "'" + R->getName() + "' is declared here");
        return false;
      }
      return true;
    };
    if (!Copyable(To.withoutConst(), "makes") || !Copyable(From, "reads"))
      return {};
    uint64_t ToSize = getLayout(To).Size, FromSize = getLayout(From).Size;
    if (ToSize != FromSize) {
      error(E->getLoc(),
            "'std::bit_cast' makes a '" + toString(To) + "' (" +
                llvm::Twine(ToSize) + " bytes) from a '" + toString(From) +
                "' (" + llvm::Twine(FromSize) + " bytes): the two have to "
                "be of one size",
            E->getRange());
      return {};
    }
    setObjectType(E, From);
    Result = To.withoutConst();
    break;
  }
  case BuiltinFn::PopCount:
  case BuiltinFn::CountLeadingZeros:
  case BuiltinFn::CountTrailingZeros:
  case BuiltinFn::ByteSwap: {
    bool Swap = E->getFn() == BuiltinFn::ByteSwap;
    if (!RequireArgs(1, 1, (Name + "(x)").c_str()))
      return {};
    QualType Ty = checkExpr(Args[0]);
    if (!Ty)
      return {};
    Ty = Ty.withoutConst();
    // Counting bits asks for an unsigned integer, as <bit> does; reversing
    // bytes takes any integer, as std::byteswap does.
    if (!Ty->isInteger() || (!Swap && Ty->isSignedInteger())) {
      error(Args[0]->getLoc(),
            "'" + Name + "' takes " +
                (Swap ? "an integer" : "an unsigned integer") + ", not a '" +
                toString(Ty) + "'",
            Args[0]->getRange());
      return {};
    }
    setObjectType(E, Ty);
    Result = Swap ? Ty : Ctx.getBuiltinType(BuiltinTypeKind::Int32);
    break;
  }
  case BuiltinFn::MulHigh: {
    if (!RequireArgs(2, 2, (Name + "(a, b)").c_str()))
      return {};
    QualType L = checkExpr(Args[0]);
    QualType R = checkExpr(Args[1], L ? L.withoutConst() : QualType());
    if (!L || !R)
      return {};
    L = L.withoutConst();
    R = R.withoutConst();
    // Both of one unsigned type, as for a binary operator (spec §4.2).
    for (size_t I = 0; I != 2; ++I) {
      QualType Ty = I == 0 ? L : R;
      if (!Ty->isInteger() || Ty->isSignedInteger()) {
        error(Args[I]->getLoc(),
              "'" + Name + "' takes unsigned integers, not a '" +
                  toString(Ty) + "'",
              Args[I]->getRange());
        return {};
      }
    }
    if (L != R) {
      error(E->getLoc(),
            "'" + Name + "' takes two unsigned integers of one type, not a '" +
                toString(L) + "' and a '" + toString(R) + "'",
            E->getRange());
      return {};
    }
    setObjectType(E, L);
    Result = L;
    break;
  }
  case BuiltinFn::SourceLocation: {
    // The address of the place, a constant in read-only data.
    const RecordDecl *R = sourceLocationClass(E);
    if (!R)
      return {};
    Result = Ctx.getPointerType(R->getType().withConst());
    break;
  }
  }
  if (!Valid)
    return {};
  setType(E, Result);
  // The program cannot tell which objects exist; only the compiler knows,
  // so C++26 makes is_within_lifetime consteval. A source location is
  // for where the code that runs while compiling is used.
  if (E->getFn() == BuiltinFn::IsWithinLifetime ||
      E->getFn() == BuiltinFn::SourceLocation)
    checkImmediateBuiltin(E, Result, getBuiltinName(E->getFn()));
  return Result;
}

//===----------------------------------------------------------------------===//
// Constraints (spec §8.7)
//===----------------------------------------------------------------------===//

namespace {

const Expr *withoutParens(const Expr *E) {
  while (const auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  return E;
}

} // namespace

const ConceptDecl *Sema::findConcept(llvm::StringRef Qualifier,
                                     llvm::StringRef Name,
                                     llvm::SMRange Range, bool *Hidden) {
  if (Qualifier.empty())
    return llvm::dyn_cast_if_present<ConceptDecl>(lookup(Name));
  const ModuleDecl *Mod;
  {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    if (!findModule(Qualifier, Range, Mod))
      return nullptr;
  }
  noteName(Mod, Name);
  const auto *C = llvm::dyn_cast_if_present<ConceptDecl>(Mod->Names.lookup(Name));
  if (!C || Mod == CurModule || C->isExported())
    return C;
  if (Hidden) {
    *Hidden = true;
    error(Range.Start,
          "'" + Name + "' is not exported from module '" + Mod->getName() +
              "'; only declarations marked 'export' can be used from another "
              "module",
          Range);
    note(C->getNameLoc(), "'" + Name + "' is declared here");
  }
  return nullptr;
}

bool Sema::resolveConceptArgs(const ConceptDecl *C,
                              llvm::ArrayRef<TypeRepr *> Written,
                              llvm::SMRange Range,
                              llvm::SmallVectorImpl<TemplateArg> &Args) {
  return resolveArgsFor(
      {C->getName(), C->getNameLoc(), C->getParams(), /*Exact=*/true, C},
      Written, Range, Args);
}

bool Sema::constraintsUsable(llvm::SMLoc Loc, llvm::SMRange Range) {
  if (FunctionsDeclared)
    return true;
  // In the type of a member or a signature, which can wait, it does:
  // a value that asks, or a partial specialization with a requires
  // clause chosen for a class named there.
  if (CanWait) {
    Waited = true;
    return false;
  }
  error(Loc,
        "a constraint cannot be asked about here: whether it holds depends "
        "on the functions of the module, which are not all declared yet "
        "where this is worked out (spec §2)",
        Range);
  return false;
}

bool Sema::checkClassConstraint(const TemplateDecl *T,
                                llvm::ArrayRef<TemplateArg> Args,
                                llvm::SMLoc Loc, bool IsSpecialization) {
  std::string Why;
  if (checkTemplateConstraint(T, Args, &Why))
    return true;
  std::string Name = T->getName().str() + "<";
  for (size_t I = 0; I != Args.size(); ++I)
    Name += (I ? ", " : "") + toString(Args[I]);
  error(Loc, "'" + Name + ">' cannot be " +
                 (IsSpecialization ? "specialized" : "used") +
                 ": the constraint of '" + T->getName() +
                 "' is not satisfied: " + Why);
  note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
  return false;
}

bool Sema::sameConstraint(const Expr *A, const Expr *B) {
  if (!A || !B)
    return A == B;
  return sourceText(A->getRange()) == sourceText(B->getRange());
}

/// Whether a requires clause is made of type traits, literals and
/// operators only: no names, so nothing in it depends on the functions
/// and concepts of the program, and it means the same before and after
/// they are declared.
static bool isMadeOfTypeTraits(const Expr *E) {
  if (const auto *P = dyn_cast<ParenExpr>(E))
    return isMadeOfTypeTraits(P->getInner());
  if (const auto *U = dyn_cast<UnaryExpr>(E))
    return isMadeOfTypeTraits(U->getOperand());
  if (const auto *B = dyn_cast<BinaryExpr>(E))
    return !isAssignment(B->getOp()) && isMadeOfTypeTraits(B->getLHS()) &&
           isMadeOfTypeTraits(B->getRHS());
  // "(std::is_trivially_destructible_v<Ts> && ...)": one trait per type
  // of a pack.
  if (const auto *F = dyn_cast<FoldExpr>(E))
    return F->getOp() && !isAssignment(*F->getOp()) && !F->isSideOpen() &&
           isMadeOfTypeTraits(F->getPattern()) &&
           (!F->getInit() || isMadeOfTypeTraits(F->getInit()));
  return isa<TypeTraitExpr>(E) || isa<BoolLiteral>(E) ||
         isa<IntegerLiteral>(E);
}

void Sema::dropUnsatisfiedSpecialMembers(RecordDecl *R) {
  if (!R->isInstantiated())
    return;
  InstantiationScope Scope(*this, R);
  for (FunctionDecl *F :
       {R->getDestructor(), R->getCopyConstructor(), R->getMoveConstructor(),
        R->getCopyAssignment(), R->getMoveAssignment()}) {
    if (!F || !F->getRequiresClause())
      continue;
    // Which of these a class has decides how its objects are copied and
    // destroyed, and that is settled before any function is declared.
    if (!isMadeOfTypeTraits(F->getRequiresClause())) {
      // Once for the template, not for every class made from it.
      if (ReportedClauses.insert(F->getRequiresClause()).second)
        error(F->getRequiresClause()->getLoc(),
              "the requires clause of a destructor, a copy or move "
              "constructor or an assignment operator can only be made of "
              "type traits such as 'std::is_trivially_copyable_v<T>' and "
              "'sizeof(T)', literals and operators: it decides how objects "
              "of the class are copied and destroyed, and that is settled "
              "before the concepts and functions of the program are known",
              F->getRequiresClause()->getRange());
      continue;
    }
    AskedWhileSettling = nullptr;
    bool Holds = checkMemberConstraint(F, nullptr, /*BeforeFunctions=*/true);
    // Errors inside a constraint only make it false; this one must not
    // be lost, or the class would quietly be something else.
    if (AskedWhileSettling) {
      error(F->getRequiresClause()->getLoc(),
            "this requires clause asks how objects of '" +
                toString(AskedWhileSettling->getType()) + "' are copied or "
                "destroyed, which is what it is deciding: '" +
                toString(R->getType()) + "' holds one, or is one",
            F->getRequiresClause()->getRange());
      continue;
    }
    if (!Holds)
      R->dropSpecialMember(F);
  }
}

bool Sema::settleSpecialMembers(const RecordDecl *R, const Expr *E) {
  if (R->areSpecialMembersBeingDeclared()) {
    AskedWhileSettling = R;
    error(E->getLoc(),
          "how objects of '" + toString(R->getType()) + "' are copied and "
          "destroyed is asked here while it is being worked out: the "
          "answer would depend on itself",
          E->getRange());
    return false;
  }
  if (MembersDeclared)
    declareSpecialMembers(const_cast<RecordDecl *>(R));
  return true;
}

bool Sema::checkMemberConstraint(const FunctionDecl *F, std::string *Why,
                                 bool BeforeFunctions) {
  if (!F->getRequiresClause())
    return true;
  const RecordDecl *R = F->getParent();
  const TemplateDecl *T = R->getPatternTemplate();
  if (!BeforeFunctions && !constraintsUsable(F->getNameLoc(), {})) {
    if (Why)
      *Why = "it cannot be checked here";
    return false;
  }
  ConstraintScope Scope(*this, T->getModule(), T->getFile(), T->getParams(),
                        R->getPatternArgs(), F->getNameLoc());
  // As in the class: its name alone is the class made from the template.
  Scopes.back()[T->getName()] =
      Ctx.create<TypeAliasDecl>(T->getName(), T->getNameLoc(), R->getType());
  // The clause can name the parameters of the function.
  Scopes.emplace_back();
  for (ParamDecl *P : F->getParams())
    if (!P->getName().empty() && P->getType())
      Scopes.back()[P->getName()] = P;
  return isSatisfied(F->getRequiresClause(), Why);
}

bool Sema::checkTemplateConstraint(const TemplateDecl *T,
                                   llvm::ArrayRef<TemplateArg> Args,
                                   std::string *Why) {
  if (!T->getRequiresClause())
    return true;
  if (!constraintsUsable(T->getNameLoc(), {})) {
    if (Why)
      *Why = "it cannot be checked here";
    return false;
  }
  ConstraintScope Scope(*this, T->getModule(), T->getFile(), T->getParams(),
                        Args, T->getNameLoc());
  bindOuterClass(T->getOuterClass());
  // What is written after the parameters of a function can name them.
  // One whose type does not exist for these arguments has no name here;
  // the type is reported when the function is made.
  if (T->clauseNamesParams()) {
    Scopes.emplace_back();
    for (const ParamDecl *Written :
         cast<FunctionDecl>(T->getPattern())->getParams()) {
      DiagTrap Quiet;
      llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
      QualType Ty = resolveType(Written->getTypeRepr());
      if (!Ty || Quiet.Errors || Written->getName().empty())
        continue;
      auto *P = Ctx.create<ParamDecl>(Written->getTypeRepr(),
                                      Written->getName(), Written->getNameLoc(),
                                      Written->getRange());
      P->setType(Ty);
      Scopes.back()[P->getName()] = P;
    }
  }
  return isSatisfied(T->getRequiresClause(), Why);
}

bool Sema::isConceptSatisfied(const ConceptDecl *C,
                              llvm::ArrayRef<TemplateArg> Args,
                              std::string *Why) {
  // A concept that leads to itself: "concept A = A<T*>".
  if (ConstraintDepth >= MaxInstantiationDepth) {
    error(C->getNameLoc(), "checking the concept '" + C->getName() +
                               "' is more than " +
                               llvm::Twine(MaxInstantiationDepth) +
                               " concepts deep; it probably leads to itself");
    return false;
  }
  std::string Inner;
  bool Satisfied;
  {
    ConstraintScope Scope(*this, C->getModule(), C->getFile(), C->getParams(),
                          Args, C->getNameLoc());
    Satisfied = isSatisfied(C->getConstraint(), Why ? &Inner : nullptr);
  }
  if (!Satisfied && Why) {
    // "'Point' does not satisfy 'Hashable'", or for several arguments
    // "'Same<int32_t, bool>' does not hold".
    if (Args.size() == 1)
      *Why = "'" + toString(Args[0]) + "' does not satisfy '" +
             C->getName().str() + "'";
    else {
      *Why = "'" + C->getName().str() + "<";
      for (size_t I = 0; I != Args.size(); ++I)
        *Why += (I ? ", " : "") + toString(Args[I]);
      *Why += ">' does not hold";
    }
    if (!Inner.empty())
      *Why += ", because " + Inner;
  }
  return Satisfied;
}

bool Sema::isSatisfied(Expr *E, std::string *Why) {
  Expr *Inner = const_cast<Expr *>(withoutParens(E));
  if (auto *B = dyn_cast<BinaryExpr>(Inner)) {
    // The right side is not looked at when the left side decides: it may
    // not even make sense then.
    if (B->getOp() == BinaryOp::LogicalAnd)
      return isSatisfied(B->getLHS(), Why) && isSatisfied(B->getRHS(), Why);
    if (B->getOp() == BinaryOp::LogicalOr) {
      if (isSatisfied(B->getLHS(), nullptr))
        return true;
      if (isSatisfied(B->getRHS(), nullptr))
        return true;
      if (Why)
        *Why = "neither side of '" + sourceText(B->getRange()) + "' holds";
      return false;
    }
  }
  if (auto *R = dyn_cast<RequiresExpr>(Inner))
    return checkRequirements(R, Why);
  // "(formattable<Args> && ...)": one element at a time, so that the
  // reason names the element that fails and what it fails, as clang does,
  // not only that the whole fold is false. Short-circuits like the fold.
  if (auto *F = dyn_cast<FoldExpr>(Inner);
      F && !F->isSideOpen() && !F->getInit() && F->getOp() &&
      (*F->getOp() == BinaryOp::LogicalAnd ||
       *F->getOp() == BinaryOp::LogicalOr)) {
    llvm::SmallVector<const PackDecl *, 2> Packs;
    unsigned Size = 0;
    if (!findPacks(F->getPacks(), F->getCandidates(), F->getOpLoc(), Packs,
                   Size)) {
      if (Why)
        *Why = "'" + sourceText(F->getRange()) + "' is not valid";
      return false;
    }
    bool And = *F->getOp() == BinaryOp::LogicalAnd;
    for (unsigned K = 0; K != Size; ++K) {
      PackElementScope Element(*this, Packs, K);
      // What is found out about the pattern is kept per element.
      llvm::SaveAndRestore<BodyInfo *> In(Body, Ctx.createBodyInfo());
      bool Holds = isSatisfied(F->getPattern(), And ? Why : nullptr);
      if (Holds == And)
        continue;
      // A concept's reason names its arguments already; anything else
      // says which element it was false for: "for 'Ts' = 'double'".
      auto *Ref = dyn_cast<DeclRefExpr>(withoutParens(F->getPattern()));
      if (Why && !(Ref && Ref->hasTemplateArgs())) {
        const char *Lead = ", for '";
        for (const PackDecl *Pack : Packs) {
          const Decl *D = Pack->getElements()[K];
          std::string Value;
          if (auto *A = dyn_cast<TypeAliasDecl>(D))
            Value = toString(A->getType());
          else if (auto *C = dyn_cast<ConstantDecl>(D))
            Value = toString(TemplateArg::value(C->getType(), C->getValue()));
          else
            continue;
          *Why += Lead + Pack->getName().str() + "' = '" + Value + "'";
          Lead = ", '";
        }
      }
      return Holds;
    }
    if (!And && Why)
      *Why = "no element of '" + sourceText(F->getRange()) + "' holds";
    return And;
  }
  if (auto *Ref = dyn_cast<DeclRefExpr>(Inner); Ref && Ref->hasTemplateArgs()) {
    bool Hidden = false;
    const ConceptDecl *C = findConcept(Ref->getQualifier(), Ref->getName(),
                                       Ref->getRange(), &Hidden);
    // A name with template arguments can only be a concept here. One that
    // is not is a mistake in the constraint, whatever it is asked about:
    // calling it "not satisfied" would drop a candidate without a word.
    if (!C) {
      if (!Hidden)
        error(Ref->getLoc(), "'" + Ref->getName() + "' is not a concept",
              Ref->getRange());
      if (Why)
        *Why = "'" + sourceText(Ref->getRange()) + "' is not a concept";
      return false;
    }
    {
      llvm::SmallVector<TemplateArg, 2> Args;
      DiagTrap Quiet;
      {
        llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
        if (!resolveConceptArgs(C, Ref->getTemplateArgs(), Ref->getRange(),
                                Args))
          Quiet.Errors += Quiet.Errors == 0;
      }
      if (Quiet.Errors) {
        if (Why)
          *Why = "'" + sourceText(Ref->getRange()) + "' is not valid: " +
                 Quiet.First;
        return false;
      }
      return isConceptSatisfied(C, Args, Why);
    }
  }

  // Anything else: a bool that is known while compiling.
  DiagTrap Quiet;
  QualType Ty;
  {
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    llvm::SaveAndRestore InUnevaluated(Unevaluated, true);
    Ty = checkExpr(E, Ctx.getBoolType());
  }
  if (Quiet.Errors || !Ty) {
    if (Why)
      *Why = "'" + sourceText(E->getRange()) + "' is not valid: " + Quiet.First;
    return false;
  }
  if (!Ty.withoutConst()->isBool()) {
    error(E->getLoc(),
          "a constraint has to be of type 'bool', not '" +
              toString(Ty.withoutConst()) + "'",
          E->getRange());
    if (Why)
      *Why = "'" + sourceText(E->getRange()) + "' is not a 'bool'";
    return false;
  }
  std::optional<llvm::APSInt> Value = evaluateConstant(E, "a constraint");
  if (!Value || !Value->getBoolValue()) {
    if (Why)
      *Why = "'" + sourceText(E->getRange()) +
             (Value ? "' is false" : "' is not a constant");
    return false;
  }
  return true;
}

bool Sema::checkRequirements(RequiresExpr *E, std::string *Why) {
  llvm::SaveAndRestore InUnevaluated(Unevaluated, true);
  Scopes.emplace_back();
  struct Pop {
    Sema &S;
    ~Pop() { S.Scopes.pop_back(); }
  } PopScope{*this};

  auto Fail = [&](llvm::SMRange Range, const llvm::Twine &Reason) {
    if (Why)
      *Why = ("'" + sourceText(Range) + "' " + Reason).str();
    return false;
  };

  // The parameters only give names to objects of some type; there never
  // are such objects. Their types depend on the template arguments, so
  // each check declares its own.
  for (const ParamDecl *Written : E->getParams()) {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    // "Args&&... args": one for each element of the pack, as for the
    // parameters of a function.
    llvm::SmallVector<const PackDecl *, 2> Packs;
    unsigned Size = 1;
    if (Written->isPack() &&
        !findPacks(Written->getPacks(), {}, Written->getNameLoc(), Packs,
                   Size))
      return Fail(Written->getRange(), "is not valid: " + Quiet.First);
    llvm::SmallVector<Decl *, 4> Elements;
    for (unsigned K = 0; K != Size; ++K) {
      QualType Ty;
      {
        PackElementScope Element(*this, Packs, K);
        Ty = resolveType(Written->getTypeRepr());
      }
      if (!Ty || Quiet.Errors)
        return Fail(Written->getRange(), "is not valid: " + Quiet.First);
      auto *P = Ctx.create<ParamDecl>(Written->getTypeRepr(),
                                      Written->getName(), Written->getNameLoc(),
                                      Written->getRange());
      P->setType(Ty);
      if (Written->isPack())
        P->setPackIndex(K, Written->getPacks());
      Elements.push_back(P);
    }
    if (Written->getName().empty())
      continue;
    Scopes.back()[Written->getName()] =
        Written->isPack()
            ? Ctx.create<PackDecl>(Written->getName(), Written->getNameLoc(),
                                   Ctx.copyArray<Decl *>(Elements))
            : Elements[0];
  }

  for (const Requirement &Req : E->getRequirements()) {
    if (Req.TheKind == Requirement::Nested) {
      std::string Inner;
      if (!isSatisfied(Req.E, Why ? &Inner : nullptr)) {
        if (Why)
          *Why = Inner;
        return false;
      }
      continue;
    }
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    if (Req.TheKind == Requirement::Type) {
      if (!resolveType(Req.Repr) || Quiet.Errors)
        return Fail(Req.Repr->getRange(), "is not valid: " + Quiet.First);
      continue;
    }
    QualType Ty = checkExpr(Req.E);
    if (Quiet.Errors || !Ty)
      return Fail(Req.E->getRange(), "is not valid: " + Quiet.First);
    if (Req.TheKind != Requirement::Compound || !Req.Repr)
      continue;

    // "{ e } -> C<Args>": C<decltype((e)), Args> holds. The type of an
    // expression that names an object is a reference to it.
    QualType ExprTy = Ty;
    if (isLValue(Req.E))
      ExprTy = Ctx.getReferenceType(Ty);
    else if (isXValue(Req.E))
      ExprTy = Ctx.getReferenceType(Ty, /*IsRValue=*/true);
    const auto *Named = cast<NamedTypeRepr>(Req.Repr);
    llvm::ArrayRef<TypeRepr *> Written = Named->getTemplateArgs();
    if (Named->getQualifier() == "std") {
      // The two the compiler provides until there is a standard library.
      bool IsSame = Named->getName() == "same_as";
      if ((!IsSame && Named->getName() != "convertible_to") ||
          Written.size() != 1) {
        Trap = Trapped.get();
        error(Named->getRange().Start,
              "after '->' the compiler knows 'std::same_as<T>' and "
              "'std::convertible_to<T>' from the standard library",
              Named->getRange());
        return Fail(Named->getRange(), "is not a concept");
      }
      QualType Wanted = resolveType(Written[0]);
      if (!Wanted || Quiet.Errors)
        return Fail(Written[0]->getRange(), "is not valid: " + Quiet.First);
      bool Holds = IsSame ? ExprTy == Wanted
                          : !Wanted->isVoid() &&
                                conversionRank(Req.E, Wanted) >= 0;
      if (!Holds)
        return Fail(Req.E->getRange(),
                    "has type '" + toString(ExprTy) + "', which " +
                        (IsSame ? "is not '" : "does not convert to '") +
                        toString(Wanted) + "'");
      continue;
    }
    const ConceptDecl *C =
        findConcept(Named->getQualifier(), Named->getName(), Named->getRange());
    if (!C) {
      Trap = Trapped.get();
      error(Named->getRange().Start,
            "'" + Named->getName() + "' is not a concept; what follows '->' "
            "says which concept the type of the expression satisfies",
            Named->getRange());
      return Fail(Named->getRange(), "is not a concept");
    }
    llvm::SmallVector<TemplateArg, 2> Args;
    Args.push_back(ExprTy.getNonReferenceType().withoutConst());
    if (!resolveConceptArgs(C, Written, Named->getRange(), Args) ||
        Quiet.Errors)
      return Fail(Named->getRange(), "is not valid: " + Quiet.First);
    Trap = Trapped.get();
    std::string Inner;
    if (!isConceptSatisfied(C, Args, Why ? &Inner : nullptr)) {
      if (Why)
        *Why = "the type of '" + sourceText(Req.E->getRange()) + "': " + Inner;
      return false;
    }
  }
  return true;
}

QualType Sema::checkRequiresExpr(RequiresExpr *E) {
  if (!constraintsUsable(E->getLoc(), E->getRange()))
    return {};
  bool Holds = checkRequirements(E, nullptr);
  setType(E, Ctx.getBoolType());
  setValue(E, Holds);
  return Ctx.getBoolType();
}

QualType Sema::checkConceptId(DeclRefExpr *E, const ConceptDecl *C) {
  setTarget(E, const_cast<ConceptDecl *>(C));
  if (!E->hasTemplateArgs()) {
    error(E->getLoc(),
          "'" + E->getName() + "' is a concept; say what it is asked about: '" +
              E->getName() + "<...>'",
          E->getRange());
    return {};
  }
  llvm::SmallVector<TemplateArg, 2> Args;
  if (!constraintsUsable(E->getLoc(), E->getRange()) ||
      !resolveConceptArgs(C, E->getTemplateArgs(), E->getRange(), Args))
    return {};
  bool Holds = isConceptSatisfied(C, Args, nullptr);
  setType(E, Ctx.getBoolType());
  setValue(E, Holds);
  return Ctx.getBoolType();
}

//===----------------------------------------------------------------------===//
// Which constraint requires more (spec §8.7)
//===----------------------------------------------------------------------===//

/// Decides whether one constraint requires everything another one does,
/// the way C++ does it ("subsumption"), without looking at any type.
///
/// A constraint is taken apart into the conditions it is made of: '&&'
/// and '||' are followed, a concept is replaced by its definition, and
/// what is left - a requires-expression, a comparison, a negation - is a
/// condition. Two conditions are the same only if they are the same piece
/// of source text asked about the same template parameters; "sizeof(T) <=
/// 4" written out twice is two conditions. That is why conditions that
/// are meant to be compared have to be given a name, as a concept.
///
/// P requires everything Q does if, whichever way P can hold, each thing
/// Q asks for is among what holds then.
class Sema::ConstraintOrder {
public:
  explicit ConstraintOrder(Sema &S) : S(S) {}

  /// What a template parameter name stands for: "$0" for the first
  /// parameter of the template the constraint belongs to, or what a
  /// concept was asked about, written in those terms.
  using Env = llvm::StringMap<std::string>;

  static Env paramsOf(const TemplateDecl *T) {
    Env Out;
    for (size_t I = 0; I != T->getParams().size(); ++I)
      Out[T->getParams()[I].Name] = "$" + std::to_string(I);
    return Out;
  }

  /// Whether P, written in module M, requires everything Q does.
  bool subsumes(Expr *P, const Env &PEnv, Expr *Q, const Env &QEnv,
                const TemplateDecl *Where) {
    Clauses PWays, QNeeds;
    bool Ok = true;
    // Nothing required: holds in one way, in which nothing is known.
    if (P)
      PWays = normalForm(P, PEnv, Where->getModule(), Where->getFile(),
                         /*Disjunctive=*/true, 0, Ok);
    else
      PWays.emplace_back();
    if (Q)
      QNeeds = normalForm(Q, QEnv, Where->getModule(), Where->getFile(),
                          /*Disjunctive=*/false, 0, Ok);
    if (!Ok)
      return false;
    for (const Clause &Way : PWays)
      for (const Clause &Need : QNeeds)
        if (llvm::none_of(Way, [&](unsigned A) {
              return llvm::is_contained(Need, A);
            }))
          return false;
    return true;
  }

private:
  /// The conditions of one clause, by number.
  using Clause = llvm::SmallVector<unsigned, 4>;
  using Clauses = std::vector<Clause>;
  /// More clauses than this and the constraints are not compared.
  static constexpr size_t MaxClauses = 4096;

  unsigned atom(const Expr *E, const Env &Params) {
    // Only the parameters the condition names make it what it is:
    // "Small<T>" in "concept Both<T, U>" is the same condition whatever U
    // is.
    std::string Text = sourceText(E->getRange());
    std::vector<std::string> Used;
    for (size_t I = 0; I != Text.size();) {
      if (!isalpha(static_cast<unsigned char>(Text[I])) && Text[I] != '_') {
        ++I;
        continue;
      }
      size_t End = I;
      while (End != Text.size() &&
             (isalnum(static_cast<unsigned char>(Text[End])) ||
              Text[End] == '_'))
        ++End;
      // "auto:1": the name of a parameter written as 'auto'.
      if (auto It = Params.find(Text.substr(I, End - I)); It != Params.end())
        Used.push_back(It->getKey().str() + "=" + It->second);
      I = End;
    }
    // The condition a shorthand stands for has no text of its own that
    // names the parameter: "Key auto x".
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
      for (const TypeRepr *Arg : Ref->getTemplateArgs())
        Used.push_back("<" + canonical(Arg, Params));
    llvm::sort(Used);
    Used.erase(std::unique(Used.begin(), Used.end()), Used.end());
    std::string Key = llvm::join(Used, ";");
    for (size_t I = 0; I != Atoms.size(); ++I)
      if (Atoms[I].first == E && Atoms[I].second == Key)
        return I;
    Atoms.push_back({E, std::move(Key)});
    return Atoms.size() - 1;
  }

  /// A type as it is written, with the template parameters replaced by
  /// what they stand for.
  std::string canonical(const TypeRepr *T, const Env &Params) {
    std::string Const = T->isConst() ? "const " : "";
    if (const auto *N = dyn_cast<NamedTypeRepr>(T)) {
      if (N->getOuter())
        return Const + canonical(N->getOuter(), Params) +
               "::" + N->getName().str();
      if (N->getQualifier().empty() && !N->hasTemplateArgs())
        if (auto It = Params.find(N->getName()); It != Params.end())
          return Const + It->second;
      std::string Out = Const;
      if (!N->getQualifier().empty())
        Out += N->getQualifier().str() + "::";
      Out += N->getName();
      if (N->hasTemplateArgs()) {
        Out += "<";
        for (const TypeRepr *Arg : N->getTemplateArgs())
          Out += canonical(Arg, Params) + ",";
        Out += ">";
      }
      return Out;
    }
    if (const auto *P = dyn_cast<PointerTypeRepr>(T))
      return canonical(P->getPointee(), Params) + (T->isConst() ? "*const" : "*");
    if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(T))
      return canonical(Ref->getReferent(), Params) + (Ref->isRValue() ? "&&" : "&");
    if (const auto *B = dyn_cast<BuiltinTypeRepr>(T))
      return Const + getBuiltinTypeName(B->getBuiltinKind());
    // A value. A template parameter on its own is what it stands for; any
    // other expression is only ever the same as itself.
    const Expr *Value = withoutParens(cast<ValueTypeRepr>(T)->getValue());
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Value);
        Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs())
      if (auto It = Params.find(Ref->getName()); It != Params.end())
        return It->second;
    return "(" + sourceText(Value->getRange()) + "@" +
           std::to_string(reinterpret_cast<uintptr_t>(Value)) + ")";
  }

  /// The constraint as a list of clauses. Disjunctive: the ways it can
  /// hold, each a list of conditions that hold together. Otherwise: what
  /// it asks for, each a list of conditions one of which has to hold.
  Clauses normalForm(Expr *E, const Env &Params, const ModuleDecl *Mod,
                     TranslationUnit *File, bool Disjunctive, unsigned Depth,
                     bool &Ok) {
    Expr *Inner = const_cast<Expr *>(withoutParens(E));
    if (auto *B = dyn_cast<BinaryExpr>(Inner);
        B && (B->getOp() == BinaryOp::LogicalAnd ||
              B->getOp() == BinaryOp::LogicalOr)) {
      Clauses L = normalForm(B->getLHS(), Params, Mod, File, Disjunctive,
                             Depth, Ok);
      Clauses Rs = normalForm(B->getRHS(), Params, Mod, File, Disjunctive,
                              Depth, Ok);
      if (!Ok)
        return {};
      // '||' adds ways to hold and '&&' adds things asked for; the other
      // way round, every clause of one side meets every clause of the
      // other.
      if ((B->getOp() == BinaryOp::LogicalOr) == Disjunctive) {
        L.insert(L.end(), Rs.begin(), Rs.end());
        Ok = L.size() <= MaxClauses;
        return L;
      }
      if (L.size() * Rs.size() > MaxClauses) {
        Ok = false;
        return {};
      }
      Clauses Out;
      for (const Clause &A : L)
        for (const Clause &C : Rs) {
          Out.push_back(A);
          Out.back().append(C.begin(), C.end());
        }
      return Out;
    }
    if (auto *Ref = dyn_cast<DeclRefExpr>(Inner);
        Ref && Ref->hasTemplateArgs() && Depth < MaxInstantiationDepth) {
      // Looked up where the constraint is written.
      const ConceptDecl *C;
      {
        ConstraintScope Scope(S, Mod, File, {}, {}, Ref->getLoc());
        C = S.findConcept(Ref->getQualifier(), Ref->getName(), Ref->getRange());
      }
      if (C && C->getParams().size() == Ref->getTemplateArgs().size()) {
        Env Inside;
        for (size_t I = 0; I != C->getParams().size(); ++I)
          Inside[C->getParams()[I].Name] =
              canonical(Ref->getTemplateArgs()[I], Params);
        return normalForm(C->getConstraint(), Inside, C->getModule(),
                          C->getFile(), Disjunctive, Depth + 1, Ok);
      }
    }
    return {Clause{atom(Inner, Params)}};
  }

  Sema &S;
  std::vector<std::pair<const Expr *, std::string>> Atoms;
};

int Sema::compareConstraints(const TemplateDecl *A, const TemplateDecl *B) {
  // The names in the arguments of a concept mean what they mean in the
  // module they are written in.
  if (A->getModule() != B->getModule() ||
      (!A->getRequiresClause() && !B->getRequiresClause()))
    return 0;
  ConstraintOrder Order(*this);
  ConstraintOrder::Env AEnv = ConstraintOrder::paramsOf(A);
  ConstraintOrder::Env BEnv = ConstraintOrder::paramsOf(B);
  bool AB = Order.subsumes(A->getRequiresClause(), AEnv,
                           B->getRequiresClause(), BEnv, A);
  bool BA = Order.subsumes(B->getRequiresClause(), BEnv,
                           A->getRequiresClause(), AEnv, A);
  return AB == BA ? 0 : AB ? -1 : 1;
}

int Sema::compareConstraints(const FunctionDecl *A, const FunctionDecl *B) {
  if (A->getParent() != B->getParent() ||
      (!A->getRequiresClause() && !B->getRequiresClause()))
    return 0;
  const TemplateDecl *T = A->getParent()->getTemplate();
  ConstraintOrder Order(*this);
  ConstraintOrder::Env Params = ConstraintOrder::paramsOf(T);
  bool AB = Order.subsumes(A->getRequiresClause(), Params,
                           B->getRequiresClause(), Params, T);
  bool BA = Order.subsumes(B->getRequiresClause(), Params,
                           A->getRequiresClause(), Params, T);
  return AB == BA ? 0 : AB ? -1 : 1;
}

//===----------------------------------------------------------------------===//
// Type aliases (spec §4.7)
//===----------------------------------------------------------------------===//

QualType Sema::resolveAlias(AliasDecl *A, llvm::SMLoc Loc) {
  if (A->getState() == AliasDecl::Resolved)
    return A->getType();
  if (A->getState() == AliasDecl::Resolving) {
    error(Loc, "the alias '" + A->getName() + "' stands for itself");
    note(A->getNameLoc(), "'" + A->getName() + "' is declared here");
    return {};
  }
  A->setResolving();
  QualType Ty;
  // "using T = decltype(f());" named by a member's type: the alias waits
  // with it.
  bool DeferredBefore = Waited;
  Waited = false;
  if (const RecordDecl *Parent = A->getParentClass();
      Parent && Parent->isInstantiated()) {
    // A member of a class made from a template: the template parameters
    // stand for the arguments of the class.
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, Parent);
      llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, Parent);
      llvm::SaveAndRestore<bool> Named(NamedByMemberAlias, true);
      Ty = resolveType(A->getTarget(), /*AllowAuto=*/false,
                       /*AllowFunction=*/true);
    }
    noteInstantiation(Parent, ErrorsBefore);
  } else {
    // In the module and the file the alias is written in, whoever asks;
    // for a member, inside its class.
    // What naming the type looks up belongs to the alias: every module
    // that uses the name depends on it.
    ConstraintScope Scope(*this, A->getModule(), A->getFile(), {}, {},
                          A->getNameLoc());
    llvm::SaveAndRestore<UseSet *> Uses(CurUses,
                                        Deps ? &Deps->of(A) : nullptr);
    // A mistake in it is a mistake, also when the first to ask is a
    // requires-expression.
    llvm::SaveAndRestore<DiagTrap *> Loud(Trap, nullptr);
    llvm::SaveAndRestore InInst(InInstantiation, false);
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord,
                                                     A->getParentClass());
    Ty = resolveType(A->getTarget(), /*AllowAuto=*/false,
                     /*AllowFunction=*/true);
  }
  if (Waited) {
    A->setUnresolved();
    return {};
  }
  Waited = DeferredBefore;
  // The module of the alias depends on the same things: what it tells
  // the modules that use the name changes with them.
  if (Deps) {
    const UseSet &Own = Deps->of(A);
    UseSet &Module = Deps->of(A->getModule());
    for (const UseSet::Name &N : Own.Names)
      Module.addName(N.first, N.second);
    for (const Decl *D : Own.Instances)
      Module.addInstance(D);
  }
  A->setType(Ty);
  return Ty;
}

QualType Sema::resolveAliasTemplate(const TemplateDecl *T,
                                    llvm::ArrayRef<TemplateArg> Args,
                                    llvm::SMLoc Loc) {
  auto Name = [&] {
    std::string Out = T->getName().str() + "<";
    for (size_t I = 0; I != Args.size(); ++I)
      Out += (I ? ", " : "") + toString(Args[I]);
    return Out + ">";
  };
  // "template<Key K> using ..."
  if (T->getRequiresClause()) {
    std::string Why;
    if (!checkTemplateConstraint(T, Args, &Why)) {
      error(Loc, "'" + Name() + "' cannot be used: the constraint of '" +
                     T->getName() + "' is not satisfied: " + Why);
      note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
      return {};
    }
  }
  // An alias that names itself with other arguments, without end.
  if (AliasDepth >= MaxInstantiationDepth) {
    error(T->getNameLoc(), "the alias template '" + T->getName() +
                               "' is more than " +
                               llvm::Twine(MaxInstantiationDepth) +
                               " aliases deep; it probably leads to itself");
    return {};
  }
  // The name with arguments stands for the type, so the type is named
  // again for each use: nothing is kept, and what naming it looks up is
  // looked up by the code that uses the alias.
  unsigned Before = Diags.getNumErrors();
  QualType Ty;
  {
    ConstraintScope Scope(*this, T->getModule(), T->getFile(), T->getParams(),
                          Args, T->getNameLoc());
    llvm::SaveAndRestore Deeper(AliasDepth, AliasDepth + 1);
    Ty = resolveType(cast<AliasDecl>(T->getPattern())->getTarget(),
                     /*AllowAuto=*/false, /*AllowFunction=*/true);
  }
  // The mistake is in what the alias stands for; this is who named it.
  if (!Ty && Diags.getNumErrors() != Before && AliasDepth == 0)
    note(Loc, "in '" + Name() + "', named here");
  return Ty;
}

/// Writes out what an alias template stands for.
class Sema::AliasExpander {
public:
  explicit AliasExpander(Sema &S) : S(S) {}

  /// What Written stands for if it names an alias template where it is
  /// written, in module Mod and file File. Null if it does not, or if
  /// what it stands for cannot be written out.
  const TypeRepr *expand(const NamedTypeRepr *Written, const ModuleDecl *Mod,
                         TranslationUnit *File) {
    if (auto It = S.ExpandedAliases.find(Written);
        It != S.ExpandedAliases.end())
      return It->second;
    const Decl *D = find(S, Written, Mod, File);
    const TypeRepr *Expanded = nullptr;
    const auto *Alias = llvm::dyn_cast_if_present<TemplateDecl>(D);
    if (Alias && Alias->isAliasTemplate() &&
        fitsParams(Alias, Written->getTemplateArgs()) &&
        Depth < MaxInstantiationDepth) {
      ++Depth;
      Expanded = substitute(cast<AliasDecl>(Alias->getPattern())->getTarget(),
                            Alias, Written->getTemplateArgs());
      --Depth;
    }
    S.ExpandedAliases[Written] = Expanded;
    return Expanded;
  }

  /// What the name of Written is, where it is written; quietly null if
  /// nothing.
  static const Decl *find(Sema &S, const NamedTypeRepr *Written,
                          const ModuleDecl *Mod, TranslationUnit *File) {
    ConstraintScope Scope(S, Mod, File, {}, {}, Written->getRange().Start);
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(S.Trap, &Quiet);
    if (Written->getQualifier().empty())
      return S.lookup(Written->getName());
    if (const ModuleDecl *Other; S.findModule(
            Written->getQualifier(), Written->getRange(), Other)) {
      S.noteName(Other, Written->getName());
      return Other->Names.lookup(Written->getName());
    }
    return nullptr;
  }

private:
  /// Whether the arguments written go one to one with the parameters of
  /// the alias, those for a pack at the end ("index_sequence<I, Is...>"
  /// for "template<size_t... Is>") all going to it.
  static bool fitsParams(const TemplateDecl *Alias,
                         llvm::ArrayRef<TypeRepr *> Args) {
    llvm::ArrayRef<TemplateParam> Params = Alias->getParams();
    bool HasPack = !Params.empty() && Params.back().IsPack;
    size_t Fixed = Params.size() - (HasPack ? 1 : 0);
    if (HasPack ? Args.size() < Fixed : Args.size() != Params.size())
      return false;
    // An expansion before the pack would have to be split up.
    return !HasPack ||
           llvm::none_of(Args.take_front(Fixed), [](const TypeRepr *A) {
             return isa<PackExpansionTypeRepr>(A);
           });
  }

  /// Target, written in the alias template Alias, with the parameters of
  /// the alias replaced by what they were given. Null if a parameter is
  /// used in a way that cannot be written out: inside a value expression,
  /// or the pack of the alias other than as "Ts..." among template
  /// arguments.
  const TypeRepr *substitute(const TypeRepr *Target, const TemplateDecl *Alias,
                             llvm::ArrayRef<TypeRepr *> Args) {
    llvm::ArrayRef<TemplateParam> Params = Alias->getParams();
    bool HasPack = !Params.empty() && Params.back().IsPack;
    size_t Fixed = Params.size() - (HasPack ? 1 : 0);
    llvm::StringRef PackName = HasPack ? Params.back().Name : "";
    bool PackAlone = false;
    auto Find = [&](llvm::StringRef Name) -> const TypeRepr * {
      for (size_t I = 0; I != Fixed; ++I)
        if (Params[I].Name == Name)
          return Args[I];
      PackAlone |= HasPack && Name == PackName;
      return nullptr;
    };
    const TypeRepr *Result = substituteIn(Target, Alias, Args, Find);
    return PackAlone ? nullptr : Result;
  }

  template <typename FindFn>
  const TypeRepr *substituteIn(const TypeRepr *Target,
                               const TemplateDecl *Alias,
                               llvm::ArrayRef<TypeRepr *> Args,
                               FindFn &Find) {
    llvm::ArrayRef<TemplateParam> Params = Alias->getParams();
    bool HasPack = !Params.empty() && Params.back().IsPack;
    size_t Fixed = Params.size() - (HasPack ? 1 : 0);
    ASTContext &Ctx = S.Ctx;
    if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(Target)) {
      const TypeRepr *Inner = substituteIn(Ref->getReferent(), Alias, Args, Find);
      return Inner ? Ctx.create<ReferenceTypeRepr>(
                         const_cast<TypeRepr *>(Inner), Ref->isRValue(),
                         Target->getRange())
                   : nullptr;
    }
    if (const auto *Ptr = dyn_cast<PointerTypeRepr>(Target)) {
      const TypeRepr *Inner = substituteIn(Ptr->getPointee(), Alias, Args, Find);
      return Inner ? Ctx.create<PointerTypeRepr>(const_cast<TypeRepr *>(Inner),
                                                 Target->isConst(),
                                                 Target->getRange())
                   : nullptr;
    }
    if (const auto *Value = dyn_cast<ValueTypeRepr>(Target)) {
      const auto *Ref = dyn_cast<DeclRefExpr>(Value->getValue());
      if (Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs())
        if (const TypeRepr *Arg = Find(Ref->getName()))
          return Arg;
      // Any other expression is kept as it is; one that names a parameter
      // of the alias cannot be.
      std::string Text(Target->getRange().Start.getPointer(),
                       Target->getRange().End.getPointer());
      for (const TemplateParam &P : Params)
        if (Text.find(P.Name.str()) != std::string::npos)
          return nullptr;
      return Target;
    }
    const auto *Named = dyn_cast<NamedTypeRepr>(Target);
    if (!Named)
      return Target; // a built-in type
    if (Named->getOuter()) {
      // "typename T::Kind": the member of what T stands for.
      const TypeRepr *Outer = substituteIn(Named->getOuter(), Alias, Args, Find);
      return Outer ? made(Ctx.create<NamedTypeRepr>(
                         Named->getName(), Named->isConst(), Named->getRange(),
                         llvm::StringRef(), llvm::ArrayRef<TypeRepr *>(),
                         false, Outer))
                   : nullptr;
    }
    if (Named->getQualifier().empty() && !Named->hasTemplateArgs())
      if (const TypeRepr *Arg = Find(Named->getName())) {
        if (!Named->isConst() || Arg->isConst())
          return Arg;
        // "const T" with T = "Point*" is a const pointer; with T a name
        // it is that name, const.
        if (const auto *N = dyn_cast<NamedTypeRepr>(Arg))
          return made(Ctx.create<NamedTypeRepr>(
              N->getName(), true, N->getRange(), N->getQualifier(),
              N->getTemplateArgs(), N->hasTemplateArgs(), N->getOuter()));
        if (const auto *P = dyn_cast<PointerTypeRepr>(Arg))
          return Ctx.create<PointerTypeRepr>(P->getPointee(), true,
                                             P->getRange());
        if (const auto *B = dyn_cast<BuiltinTypeRepr>(Arg))
          return Ctx.create<BuiltinTypeRepr>(B->getBuiltinKind(), true,
                                             B->getRange());
        return nullptr;
      }
    if (!Named->hasTemplateArgs())
      return Target;
    // An alias template named by an alias template: written out where the
    // outer one is written, then in terms of the outer one's arguments.
    if (const TypeRepr *Inner =
            expand(Named, Alias->getModule(), Alias->getFile()))
      return substituteIn(Inner, Alias, Args, Find);
    llvm::SmallVector<TypeRepr *, 2> NewArgs;
    for (const TypeRepr *Arg : Named->getTemplateArgs()) {
      if (const auto *X = dyn_cast<PackExpansionTypeRepr>(Arg)) {
        // "Ts..." with Ts the pack of the alias: what was given for it.
        if (HasPack &&
            llvm::is_contained(X->getPacks(), Params.back().Name)) {
          if (namesOnly(X->getPattern()) != Params.back().Name)
            return nullptr;
          for (TypeRepr *Given : Args.drop_front(Fixed))
            NewArgs.push_back(Given);
          continue;
        }
        // An expansion of another pack, whose pattern may name the
        // other parameters of the alias.
        const TypeRepr *Pattern = substituteIn(X->getPattern(), Alias, Args,
                                               Find);
        if (!Pattern)
          return nullptr;
        NewArgs.push_back(
            Pattern == X->getPattern()
                ? const_cast<TypeRepr *>(Arg)
                : Ctx.create<PackExpansionTypeRepr>(
                      const_cast<TypeRepr *>(Pattern), X->getPacks(),
                      X->getRange()));
        continue;
      }
      const TypeRepr *New = substituteIn(Arg, Alias, Args, Find);
      if (!New)
        return nullptr;
      NewArgs.push_back(const_cast<TypeRepr *>(New));
    }
    return made(Ctx.create<NamedTypeRepr>(
        Named->getName(), Named->isConst(), Named->getRange(),
        Named->getQualifier(), Ctx.copyArray<TypeRepr *>(NewArgs), true));
  }

  /// The name R is, if it is nothing but a name: "Ts" or the value "Is".
  static llvm::StringRef namesOnly(const TypeRepr *R) {
    if (const auto *Named = dyn_cast<NamedTypeRepr>(R))
      return Named->getQualifier().empty() && !Named->hasTemplateArgs() &&
                     !Named->getOuter() && !Named->isConst()
                 ? Named->getName()
                 : llvm::StringRef();
    if (const auto *Value = dyn_cast<ValueTypeRepr>(R))
      if (const auto *Ref = dyn_cast<DeclRefExpr>(Value->getValue()))
        return Ref->getQualifier().empty() && !Ref->hasTemplateArgs()
                   ? Ref->getName()
                   : llvm::StringRef();
    return {};
  }

  /// What is made here is not looked up again: its name was looked up
  /// where it is written, and is not an alias template.
  const NamedTypeRepr *made(const NamedTypeRepr *N) {
    S.ExpandedAliases[N] = nullptr;
    return N;
  }

  Sema &S;
  unsigned Depth = 0;
};

const TypeRepr *Sema::expandAliasRepr(const NamedTypeRepr *Written,
                                      const TemplateDecl *Where) {
  return AliasExpander(*this).expand(Written, Where->getModule(),
                                     Where->getFile());
}

bool Sema::namesClassTemplate(const NamedTypeRepr *Written,
                              const TemplateDecl *Where) {
  const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(AliasExpander::find(
      *this, Written, Where->getModule(), Where->getFile()));
  return T && !T->isAliasTemplate() && isa<RecordDecl>(T->getPattern());
}

//===----------------------------------------------------------------------===//
// Enums: here for ConstraintScope, like the aliases
//===----------------------------------------------------------------------===//

void Sema::completeEnum(EnumDecl *E) {
  if (E->getState() != EnumDecl::Incomplete)
    return;
  E->setState(EnumDecl::Completing);
  // One declared inside a class is part of the class: the other types
  // declared there can be named in its values, and what the values look
  // up belongs to the class.
  const RecordDecl *Class = E->getParentClass();
  const Decl *Owner = Class ? static_cast<const Decl *>(Class) : E;
  // A value that calls a function of the module before those are known
  // makes the enum wait, and whatever asked for it (waitForFunctions).
  bool WaitedBefore = Waited;
  Waited = false;
  auto Wait = [&] {
    if (!Waited) {
      Waited = WaitedBefore;
      return false;
    }
    // Worked out again when somebody asks once the functions are known.
    E->setState(EnumDecl::Incomplete);
    for (EnumeratorDecl *Name : E->getEnumerators())
      Name->setValued(false);
    return true;
  };
  if (Class && Class->isInstantiated()) {
    // In a class made from a template the values can depend on the
    // template arguments. They are worked out when something asks for
    // them, so that a class whose enum cannot be given values for some
    // arguments is still usable for the rest, as in C++.
    bool CouldWait = CanWait;
    std::vector<HeldDiag> *OuterHeld = Held;
    InstantiationScope Scope(*this, Class);
    // Unlike the rest of an instantiation, the values can wait as those
    // of any enum do: nothing is kept from a try that waited.
    llvm::SaveAndRestore<bool> Can(CanWait, CouldWait);
    llvm::SaveAndRestore<std::vector<HeldDiag> *> Hold(Held, OuterHeld);
    // Kept: a lambda in a value has its closure type checked here.
    llvm::SaveAndRestore<BodyInfo *> Exprs(Body, Ctx.createBodyInfo());
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, Class);
    computeEnumValues(E);
    Wait();
    return;
  }
  {
    // In the module and the file the enum is written in, whoever asks.
    // What the values look up belongs to the enum.
    ConstraintScope Scope(*this, E->getModule(), E->getFile(), {}, {},
                          E->getNameLoc());
    llvm::SaveAndRestore<UseSet *> Uses(CurUses,
                                        Deps ? &Deps->of(Owner) : nullptr);
    llvm::SaveAndRestore<DiagTrap *> Loud(Trap, nullptr);
    llvm::SaveAndRestore InInst(InInstantiation, false);
    llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, Class);
    llvm::SaveAndRestore<BodyInfo *> Exprs(Body, Ctx.createBodyInfo());
    computeEnumValues(E);
  }
  if (Wait())
    return;

  // The module of the enum depends on what its values looked up: what it
  // tells the modules that use the enum changes with them.
  if (Deps) {
    const UseSet &Own = Deps->of(Owner);
    UseSet &Module = Deps->of(E->getModule());
    for (const UseSet::Name &N : Own.Names)
      Module.addName(N.first, N.second);
    for (const Decl *D : Own.Instances)
      Module.addInstance(D);
  }
}

void Sema::completeEnumOrWait(EnumDecl *E) {
  // Once the functions are known nothing waits, and what is reported is
  // reported at once: held back, it would be reported again.
  if (FunctionsDeclared)
    completeEnum(E);
  else
    deferring([&] { completeEnum(E); });
}

void Sema::computeEnumValues(EnumDecl *E) {
  llvm::SaveAndRestore<const EnumDecl *> Valued(EnumBeingValued, E);
  llvm::SaveAndRestore<unsigned> Value(CheckingValue, CheckingValue + 1);
  llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly, CompileTimeOnly + 1);
  // Outside functions, a lambda in a value only ever runs while compiling,
  // as one in a static_assert; it is named after no variable.
  llvm::SaveAndRestore<const BodyInfo *> CompileTime(CompileTimeBody, Body);
  llvm::SaveAndRestore<const VarDecl *> NoVariable(LambdaVariable, nullptr);
  QualType U = E->getUnderlyingType();
  unsigned Width = U->getIntegerWidth();
  bool Signed = U->isSignedInteger();

  // Between the braces the names before the one being given a value can
  // be written on their own, and are integers there, as in C++:
  // "All = Read | Write".
  ScopeRAII Names(*this);

  llvm::StringMap<const EnumeratorDecl *> Seen;
  // The value the next name gets if none is written; empty after the
  // largest value of the type.
  std::optional<llvm::APSInt> Next = llvm::APSInt(llvm::APInt(Width, 0), !Signed);
  for (EnumeratorDecl *Name : E->getEnumerators()) {
    auto [It, New] = Seen.insert({Name->getName(), Name});
    if (!New) {
      error(Name->getNameLoc(), "'" + E->getName() + "' has a name '" +
                                    Name->getName() + "' already");
      note(It->second->getNameLoc(), "it is here");
    }
    std::optional<llvm::APSInt> V;
    if (Expr *Init = Name->getInit()) {
      QualType Ty = checkExpr(Init, U).withoutConst();
      if (Ty && !Ty->isInteger()) {
        error(Init->getLoc(),
              "the value of a name of an enum is an integer, not a '" +
                  toString(Ty) + "'" +
                  (Ty->isEnum() ? "; convert it, as in 'int32_t(...)'" : ""),
              Init->getRange());
      } else if (Ty) {
        // What goes wrong running it only means there is no value, as
        // for a constant: the rest of the program is compiled on.
        unsigned Before = Diags.getNumErrors();
        {
          HarmlessRAII Harmless(*this);
          V = evaluateConstant(Init, "the value of a name of an enum");
          if (!V && Diags.getNumErrors() == Before && !Waited) {
            llvm::SaveAndRestore<bool> Reporting(ReportingValue, true);
            error(Name->getNameLoc(),
                  "the compiler cannot work out the value of '" +
                      Name->getName() + "'" +
                      llvm::StringRef(isWhole() ? "" : OtherErrors));
          }
        }
        bool Fits = !V || (Signed ? (V->isSigned()
                                         ? V->getSignificantBits() <= Width
                                         : V->getActiveBits() < Width)
                                  : (!V->isNegative() &&
                                     V->getActiveBits() <= Width));
        if (!Fits) {
          error(Init->getLoc(),
                "the value " + llvm::toString(*V, 10, V->isSigned()) +
                    " is not a value of type '" + toString(U) +
                    "', which '" + E->getName() + "' is stored as",
                Init->getRange());
          V.reset();
        }
      }
      if (V) {
        V = V->extOrTrunc(Width);
        V->setIsUnsigned(!Signed);
      }
    } else if (Next) {
      V = Next;
    } else {
      error(Name->getNameLoc(),
            "'" + Name->getName() + "' would be one more than the largest "
            "value of type '" + toString(U) + "'; give it a value or store '" +
                E->getName() + "' as a wider type");
    }
    // After an error the names go on from zero: one error, not one per
    // name that follows.
    if (!V)
      V = llvm::APSInt(llvm::APInt(Width, 0), !Signed);
    Name->setValue(V->getZExtValue());
    Name->setValued();
    if (New)
      Scopes.back()[Name->getName()] = Ctx.create<ConstantDecl>(
          Name->getName(), Name->getNameLoc(), U, Name->getValue());
    if (*V == llvm::APSInt::getMaxValue(Width, !Signed))
      Next.reset();
    else
      Next = llvm::APSInt(*V + llvm::APSInt(llvm::APInt(Width, 1), !Signed),
                          !Signed);
  }
  E->setState(EnumDecl::Complete);
}

QualType Sema::checkStaticMember(EnumeratorExpr *E, const RecordDecl *R,
                                 QualType Hint) {
  std::string Name = R->getQualifiedName() + "::" + E->getName().str();
  // "Circle::origin" may be a member of Shape.
  R = memberScope(R, E->getName());
  if (VarDecl *V = R->findStaticVar(E->getName())) {
    if (!checkMemberAccess(R, V, V->getAccess(), E->getNameLoc()) ||
        !checkGlobal(V, E->getLoc()))
      return {};
    setTarget(E, V);
    QualType Ty = V->getType().getNonReferenceType();
    setType(E, Ty, /*IsLValue=*/true);
    return Ty;
  }
  resolvePendingMethods(R, E->getName());
  if (hasMemberFunction(R, E->getName())) {
    llvm::SmallVector<FunctionDecl *, 2> Static =
        staticMethods(R, E->getName());
    if (Static.empty()) {
      // C++ has "&Class::f", a pointer to a member function; Kern does
      // not (spec §3.1).
      error(E->getNameLoc(),
            "'" + Name + "' is a member function that is not static, which "
            "cannot be used as a value; a lambda can call it",
            E->getRange());
      return {};
    }
    QualType Ty = checkFunctionName(E, Name, Static, Hint);
    if (!Ty)
      return {};
    const auto *F = cast<FunctionDecl>(Body->get(E).Target);
    if (!checkMemberAccess(R, F, F->getAccess(), E->getNameLoc()))
      return {};
    return Ty;
  }
  if (findObjectMember(R, E->getName())) {
    error(E->getNameLoc(),
          "'" + Name + "' is a member that each object has; use it on an "
          "object, as in 'o." + E->getName() + "'",
          E->getRange());
    return {};
  }
  error(E->getNameLoc(),
        "'" + R->getQualifiedName() + "' has no static member '" +
            E->getName() + "'",
        E->getRange());
  note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
  return {};
}

QualType Sema::checkEnumerator(EnumeratorExpr *E, QualType Hint) {
  QualType T = resolveType(E->getTypeRepr()).withoutConst();
  if (!T)
    return {};
  if (T->isRecord())
    return checkStaticMember(E, T->getRecordDecl(), Hint);
  if (!T->isEnum()) {
    error(E->getNameLoc(),
          "'" + toString(T) + "' is not an enum or a class; '::' after the "
          "name of a type is for the names of an enum and the static "
          "members of a class",
          E->getRange());
    return {};
  }
  auto *D = const_cast<EnumDecl *>(T->getEnumDecl());
  if (!valueUsableHere(D,
                       "'" + D->getName().str() + "::" + E->getName().str() +
                           "' cannot be used here: the values of '" +
                           D->getName().str() +
                           "' call a function of the module",
                       D->getModule(), E->getLoc(), E->getRange(),
                       [&] { completeEnum(D); }))
    return {};
  const EnumeratorDecl *Name = D->findEnumerator(E->getName());
  if (!Name) {
    error(E->getNameLoc(),
          "'" + D->getName() + "' has no name '" + E->getName() + "'",
          E->getRange());
    note(D->getNameLoc(), "'" + D->getName() + "' is declared here");
    return {};
  }
  if (!Name->isValued()) {
    // Only while the enum is being completed: a name used for its own
    // value, or for that of a name before it; or in a function that
    // working out one of those calls.
    if (D != EnumBeingValued) {
      error(E->getNameLoc(),
            "the value of '" + E->getName() + "' is not known yet here: this "
            "code runs while the values of '" + D->getName() + "' are worked "
            "out, before that of '" + E->getName() + "'",
            E->getRange());
      return {};
    }
    error(E->getNameLoc(),
          "the value of '" + E->getName() + "' is not known yet here; a name "
          "of an enum can use the names before it",
          E->getRange());
    return {};
  }
  setTarget(E, Name);
  // Between the braces of its enum a name has the type the enum is
  // stored as, as in C++: "All = Flags::Read | Flags::Write".
  if (D == EnumBeingValued)
    T = D->getUnderlyingType();
  setType(E, T);
  return T;
}

//===----------------------------------------------------------------------===//
// Declarations that wait for the functions of the module
//===----------------------------------------------------------------------===//

bool Sema::waitForFunctions() {
  if (!beforeFunctions() || !CanWait)
    return false;
  Waited = true;
  return true;
}

bool Sema::stopBeforeFunctions(const Expr *E) {
  if (!beforeFunctions())
    return false;
  if (!waitForFunctions())
    error(E->getLoc(),
          "the functions of the module cannot be used here: this value is "
          "worked out before they are all declared, as the arguments of a "
          "specialization are (spec §2)",
          E->getRange());
  return true;
}

bool Sema::valueUsableHere(const Decl *D, const std::string &What,
                           const ModuleDecl *Home, llvm::SMLoc Loc,
                           llvm::SMRange Range,
                           llvm::function_ref<void()> Fn) {
  // Where something can wait, or the functions are known, D is worked
  // out as usual, and what goes wrong is about D itself.
  if (CanWait || FunctionsDeclared || Home != CheckedModule) {
    Fn();
    return true;
  }
  if (!deferring(Fn))
    return true;
  error(Loc,
        What + ", and this is worked out before those are all declared, as "
               "the arguments of a specialization are (spec §2)",
        Range);
  note(D->getNameLoc(), "'" + D->getName() + "' is declared here");
  return false;
}

bool Sema::deferring(llvm::function_ref<void()> Fn) {
  std::vector<HeldDiag> Kept;
  bool Deferred;
  {
    llvm::SaveAndRestore Can(CanWait, true);
    llvm::SaveAndRestore Flag(Waited, false);
    llvm::SaveAndRestore Hold(Held, &Kept);
    Fn();
    Deferred = Waited;
  }
  if (Deferred)
    return true;
  for (HeldDiag &D : Kept)
    switch (D.TheKind) {
    case HeldDiag::Error: {
      llvm::SaveAndRestore<bool> Value(ValueOnly, D.Harmless);
      llvm::SaveAndRestore<bool> Reporting(ReportingValue, D.Harmless);
      error(D.Loc, D.Msg, D.Ranges);
      break;
    }
    case HeldDiag::Warning:
      warning(D.Loc, D.Msg, D.Ranges);
      break;
    case HeldDiag::Note:
      note(D.Loc, D.Msg);
      break;
    }
  return false;
}

bool Sema::resolveSignatureOrDefer(FunctionDecl *F, PendingDecl::Kind K,
                                   RecordDecl *R) {
  bool Resolved = false;
  if (deferring([&] { Resolved = resolveSignature(F); })) {
    F->setReturnType({});
    addPending(K, F, R);
    return false;
  }
  return Resolved;
}

void Sema::addPending(PendingDecl::Kind K, Decl *D, RecordDecl *R) {
  Pending.push_back({K, PendingDecl::Waiting, D, R, CurFile});
}

bool Sema::hasPending(const RecordDecl *R) const {
  return llvm::any_of(Pending, [&](const PendingDecl &P) {
    return P.Record == R && P.TheKind != PendingDecl::OutOfClass &&
           P.TheState != PendingDecl::Done;
  });
}

bool Sema::waitsForMembers(const RecordDecl *R) const {
  if (Pending.empty())
    return false;
  llvm::SmallPtrSet<const RecordDecl *, 8> Seen;
  auto Visit = [&](auto &&Self, const RecordDecl *C) -> bool {
    if (!Seen.insert(C).second)
      return false;
    for (const PendingDecl &P : Pending)
      if (P.Record == C && P.TheKind == PendingDecl::Field &&
          P.TheState != PendingDecl::Done)
        return true;
    for (const FieldDecl *F : C->getFields())
      if (F->getType() && F->getType()->isRecord() &&
          Self(Self, F->getType()->getRecordDecl()))
        return true;
    return false;
  };
  return Visit(Visit, R);
}

void Sema::resolvePending(size_t I) {
  if (Pending[I].TheState != PendingDecl::Waiting)
    return;
  Pending[I].TheState = PendingDecl::Resolving;
  PendingDecl P = Pending[I];
  auto Resolve = [&] {
    switch (P.TheKind) {
    case PendingDecl::Field: {
      llvm::SaveAndRestore<const RecordDecl *> InClass(CurRecord, P.Record);
      auto *F = cast<FieldDecl>(P.D);
      setFieldType(P.Record, F, resolveFieldType(F));
      break;
    }
    case PendingDecl::Constructor:
      declareConstructor(P.Record, cast<FunctionDecl>(P.D), /*Late=*/true);
      break;
    case PendingDecl::Method:
      declareMethod(P.Record, cast<FunctionDecl>(P.D), /*Late=*/true);
      break;
    case PendingDecl::Function: {
      auto *F = cast<FunctionDecl>(P.D);
      declareFunction(F);
      if (!F->getReturnType() &&
          CheckedModule->Functions.lookup(F->getName()).empty())
        FailedPending.insert(F->getName());
      break;
    }
    case PendingDecl::OutOfClass:
      checkOutOfClassDefinition(cast<FunctionDecl>(P.D));
      break;
    }
  };
  // Whoever asked, it is worked out where it is written.
  if (P.Record && P.Record->isInstantiated()) {
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, P.Record);
      Resolve();
    }
    noteInstantiation(P.Record, ErrorsBefore);
  } else {
    std::vector<llvm::StringMap<Decl *>> OuterScopes = std::move(Scopes);
    Scopes.clear();
    Scopes.resize(1);
    llvm::SaveAndRestore M(CurModule, const_cast<ModuleDecl *>(CheckedModule));
    llvm::SaveAndRestore File(CurFile, P.File);
    llvm::SaveAndRestore<FunctionDecl *> Fn(CurFunction, nullptr);
    llvm::SaveAndRestore<const RecordDecl *> Rec(CurRecord, nullptr);
    llvm::SaveAndRestore Loops(LoopDepth, 0u);
    llvm::SaveAndRestore<BodyInfo *> B(Body, nullptr);
    llvm::SaveAndRestore<UseSet *> Uses(
        CurUses, Deps ? &Deps->of(CheckedModule) : nullptr);
    llvm::SaveAndRestore Inst(InInstantiation, false);
    llvm::SaveAndRestore<DiagTrap *> Loud(Trap, nullptr);
    llvm::SaveAndRestore<std::vector<HeldDiag> *> NotHeld(Held, nullptr);
    llvm::SaveAndRestore Uneval(Unevaluated, false);
    llvm::SaveAndRestore<const Expr *> Operand(DecltypeOperand, nullptr);
    auto OuterPacks = std::move(PackIndices);
    PackIndices.clear();
    Resolve();
    PackIndices = std::move(OuterPacks);
    Scopes = std::move(OuterScopes);
  }
  Pending[I].TheState = PendingDecl::Done;
}

void Sema::completeClass(const RecordDecl *CR) {
  auto *R = const_cast<RecordDecl *>(CR);
  if (!FunctionsDeclared || CompletingClasses.count(R))
    return;
  CompletingClasses.insert(R);
  bool HadFields = false;
  // The members first, in order: one may ask about those before it.
  for (size_t I = 0; I != Pending.size(); ++I)
    if (Pending[I].Record == R && Pending[I].TheKind == PendingDecl::Field) {
      HadFields = true;
      resolvePending(I);
    }
  if (WaitingUsings.count(R)) {
    if (R->isInstantiated()) {
      InstantiationScope Scope(*this, R);
      resolveUsings(R);
    } else {
      resolveUsings(R);
    }
  }
  for (size_t I = 0; I != Pending.size(); ++I)
    if (Pending[I].Record == R &&
        (Pending[I].TheKind == PendingDecl::Constructor ||
         Pending[I].TheKind == PendingDecl::Method))
      resolvePending(I);
  // The classes it holds, whose special members its own depend on.
  for (const FieldDecl *F : R->getFields())
    if (F->getType() && F->getType()->isRecord())
      completeClass(F->getType()->getRecordDecl());
  if (HadFields) {
    checkRecordCycles(R);
    for (FieldDecl *F : CircularFields)
      F->setType({});
    CircularFields.clear();
  }
  CompletingClasses.erase(R);
  if (MembersDeclared && !R->areSpecialMembersDeclared()) {
    if (waitsForMembers(R))
      WaitingSpecialMembers.push_back(R); // on a class being completed
    else
      declareSpecialMembers(R);
  }
}

void Sema::resolvePendingFunctions(llvm::StringRef Name) {
  if (!FunctionsDeclared || Pending.empty() || CurModule != CheckedModule)
    return;
  const FunctionDecl *Own = nullptr;
  for (size_t I = 0; I != Pending.size(); ++I) {
    if (Pending[I].TheKind != PendingDecl::Function)
      continue;
    auto *F = cast<FunctionDecl>(Pending[I].D);
    if (F->getName() != Name)
      continue;
    // Not visible in its own signature, as in C++.
    if (Pending[I].TheState == PendingDecl::Resolving)
      Own = F;
    else
      resolvePending(I);
  }
  if (Own && CurModule->Functions.lookup(Name).empty() && UseLoc.isValid() &&
      !FailedPending.count(Name)) {
    // As in C++, where a function is declared once its signature ends.
    error(UseLoc, "the signature of '" + Name + "' depends on itself: a "
                  "'decltype' or a value in it needs '" + Name +
                      "', directly or through another function");
    note(Own->getNameLoc(), "'" + Name + "' is declared here");
    FailedPending.insert(Name);
  }
}

void Sema::resolvePendingMethods(const RecordDecl *R, llvm::StringRef Name) {
  if (!FunctionsDeclared || Pending.empty())
    return;
  for (size_t I = 0; I != Pending.size(); ++I)
    if (Pending[I].Record == R &&
        Pending[I].TheKind == PendingDecl::Method &&
        cast<FunctionDecl>(Pending[I].D)->getName() == Name)
      resolvePending(I);
}

bool Sema::requireComplete(QualType Ty, const Expr *E) {
  if (!Ty || !FunctionsDeclared ||
      (Pending.empty() && WaitingSpecialMembers.empty()))
    return true;
  QualType T = Ty.getNonReferenceType();
  bool Pointer = false;
  if (T->isPointer()) {
    T = T->getPointee();
    Pointer = true;
  }
  if (!T || !T->isRecord())
    return true;
  const RecordDecl *R = T->getRecordDecl();
  if (CompletingClasses.count(R)) {
    // The class whose members are being worked out: an object of it
    // needs them all, as in C++, where it is not complete yet. A pointer
    // does not, nor does a call that decltype asks about.
    if (Pointer || !E || E == DecltypeOperand)
      return true;
    for (const PendingDecl &P : Pending)
      if (P.Record == R && P.TheKind == PendingDecl::Field &&
          P.TheState != PendingDecl::Done) {
        auto *F = cast<FieldDecl>(P.D);
        error(E->getLoc(),
              "an object of '" + toString(T.withoutConst()) + "' is used "
              "here while the types of its members are being worked out: "
              "the type of '" + F->getName() + "' depends on it",
              E->getRange());
        note(F->getNameLoc(), "'" + F->getName() + "' is declared here");
        return false;
      }
    return true;
  }
  if (hasPending(R) || (MembersDeclared && !R->areSpecialMembersDeclared() &&
                        waitsForMembers(R)))
    completeClass(R);
  return true;
}

void Sema::resolveAllPending() {
  for (size_t I = 0; I != Pending.size(); ++I) {
    if (Pending[I].TheState != PendingDecl::Waiting ||
        Pending[I].TheKind == PendingDecl::OutOfClass)
      continue;
    if (Pending[I].Record)
      completeClass(Pending[I].Record);
    else
      resolvePending(I);
  }
  for (size_t I = 0; I != Pending.size(); ++I)
    resolvePending(I);
  for (size_t I = 0; I != WaitingSpecialMembers.size(); ++I)
    declareSpecialMembers(WaitingSpecialMembers[I]);
  WaitingSpecialMembers.clear();
  Pending.clear();
}
