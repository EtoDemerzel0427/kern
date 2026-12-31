#include "sema/TypedChecker.h"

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
      : Switch(S) {
    // Nothing of the code that asked: what is checked for an
    // instantiation is checked for good, once, and its errors are errors
    // even if it was first named where the question was only whether some
    // code is valid. What waits is decided by each member of it.
    S.InInstantiation = true;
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

    // The outermost scope holds what the template parameters stand for.
    // Local scopes come inside it.
    Params.emplace(S.CurScope);
    S.AroundPiece = S.CurScope;
    // A member template of a class made from a template sees the
    // arguments of its class as well.
    S.bindOuterClass(T->getOuterClass());
    S.bindTemplateParams(T->getParams(), Args, T->getNameLoc());
    // Inside "template<typename T> class vector", "vector" on its own is
    // the class being instantiated. Not for a variable template: there
    // "fact<N - 1>" is the template, and "fact" the variable.
    if (const auto *R = dyn_cast<RecordDecl>(Instance);
        R && !R->isVariableTemplate())
      Params->Names[T->getName()] = S.Ctx.create<TypeAliasDecl>(
          T->getName(), T->getNameLoc(), R->getType());
  }

private:
  ContextSwitch Switch;
  std::optional<Scope> Params;
};

void Sema::bindTemplateParams(llvm::ArrayRef<TemplateParam> Params,
                              llvm::ArrayRef<TemplateArg> Args,
                              llvm::SMLoc Loc) {
  auto Make = [&](llvm::StringRef Name, const TemplateArg &Arg) -> Decl * {
    if (Arg.IsValue)
      return Ctx.create<ConstantDecl>(Name, Loc, Arg);
    return Ctx.create<TypeAliasDecl>(Name, Loc, Arg.Ty);
  };
  auto ByParam = argsByParam(Params, Args);
  for (size_t I = 0; I != Params.size(); ++I) {
    llvm::StringRef Name = Params[I].Name;
    if (!Params[I].IsPack) {
      // Fewer arguments: a default being worked out names the ones before.
      if (!ByParam[I].empty())
        CurScope->Names[Name] = Make(Name, ByParam[I][0]);
      continue;
    }
    llvm::SmallVector<Decl *, 4> Elements;
    for (const TemplateArg &Arg : ByParam[I])
      Elements.push_back(Make(Name, Arg));
    CurScope->Names[Name] =
        Ctx.create<PackDecl>(Name, Loc, Ctx.copyArray<Decl *>(Elements));
  }
}

void Sema::bindOuterClass(const RecordDecl *R) {
  // The operator() of a generic lambda sees the template parameters of
  // the code the lambda is written in.
  if (const ClosureInfo *C = R ? R->getClosure() : nullptr) {
    for (Decl *D : C->Outer)
      CurScope->Names[D->getName()] = D;
    CurScope->Lambda = C;
    CurRecord = C->Owner;
    return;
  }
  CurRecord = R;
  // For a class declared inside one made from a template: that one.
  if (R)
    R = R->getInstantiation();
  if (!R)
    return;
  const TemplateDecl *T = R->getPatternTemplate();
  // "S<int32_t>::Box<bool>": what S has as well, further out.
  if (const RecordDecl *Around = T->getOuterClass()) {
    llvm::SaveAndRestore<const RecordDecl *> Inner(CurRecord);
    bindOuterClass(Around);
  }
  bindTemplateParams(T->getParams(), R->getPatternArgs(), T->getNameLoc());
  CurScope->Names[T->getName()] =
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
  // "void(int32_t p, decltype(p)*)": a name says something only to the
  // types of the parameters after it.
  Scope Names(CurScope);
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
      if (llvm::StringRef Name = T->getParamName(Params.size() - 1);
          !Name.empty() && Params.back()) {
        auto *P = Ctx.create<ParamDecl>(const_cast<TypeRepr *>(Param), Name,
                                        Param->getRange().Start,
                                        Param->getRange());
        P->setType(Params.back());
        CurScope->Names[Name] = P;
      }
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
  for (const Scope &S : scopesWithin(CurScope))
    if (const Decl *D = S.Names.lookup(Name))
      return dyn_cast<PackDecl>(D);
  // "Ts... elems;" of the class this code is in, or in a lambda, of the
  // class whose member function it is written in.
  if (const RecordDecl *Class = currentClass()) {
    if (const PackDecl *Pack = Class->findFieldPack(Name))
      return Pack;
    if (const ClosureInfo *C = Class->getClosure(); C && C->Owner)
      if (const PackDecl *Pack = const_cast<Sema *>(this)
                                     ->memberScope(C->Owner, Name)
                                     ->findFieldPack(Name))
        return Pack;
  }
  // Of the function that class is declared in.
  for (const LocalClassInfo *L : localClassesAround())
    for (const Decl *D : L->Outer)
      if (D->getName() == Name)
        return dyn_cast<PackDecl>(D);
  return nullptr;
}

std::optional<unsigned> Sema::currentIndex(const PackDecl *Pack) const {
  for (const auto &[Expanded, Index] : llvm::reverse(PackIndices))
    if (Expanded == Pack)
      return Index;
  // In the code of a lambda or a class declared in a function: an expansion
  // around that.
  auto Find = [&](const Surroundings &Around) -> std::optional<unsigned> {
    for (const auto &[Expanded, Index] : llvm::reverse(Around.Expanding))
      if (Expanded == Pack)
        return Index;
    return std::nullopt;
  };
  for (const Scope &S : scopesWithin(CurScope))
    if (S.Lambda)
      if (std::optional<unsigned> Index = Find(*S.Lambda))
        return Index;
  for (const LocalClassInfo *L : localClassesAround())
    if (std::optional<unsigned> Index = Find(*L))
      return Index;
  return std::nullopt;
}

Decl *Sema::currentElement(const PackDecl *Pack) const {
  std::optional<unsigned> Index = currentIndex(Pack);
  return Index ? Pack->getElements()[*Index] : nullptr;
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
  TypedChecker C(*this, typedBody());
  const hir::Expr *Object = C.objectOf(Member);
  return Object && Object->Ty->isRecord()
             ? Object->Ty->getRecordDecl()->findFieldPack(Member->getName())
             : nullptr;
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

bool Sema::mayNameObjectMember(EnumeratorExpr *E, const LambdaExpr *In,
                               const RecordDecl *Self) {
  if (namesObjectMember(E, Self))
    return true;
  // The packs that no expansion around the lambda has taken apart: those
  // are expanded in its body. A pack of types is found in the type, one of
  // values, "Tag<Is>::n", among the names the body uses.
  llvm::SmallVector<const PackDecl *, 2> Packs;
  auto Add = [&](llvm::StringRef Name) {
    const PackDecl *Pack = findPack(Name);
    if (Pack && !currentElement(Pack) && !llvm::is_contained(Packs, Pack))
      Packs.push_back(Pack);
  };
  auto Collect = [&](auto &Again, const TypeRepr *T) -> void {
    const auto *N = llvm::dyn_cast_if_present<NamedTypeRepr>(T);
    if (!N)
      return;
    if (N->getQualifier().empty() && !N->getOuter())
      Add(N->getName());
    Again(Again, N->getOuter());
    for (const TypeRepr *Arg : N->getTemplateArgs())
      Again(Again, Arg);
  };
  Collect(Collect, E->getTypeRepr());
  for (const NameUse &U : In->getUses())
    Add(U.Name);
  // Packs expanded together have the same length.
  while (!Packs.empty()) {
    size_t Size = Packs[0]->getElements().size();
    auto Same = [&](const PackDecl *P) {
      return P->getElements().size() == Size;
    };
    llvm::SmallVector<const PackDecl *, 2> Together;
    llvm::copy_if(Packs, std::back_inserter(Together), Same);
    llvm::erase_if(Packs, Same);
    for (size_t K = 0; K != Size; ++K) {
      PackElementScope Element(*this, Together, K);
      if (namesObjectMember(E, Self))
        return true;
    }
  }
  return false;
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
    CodeRecord Own;
    llvm::SaveAndRestore<CodeRecord *> In(Body, Body ? Body : &Own);
    TypedChecker C(*this, typedBody());
    Operand O =
        C.settle(C.check(Index), Ctx.getBuiltinType(BuiltinTypeKind::Size));
    if (O && !O.type()->isInteger()) {
      error(Index->getLoc(),
            "the index of a pack is an integer, not a value of type '" +
                toString(O.type().withoutConst()) + "'",
            Index->getRange());
      O = {};
    }
    hir::Expr *Value = C.finish(O ? C.value(O.E) : nullptr);
    if (!Value)
      return std::nullopt;
    std::optional<llvm::APSInt> V =
        requireConstant(Value, "the index of a pack");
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

std::optional<unsigned> Sema::checkPackIndexValue(PackIndexExpr *E,
                                                  llvm::StringRef Name,
                                                  const PackDecl *Pack) {
  if (!Pack || (!Pack->getElements().empty() &&
                isa<TypeAliasDecl>(Pack->getElements()[0]))) {
    error(E->getEllipsisLoc(),
          "'...[' takes one element of a pack of values, and '" + Name +
              "' is " + (Pack ? "a pack of types" : "not a pack"),
          E->getPack()->getRange());
    return std::nullopt;
  }
  return checkPackIndexValue(E->getIndex(), Pack, E->getEllipsisLoc());
}

bool Sema::expandArgs(llvm::ArrayRef<Expr *> &Args) {
  if (llvm::none_of(Args,
                    [](const Expr *E) { return isa<PackExpansionExpr>(E); }))
    return true;
  bool Valid = true;
  llvm::SmallVector<Expr *, 8> Out;
  for (Expr *Arg : Args) {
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
      Out.push_back(Ctx.create<PackElementExpr>(X->getPattern(), Kept, K));
  }
  Args = Ctx.copyArray<Expr *>(Out);
  return Valid;
}

const PackDecl *Sema::sizedPack(const SizeofPackExpr *E) {
  // Not lookup(): inside an expansion of the pack its name is an element.
  const PackDecl *Pack = findPack(E->getName());
  // In a lambda that captured one element of it.
  if (const ClosureInfo *C = Pack ? nullptr : currentClosure())
    for (const auto &[Expanded, Index] : C->Expanding)
      if (Expanded->getName() == E->getName())
        Pack = Expanded;
  if (!Pack)
    error(E->getNameLoc(),
          "'" + E->getName() + "' is not a parameter pack; 'sizeof...' says "
          "how many elements a pack has");
  return Pack;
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
  Sizes.append(packSizesOf(T->getOuterClass()));
  return Sizes;
}

PackSizes Sema::packSizesOf(const RecordDecl *R) {
  const RecordDecl *Made = R ? R->getInstantiation() : nullptr;
  return Made ? packSizes(Made->getPatternTemplate(), Made->getPatternArgs())
              : PackSizes();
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
                  llvm::ArrayRef<TemplateArg> Args, llvm::SMLoc Loc,
                  const RecordDecl *Class = nullptr)
      : S(S), Switch(S), Names(S.CurScope) {
    Switch.keepQuestion();
    S.CurModule = const_cast<ModuleDecl *>(Module);
    S.CurFile = File;
    S.Body = &Own;
    S.InInstantiation = true;
    S.AroundPiece = &Names;
    // A template declared inside Class sees what that has.
    S.bindOuterClass(Class);
    S.bindTemplateParams(Params, Args, Loc);
    ++S.ConstraintDepth;
  }
  ~ConstraintScope() { --S.ConstraintDepth; }

private:
  Sema &S;
  ContextSwitch Switch;
  Scope Names;
  CodeRecord Own;
};

void Sema::reportInstantiationDepth(const TemplateDecl *T, llvm::SMLoc Loc) {
  error(Loc, "instantiating '" + T->getName() + "' here is more than " +
                 llvm::Twine(MaxInstantiationDepth) +
                 " instantiations deep; a template probably leads to "
                 "itself with new arguments each time");
}

bool Sema::enterInstantiation(const TemplateDecl *T, const Decl *D,
                              llvm::SMLoc Loc) {
  if (InstantiationDepth >= MaxInstantiationDepth) {
    reportInstantiationDepth(T, Loc);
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

/// An integer, bool, char or enum: TemplateArg keeps the number itself.
static bool isNumberArg(QualType Ty) {
  return Ty->isInteger() || Ty->isBool() || Ty->isChar() || Ty->isEnum();
}

bool Sema::isValueParamType(QualType Ty, std::string &Why) {
  // Two arguments are the same if their values are, member by member, so
  // the members have to be what a value of the type is ([temp.param]/7).
  if (isNumberArg(Ty) || Ty->isFloating() || Ty->isPointer() ||
      Ty->isNullPtr() || hasPlaceholder(Ty))
    return true;
  if (Ty->isReference()) {
    Why = "a reference";
    return false;
  }
  if (!Ty->isRecord()) {
    Why = "no type of an object";
    return false;
  }
  const RecordDecl *R = Ty->getRecordDecl();
  completeClass(R);
  if (!R->isValid())
    return false;
  if (R->isPolymorphic() || R->needsDestruction()) {
    Why = R->isPolymorphic() ? "a class with virtual functions"
                             : "a class with a destructor to run";
    return false;
  }
  for (const FieldDecl *F : R->getFields()) {
    QualType FT = F->getType();
    if (!FT)
      return false;
    if (F->isVirtualBase()) {
      Why = "a class with a virtual base";
      return false;
    }
    std::string Name = F->isBase() ? "its base '" + toString(FT) + "'"
                                   : "its member '" + F->getName().str() + "'";
    if (F->isArray())
      FT = FT->getElementType();
    else if (F->getAccess() != AccessSpecifier::Public && !F->isBase())
      Why = "a class whose values cannot be compared from outside: " + Name +
            " is not public";
    else if (F->isMutable())
      Why = "a class whose values can change: " + Name + " is 'mutable'";
    std::string Inner;
    if (Why.empty() && !isValueParamType(FT.withoutConst(), Inner)) {
      if (Inner.empty())
        return false;
      Why = "a class, and " + Name + " is " + Inner;
    }
    if (!Why.empty())
      return false;
  }
  return true;
}

bool Sema::checkValueParamType(const TemplateParam &P, QualType Ty,
                               llvm::SMRange Range) {
  std::string Why;
  if (isValueParamType(Ty, Why))
    return true;
  if (!Why.empty())
    error(Range.Start,
          "a template parameter cannot be a value of type '" + toString(Ty) +
              "': that is " + Why +
              (Ty->isReference() ? "; use a pointer, and '&x' as the argument"
                                 : ""),
          Range);
  return false;
}

QualType Sema::valueParamType(const TemplateParam &P, const Decl *Owner,
                              llvm::ArrayRef<TemplateArg> Earlier) {
  if (const auto *Builtin = dyn_cast<BuiltinTypeRepr>(P.ValueType))
    if (QualType Ty = Ctx.getBuiltinType(Builtin->getBuiltinKind());
        isNumberArg(Ty))
      return Ty;
  const auto *T = dyn_cast<TemplateDecl>(Owner);
  // In a member of a class made from a template it can be a type of that
  // class, which is another one in the next such class.
  const RecordDecl *Outer = T ? T->getOuterClass() : nullptr;
  if (P.TypeNamesParam || (Outer && Outer->isInstantiated())) {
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
    ConstraintScope In(*this, Owner->getModule(),
                       T ? T->getFile() : cast<ConceptDecl>(Owner)->getFile(),
                       Named, Values, Owner->getNameLoc(), Outer);
    Trap = nullptr;
    QualType Ty = resolveType(P.ValueType, /*AllowAuto=*/true);
    return Ty ? Ty.withoutConst() : Ty;
  }
  if (auto It = ValueParamTypes.find(&P); It != ValueParamTypes.end())
    return It->second;
  // In case it leads back here: "template<Tag<A> V>" with A = V's type.
  ValueParamTypes[&P] = {};
  QualType Ty;
  {
    // In the module, the file and the class the template is written in,
    // whoever asks.
    ConstraintScope In(*this, Owner->getModule(),
                       T ? T->getFile() : cast<ConceptDecl>(Owner)->getFile(),
                       {}, {}, Owner->getNameLoc());
    CurRecord = Outer;
    Trap = nullptr;
    InInstantiation = false;
    Ty = resolveType(P.ValueType, /*AllowAuto=*/true).withoutConst();
  }
  // What a class is made of is looked at when the classes are known
  // (checkModule), or for the first argument.
  if (Ty && !Ty->isRecord() &&
      !checkValueParamType(P, Ty, P.ValueType->getRange()))
    Ty = {};
  // The values are needed to tell the arguments apart and to print them.
  if (Ty && Ty->isEnum())
    completeEnum(const_cast<EnumDecl *>(Ty->getEnumDecl()));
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
    // "vector<decltype(s)::type>": the parser cannot tell a member type
    // from a member value there; a type parameter says which it is.
    if (Value && !Param.ValueType)
      if (const auto *Member = dyn_cast<EnumeratorExpr>(Value->getValue());
          Member && !Member->hasTemplateArgs() &&
          isa<DecltypeTypeRepr>(Member->getTypeRepr())) {
        Repr = Ctx.create<NamedTypeRepr>(
            Member->getName(), /*IsConst=*/false, Repr->getRange(),
            llvm::StringRef(), llvm::ArrayRef<TypeRepr *>(),
            /*HasTemplateArgs=*/false, Member->getTypeRepr());
        Value = nullptr;
      }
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
      else if (Param.ValueType &&
               !checkValueParamType(Param, ParamTy, Repr->getRange()))
        ; // "template<typename T, T V>" with T = std::string
      else if (!Value || !Param.ValueType)
        error(Repr->getRange().Start,
              "template parameter '" + Param.Name + "' of '" + Head.Name +
                  "' is a " +
                  (Value ? llvm::Twine("type, but a value was given")
                         : (hasPlaceholder(ParamTy)
                                ? std::string("value")
                                : "value of type '" + toString(ParamTy) + "'") +
                               ", but a type was given"),
              Repr->getRange());
      else
        Arg = checkValueArg(Value->getValue(), ParamTy);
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
  ConstraintScope In(*this, Head.Owner->getModule(),
                     T ? T->getFile()
                       : cast<ConceptDecl>(Head.Owner)->getFile(),
                     Head.Params.take_front(I), Args, Range.Start,
                     T ? T->getOuterClass() : nullptr);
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

/// The name of something made from a template, with its arguments.
static std::string instanceName(const Decl *D) {
  if (const auto *R = dyn_cast<RecordDecl>(D))
    return R->getQualifiedName();
  std::string Name;
  if (const RecordDecl *Parent = cast<FunctionDecl>(D)->getParent())
    Name = Parent->getQualifiedName() + "::";
  Name += D->getName().str() + "<";
  // The arguments without the length kept in front of a pack.
  bool First = true;
  for (llvm::ArrayRef<TemplateArg> ForParam :
       argsByParam(D->getTemplate()->getParams(), D->getTemplateArgs()))
    for (const TemplateArg &Arg : ForParam) {
      Name += (First ? "" : ", ") + toString(Arg);
      First = false;
    }
  return Name + ">";
}

void Sema::noteInstantiation(const Decl *D, unsigned ErrorsBefore) {
  llvm::SMLoc Loc = Ctx.getInstantiationLoc(D);
  if (Diags.getNumErrors() == ErrorsBefore || !Loc.isValid())
    return;
  // The error has been reported, whatever the code that asked does with
  // its own (Trap, Held): this goes with it.
  Diags.noteStep(Loc, "in the instantiation of '" + instanceName(D) +
                          "' requested here");
}

/// What a pointer in the value of a template argument may not point to:
/// two of them would be the same or not by chance ([temp.arg.nontype]/3).
static const char *findUnstableAddress(const ConstValue *V) {
  if (V->TheKind == ConstValue::String)
    return "a string literal";
  if ((V->TheKind == ConstValue::Object && V->Members[0]->Symbol.empty()) ||
      (V->TheKind == ConstValue::Address && V->Temporary))
    return "an object without a name";
  for (const ConstValue *M : V->Members)
    if (const char *Found = findUnstableAddress(M))
      return Found;
  return nullptr;
}

TemplateArg Sema::checkValueArg(Expr *E, QualType ParamTy) {
  // Written in the body being checked, the expression can name the
  // constexpr variables there. Anywhere else - the type of a parameter,
  // of a member - it has a record of its own.
  CodeRecord Own;
  llvm::SaveAndRestore<CodeRecord *> In(Body, Body ? Body : &Own);
  llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly, CompileTimeOnly + 1);
  TypedChecker C(*this, typedBody());
  Operand O = C.check(E);
  // "template<auto V>": the argument says which type.
  if (O && hasPlaceholder(ParamTy)) {
    O = C.settle(O, QualType());
    if (!O)
      return {};
    QualType Auto, Given = O.type().withoutConst();
    ParamTy = deducePlaceholder(ParamTy, Given, Auto);
    if (!ParamTy) {
      error(E->getLoc(),
            "the template parameter is a pointer, and this argument is of "
            "type '" +
                toString(Given) + "'",
            E->getRange());
      return {};
    }
    std::string Why;
    if (!isValueParamType(ParamTy, Why)) {
      if (!Why.empty())
        error(E->getLoc(),
              "a template argument cannot be a value of type '" +
                  toString(ParamTy) + "': that is " + Why,
              E->getRange());
      return {};
    }
  }
  hir::Expr *Value = C.finish(
      O ? C.initialize(O, ParamTy, ConversionSite::Argument) : nullptr);
  if (!Value)
    return {};
  if (isNumberArg(ParamTy)) {
    std::optional<llvm::APSInt> V =
        requireConstant(Value, "a template argument");
    return V ? TemplateArg::value(ParamTy, V->getZExtValue()) : TemplateArg();
  }
  const ConstValue *V = constantValue(Value, ParamTy);
  if (!V && !reportUnknown(evaluate(Value)))
    V = runConstant(Value, ParamTy, "a template argument");
  if (!V) {
    markBroken();
    return {};
  }
  if (const char *What = findUnstableAddress(V)) {
    error(E->getLoc(),
          llvm::Twine("a template argument cannot hold the address of ") +
              What +
              ": whether two of them are the same would be chance; "
              "use a variable, or a class that holds the characters",
          E->getRange());
    return {};
  }
  return TemplateArg::value(ParamTy, Ctx.getTemplateValue(ParamTy, V));
}

QualType Sema::instantiateClass(const TemplateDecl *T,
                                llvm::ArrayRef<TemplateArg> Args,
                                llvm::SMLoc Loc) {
  if (needsNewStack()) {
    QualType Result;
    onNewStack([&] { Result = instantiateClass(T, Args, Loc); });
    return Result;
  }
  RecordDecl *R = nullptr;
  auto Find = [&] {
    for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T))
      if (llvm::ArrayRef<TemplateArg>(I.Args) == Args)
        R = cast<RecordDecl>(I.D);
  };
  Find();
  if (const RecordDecl *Class = T->getOuterClass(); !R && Class) {
    askMemberSpecializations(Class, T->getName());
    Find();
  } else if (!R && !Declared) {
    askSpecializations(T->getName());
    Find();
  }
  // What the check of the constraint looks up belongs to the class that
  // is named: it is checked once, and every module that names the class
  // depends on how the check came out.
  // One that is named in the middle of a declaration may be about the class
  // being declared, "set<Node>* children;": it is checked later, unless
  // the question is whether naming the class is valid.
  UseSet ConstraintUses;
  bool CheckLater = !Declared && !Trap && T->getModule() &&
                    T->getRequiresClause();
  if (!R && T->getRequiresClause() && !CheckLater) {
    llvm::SaveAndRestore<UseSet *> Uses(CurUses,
                                        Deps ? &ConstraintUses : nullptr);
    if (!checkClassConstraint(T, Args, Loc, /*IsSpecialization=*/false))
      return {};
  }
  // Whoever uses a specialization depends on the module it is written in.
  if (R && R->isSpecialization())
    noteName(R->getModule(), R->getSpecOwner());
  if (!R) {
    const auto *Pattern = cast<RecordDecl>(T->getPattern());
    R = Ctx.create<RecordDecl>(
        T->getName(), Pattern->getNameLoc(), Pattern->getTagKind(),
        llvm::ArrayRef<FieldDecl *>(), llvm::ArrayRef<FunctionDecl *>(),
        llvm::ArrayRef<FunctionDecl *>(), nullptr, Pattern->getRange());
    R->setAttributes(Pattern->getAttributes());
    if (Pattern->isVariableTemplate())
      R->setVariableTemplate();
    R->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
    // One declared inside a class is a member of it.
    R->setParentClass(T->getOuterClass());
    R->setAccess(T->getAccess());
    R->setModule(T->getModule());
    R->setExported(T->isExported());
    R->setType(Ctx.createRecordType(R));
    R->setPending(&Ctx.Pending);
    InstantiationDepths[R] = InstantiationDepth + 1;
    Ctx.addInstantiation(T, Args, R, Loc);
    if (Deps)
      Deps->ofNaming(R).addAll(ConstraintUses);
    if (CheckLater)
      EarlyConstraints.push_back({R, Loc});
  } else if (!R->isMade() && !Trap) {
    // The one that leads to making it is the last before that.
    Ctx.setInstantiationLoc(R, Loc);
  }
  if (CurUses)
    CurUses->addNamed(R);
  return R->getType();
}

bool Sema::fillClass(RecordDecl *R) {
  if (const RecordDecl *Written = R->getWrittenAs()) {
    R->setPending(nullptr);
    cloneMembers(R, Written, Ctx, packSizesOf(R), &Ctx.Pending);
    return true;
  }
  const TemplateDecl *T = R->getTemplate();
  llvm::ArrayRef<TemplateArg> Args = R->getTemplateArgs();
  llvm::SMLoc Loc = Ctx.getInstantiationLoc(R);
  if (InstantiationDepths.lookup(R) > MaxInstantiationDepth) {
    reportInstantiationDepth(T, Loc);
    return false;
  }
  // It is made from the partial specialization that fits the arguments
  // best, if any does, or from the template. Which one belongs to the
  // class: every module that uses it depends on that.
  llvm::SaveAndRestore<UseSet *> Uses(CurUses, Deps ? &Deps->of(R) : nullptr);
  const TemplateDecl *Partial = nullptr;
  llvm::SmallVector<TemplateArg, 4> PartialArgs;
  if (!Ctx.getPartialSpecializations(T).empty() &&
      !choosePartialSpecialization(T, Args, Loc, Partial, PartialArgs))
    return false;
  const TemplateDecl *From = Partial ? Partial : T;
  const auto *Pattern = cast<RecordDecl>(From->getPattern());
  if (!Pattern->isDefined()) {
    error(Loc, "'" + toString(R->getType()) + "' cannot be used: '" +
                   T->getName() +
                   "' is declared without a definition, and there is no "
                   "specialization for these arguments");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return false;
  }
  if (Partial)
    noteName(Partial->getModule(), Pattern->getSpecOwner());
  R->setPending(nullptr);
  if (Partial)
    R->setPartialSpecialization(Partial,
                                Ctx.copyArray<TemplateArg>(PartialArgs));
  // The code of the class means what it means where it is written.
  R->setModule(From->getModule());
  R->setPlace(Pattern->getNameLoc(), Pattern->getRange());
  cloneMembers(R, Pattern, Ctx,
               packSizes(From, Partial ? llvm::ArrayRef(PartialArgs) : Args),
               &Ctx.Pending);
  return true;
}

void Sema::makeClass(RecordDecl *R) {
  // Choosing what it is made from may ask about the class itself.
  if (!BeingMade.insert(R).second)
    return;
  if (needsNewStack()) {
    BeingMade.erase(R);
    onNewStack([&] { makeClass(R); });
    return;
  }
  bool Filled = fillClass(R);
  BeingMade.erase(R);
  if (!Filled) {
    // Where the question is only whether something is valid, whoever asks
    // for the class next asks again.
    if (Trap)
      return;
    R->setPending(nullptr);
    R->setDeclarationOnly();
    R->setInvalid();
    return;
  }
  Ctx.addMadeClass(R);
  TranslationUnit *File =
      R->getInstantiation()->getPatternTemplate()->getFile();
  declareMemberEnums(R, File);
  unsigned ErrorsBefore = Diags.getNumErrors();
  // An anonymous union inside it first: a member of the class is an object
  // of it.
  forEachClassInside(R, [&](RecordDecl *C) {
    if (C->isSpecialization())
      askSpecialization(C);
    InstantiationScope Scope(*this, C);
    ask(C, Property::FriendClasses, [&] { resolveFriendClasses(C); });
    for (EnumDecl *E : C->getEnums())
      ask(E, Property::Type, [&] { resolveUnderlyingType(E); });
    checkRecordFields(C);
    ask(C, Property::Usings, [&] { resolveUsings(C); });
    declareMemberTemplates(C, File);
  });
  noteInstantiation(R->getInstantiation(), ErrorsBefore);
  if (!Declared) {
    EarlyClasses.push_back(R);
    return;
  }
  forEachClassInside(R, [&](RecordDecl *C) { completeClass(C); });
  finishClass(R);
}

bool Sema::matchPartialSpecialization(const TemplateDecl *PS,
                                      llvm::ArrayRef<TemplateArg> Given,
                                      llvm::SmallVectorImpl<TemplateArg> &Own) {
  llvm::ArrayRef<TemplateArg> Args = Given;
  // As for a call of a function template: what the parameters stand for
  // is worked out from the arguments, and put into what is written after
  // the name. It is for the arguments if that gives them back exactly.
  llvm::ArrayRef<TypeRepr *> Written =
      cast<RecordDecl>(PS->getPattern())->getSpecArgs();
  const auto *Tail = Written.empty()
                         ? nullptr
                         : dyn_cast<PackExpansionTypeRepr>(Written.back());
  size_t Head = Written.size() - (Tail ? 1 : 0);
  if (Args.size() < Head)
    return false;
  // Those left out are the default arguments of the template, which are
  // filled in below.
  if (!Tail && !PS->getPrimary()->getParams().back().IsPack)
    Args = Args.take_front(Head);
  else if (!Tail && Args.size() != Head)
    return false;
  size_t N = PS->getParams().size();
  bool HasPack = llvm::any_of(PS->getParams(), [](const TemplateParam &P) {
    return P.IsPack;
  });
  llvm::SmallVector<TemplateArg, 4> Deduced(N);
  PackDeduction Whole;
  unsigned Conflict;
  TemplateArg Other;
  llvm::SaveAndRestore<bool> Unchecked(AnyAccess, true);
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
    ConstraintScope In(*this, PS->getModule(), PS->getFile(), PS->getParams(),
                       Own, PS->getNameLoc(), PS->getOuterClass());
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    AnyAccess = true;
    llvm::SMRange Range(PS->getNameLoc(), PS->getNameLoc());
    if (!resolveTemplateArgs(PS->getPrimary(), Written, Range, Substituted))
      return false;
  }
  return !Quiet.Errors && llvm::ArrayRef<TemplateArg>(Substituted) == Given;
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
    int C = comparePartialSpecialization(A, B);
    if (C == 0 && isPartialAtLeastAsSpecialized(A, B) &&
        isPartialAtLeastAsSpecialized(B, A))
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
  if (!Named)
    return;
  // "typename T::Kind" says nothing about T. "Shapes::Box<T>" does; that it
  // is not "typename T::template Box<U>" is checked by whoever deduces.
  if (Named->getOuter() && !Named->hasTemplateArgs())
    return;
  if (!Named->getOuter())
    Type(Named);
  forEachNameInList(Named->getTemplateArgs(), Type, Value, Everywhere);
}

bool Sema::checkSpecializedName(const ModuleDecl *Mod, const TemplateDecl *T,
                                llvm::SMRange Range) {
  if (Mod != CurModule || Mod->declares(T))
    return true;
  std::string Whole =
      (T->getModule()->getNamespace() + "::" + T->getName()).str();
  error(Range.Start,
        "'" + T->getName() +
            "' is a template of another module, which a "
            "using-declaration brought in; write '" +
            Whole + "' to specialize it",
        Range);
  return false;
}

const TemplateDecl *Sema::findSpecialized(const Decl *Spec,
                                          llvm::StringRef Qualifier,
                                          const RecordDecl *Class) {
  llvm::StringRef Name = Spec->getName();
  llvm::SMRange NameRange(Spec->getNameLoc(), Spec->getNameLoc());
  const ModuleDecl *Mod = CurModule;
  const TemplateDecl *T;
  if (Class) {
    T = Class->findNestedTemplate(Name);
  } else {
    if (!Qualifier.empty()) {
      if (!findModule(Qualifier, NameRange, Mod))
        return nullptr;
      noteName(Mod, Name);
    }
    T = llvm::dyn_cast_if_present<TemplateDecl>(Mod->Names.lookup(Name));
  }
  if (!T || !T->isClassTemplate()) {
    error(Spec->getNameLoc(),
          "'" + Name + "' is not a class template" +
              (Class ? " of '" + Class->getName().str() + "'" : "") +
              ", so there is nothing to specialize");
    return nullptr;
  }
  if (!Class && (!checkExported(Mod, T, Name, NameRange) ||
                 !checkSpecializedName(Mod, T, NameRange)))
    return nullptr;
  return T;
}

/// The name of its module that the code of R is filed under for incremental
/// builds: of the class it is declared in, or of what lets that one be
/// written in its module.
static llvm::StringRef filedUnder(const RecordDecl *R) {
  R = R->getOutermostClass();
  return R->isSpecialization() ? R->getSpecOwner() : R->getName();
}

void Sema::declarePartialSpecialization(TemplateDecl *PS) {
  auto *Pattern = cast<RecordDecl>(PS->getPattern());
  llvm::SMRange NameRange(PS->getNameLoc(), PS->getNameLoc());
  const RecordDecl *Class = PS->getOuterClass();
  const TemplateDecl *T =
      findSpecialized(PS, Pattern->getSpecQualifier(), Class);
  if (!T)
    return;
  checkSameTag(Pattern, T);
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
  // "K<A>" for "template<typename A, typename B = int32_t> struct K".
  size_t Needed = Fixed;
  while (Needed != 0 && Params[Needed - 1].Default)
    --Needed;
  if (Tail ? !PrimaryPack || Head < Fixed
           : Head < Needed || (!PrimaryPack && Head > Fixed)) {
    error(PS->getNameLoc(),
          "'" + Written + "' has " + llvm::Twine(Args.size()) +
              " template argument" + (Args.size() == 1 ? "" : "s") + ", but '" +
              T->getName() + "' takes " +
              (PrimaryPack || Needed != Fixed ? "at least " : "") +
              llvm::Twine(Needed),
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
  // "template<typename T, T N>": what N is says what T is.
  for (const TemplateParam &P : PS->getParams())
    if (P.TypeNamesParam && Seen.contains(P.Name))
      forEachNameIn(
          P.ValueType,
          [&](const NamedTypeRepr *N) { Seen.insert(N->getName()); },
          [&](llvm::StringRef Name) { Seen.insert(Name); });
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
  if (Class)
    Owner = filedUnder(Class);
  else if (T->getModule() == CurModule)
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
              (!N->getQualifier().empty() && !isOwnQualifier(N->getQualifier())))
            return;
          const Decl *D = CurModule->Names.lookup(N->getName());
          const auto *Class = llvm::dyn_cast_if_present<TemplateDecl>(D);
          if (!D || !CurModule->declares(D))
            return;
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

  PS->setPrimary(T);
  // Two for the same arguments, with the same constraint.
  for (const TemplateDecl *Other : Ctx.getPartialSpecializations(T)) {
    if (!isPartialAtLeastAsSpecialized(PS, Other) ||
        !isPartialAtLeastAsSpecialized(Other, PS) ||
        !sameConstraint(PS, Other))
      continue;
    error(PS->getNameLoc(), "'" + Written + "' is partially specialized twice",
          NameRange);
    note(Other->getNameLoc(), "the other partial specialization is here");
    return;
  }

  // Nobody can have used the template for arguments it is for: those are
  // made of this module's classes, or the template is this module's, and
  // the partial specializations come before anything else in it.
  PS->setExported(T->isExported());
  Pattern->setSpecOwner(Owner);
  Ctx.addPartialSpecialization(T, PS);
  // One declared inside a class is part of what the class is.
  if (!Class)
    CurModule->PartialSpecializations.push_back(PS);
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

void Sema::checkSameTag(const RecordDecl *R, const TemplateDecl *T) {
  if (R->isUnion() == cast<RecordDecl>(T->getPattern())->isUnion())
    return;
  error(R->getNameLoc(), "'" + T->getName() + "' is a " +
                             (R->isUnion() ? "class" : "union") +
                             ", and a specialization of it is one too, not a " +
                             (R->isUnion() ? "union" : "class"));
  note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
}

void Sema::declareSpecialization(RecordDecl *R) {
  llvm::SMRange NameRange(R->getNameLoc(), R->getNameLoc());
  const RecordDecl *Class = R->getParentClass();
  const TemplateDecl *T = findSpecialized(R, R->getSpecQualifier(), Class);
  if (!T)
    return;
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
  checkSameTag(R, T);
  llvm::SmallVector<TemplateArg, 2> Args;
  {
    llvm::SaveAndRestore<bool> Unchecked(AnyAccess, true);
    if (!resolveTemplateArgs(T, R->getSpecArgs(), NameRange, Args))
      return;
  }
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
  if (Class)
    Owner = filedUnder(Class);
  else if (T->getModule() == CurModule)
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
  // A specialization is for arguments the template accepts, which may
  // depend on the class being declared.
  if (T->getRequiresClause() && Declared)
    checkClassConstraint(T, R->getTemplateArgs(), R->getNameLoc(),
                         /*IsSpecialization=*/true);
  else if (T->getRequiresClause())
    EarlyConstraints.push_back({R, R->getNameLoc()});
  if (!Class)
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
    if (N->isMade())
      forEachClassInside(N, Fn);
  Fn(R);
}

FunctionDecl *Sema::instantiateFunction(const TemplateDecl *T,
                                        llvm::ArrayRef<TemplateArg> Args,
                                        llvm::SMLoc Loc) {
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
    F = cast<FunctionDecl>(cloneSignature(Pattern, Ctx, packSizes(T, Args)));
    F->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
    F->setModule(T->getModule());
    F->setExported(T->isExported());
    F->setParent(Outer);
    // A pointer can be to it (closureConversionTo).
    if (Outer && Outer->isClosure() && Outer->getFields().empty() &&
        !F->isExplicitObject())
      F->setStatic();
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
  for (size_t I = 0; I != Ctx.getMadeClasses().size(); ++I)
    forEachClassInside(Ctx.getMadeClasses()[I],
                       [&](RecordDecl *C) { askDefaultMemberInits(C); });
}

void Sema::checkInstantiatedBody(FunctionDecl *F) {
  ask(F, Property::Body, [&] { workOutInstantiatedBody(F); });
}

void Sema::needInstantiatedBody(FunctionDecl *F) {
  unsigned ErrorsBefore = Diags.getNumErrors();
  checkInstantiatedBody(F);
  if (Diags.getNumErrors() != ErrorsBefore && Ctx.getFirstUse(F).Loc.isValid())
    return noteUses(F);
  noteInstantiation(F->getTemplate() ? static_cast<const Decl *>(F)
                                     : F->getParent(),
                    ErrorsBefore);
}

void Sema::workOutInstantiatedBody(FunctionDecl *F) {
  // An instance's code is made by the module that uses it, also when it
  // is first used inside a body checked only for its return type (one of
  // another module, or of this one asked for by a constraint): that is
  // not passed on (InstantiationScope).
  // A member function is checked with the template arguments of its class.
  const Decl *Instance = F->getTemplate() ? static_cast<const Decl *>(F)
                                          : F->getParent();
  {
    InstantiationScope Scope(*this, Instance, F);
    if (F->getBody() && F->getReturnType())
      checkFunctionBody(F);
  }
}

void Sema::checkUsedInstantiations() {
  checkInstantiatedMemberInits();
  // In the order they were first used, which is the order their errors
  // are best reported in. Checking one body adds the functions it uses.
  while (FunctionDecl *F = Ctx.takeUsedInstantiation()) {
    unsigned ErrorsBefore = Diags.getNumErrors();
    checkInstantiatedBody(F);
    if (Diags.getNumErrors() != ErrorsBefore)
      noteUses(F);
  }
}

//===----------------------------------------------------------------------===//
// Which functions are used
//===----------------------------------------------------------------------===//

/// The class of a member of class type, null for any other member.
static const RecordDecl *getMemberClass(const FieldDecl *F) {
  return RecordDecl::classOf(F);
}

void Sema::markUsed(const FunctionDecl *F) {
  if (!F || Unevaluated)
    return;
  if (F->isClosureConversion())
    return useClosureConversion(const_cast<FunctionDecl *>(F));
  // [basic.start.main]/3: the program runs main once, from the start.
  if (F->isMain()) {
    error(UseLoc, "'main' cannot be used in the program: it is where the "
                  "program starts, and returning from it ends the program; "
                  "move the code into another function and call that");
    return;
  }
  const RecordDecl *R = F->getParent();
  // "template<typename T> T make();": a declaration, for what does not
  // evaluate a call.
  if (F->isInstantiated() && F->getTemplate() && !F->getBody() &&
      !F->isDeleted() && !F->isDefaulted() && !F->isImplicit() &&
      !F->isSynthesized() && !F->getInheritedFrom())
    UsedWithoutBody.insert({F, UseLoc});
  // Whether it is defined is known once its module has been checked.
  if (!F->getDefinition() && !F->isExternC() && !F->isDeleted() &&
      !F->isDefaulted() && !F->isImplicit() && !F->isPure() &&
      !F->isInstantiated() && F->getOwningModule())
    UsedWithoutBody.insert({F->getCanonical(), UseLoc});
  // The compiler writes it, where it is first used.
  if (F->getInheritedFrom()) {
    noteInstance(F->getInheritedFrom());
    checkSynthesizedBody(const_cast<FunctionDecl *>(F));
    return;
  }
  // "~T() = default;" is a function with an empty body, called like any
  // destructor; the members are destroyed after its body.
  if (R && F->isDefaulted() && !F->isDestructor() &&
      !F->isDefaultedComparison()) {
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
  // A function whose body was needed for its return type can have been
  // used first by one that it uses itself.
  llvm::SmallPtrSet<const FunctionDecl *, 8> Said;
  while (F && Said.insert(F).second) {
    ASTContext::FirstUse Use = Ctx.getFirstUse(F);
    if (!Use.Loc.isValid())
      return;
    const RecordDecl *R = F->getParent();
    if (F->getTemplate())
      Diags.noteStep(Use.Loc, "in the instantiation of '" + instanceName(F) +
                                  "' requested here");
    else if (R && (F->isConstructor() || F->isDestructor()))
      Diags.noteStep(Use.Loc,
                     llvm::Twine("the ") +
                         (F->isConstructor() ? "constructor" : "destructor") +
                         " of '" + R->getQualifiedName() + "' is used here");
    else
      Diags.noteStep(Use.Loc,
                     "'" + (R ? R->getQualifiedName() + "::" : std::string()) +
                         F->getName() + "' is used here");
    F = Use.In;
    // Still being checked, it says what led to it when it is done.
    if (F && F->isAsked(Property::Body))
      return;
  }
}

void Sema::markCopyOrMoveUsed(const RecordDecl *R, bool IsMove, bool Computed) {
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
    if (!Unevaluated && !Computed)
      checkImmediateCopy(Ctor, /*Assign=*/false);
    // "T(const T&, int32_t n = 0)": every copy passes the default, at
    // what is copied.
    useDefaultArgs(Ctor, 1, UseLoc);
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
    AroundPiece = CurScope;
    CurRecord = R;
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
  } else if (R && R->getLocal()) {
    whereWritten(R, InOwnScope);
  } else if (R && R->isInstantiated()) {
    // A member of a class made from a template: with the class's.
    inClassOf(R, InOwnScope);
  } else {
    // Looked up where any code of the module sees it, and part of the
    // interface of the class or of the function's name: a call in
    // another module evaluates it.
    ContextSwitch Switch(*this);
    CurModule = const_cast<ModuleDecl *>(R ? R->getModule() : F->getModule());
    CurFile = F->getBodyFile() ? F->getBodyFile() : Switch.outer().CurFile;
    CurUses = Deps ? &Deps->of(R ? static_cast<const Decl *>(R) : F) : nullptr;
    InstantiationDepth = Switch.outer().InstantiationDepth;
    InOwnScope();
  }
}

bool Sema::checkDefaultArg(const FunctionDecl *F, ParamDecl *P,
                           llvm::SMLoc Loc) {
  if (P->getCode())
    return true;
  if (!P->getType())
    return false;
  if (P->isAsked(Property::Value)) {
    reportCycle(P, Property::Value, Loc, {}, F);
    return false;
  }
  ask(P, Property::Value, [&] { workOutDefaultArg(F, P); });
  return P->getCode();
}

bool Sema::rejectDefaultArgName(const Decl *D, llvm::StringRef Name,
                                llvm::SMRange Range) {
  if (!DefaultArgOf)
    return false;
  if (const auto *P = dyn_cast<ParamDecl>(D)) {
    if (!llvm::is_contained(DefaultArgOf->getParams(), P))
      return false;
    error(Range.Start,
          "'" + Name + "' is another parameter of the function; a default "
          "argument is worked out before the parameters have their values, so "
          "it cannot use one",
          Range);
    note(P->getNameLoc(), "it is declared here");
    return true;
  }
  const auto *M = dyn_cast<FieldDecl>(D);
  if (!M || CurFunction || !M->getParent() || M->getParent()->isClosure())
    return false;
  error(Range.Start,
        "'" + Name + "' is a member that each object has; a default argument "
        "has no 'this', so it cannot use one",
        Range);
  note(M->getNameLoc(), "it is declared here");
  return true;
}

void Sema::asDefaultArg(const FunctionDecl *F, const ParamDecl *P,
                        CodeRecord &Record, llvm::function_ref<void()> Check) {
  inDefaultArgScope(F, [&] {
    llvm::SaveAndRestore<CodeRecord *> In(Body, &Record);
    llvm::SaveAndRestore<const FunctionDecl *> Of(DefaultArgOf, F);
    Scope Params(CurScope);
    for (ParamDecl *Earlier : F->getParams()) {
      if (Earlier == P)
        break;
      if (!Earlier->getName().empty() && Earlier->getPackIndex() < 0)
        CurScope->Names[Earlier->getName()] = Earlier;
    }
    Check();
  });
}

void Sema::workOutDefaultArg(const FunctionDecl *F, ParamDecl *P) {
  CodeRecord Record;
  bool Valid = false;
  bool PerUse = false;
  asDefaultArg(F, P, Record, [&] {
    // Its immediate invocations are computed where it is used (CWG2631):
    // here only whether there are any is found out.
    DeferScope Defer(*this);
    Valid = buildTypedDefault(P, P->getDefaultArg(), P->getType()) &&
            !Record.typed().Broken;
    PerUse = Defer.found();
  });
  if (PerUse)
    P->setComputedPerUse();
  if (Valid) {
    Ctx.keep(Record.share());
    P->setCode(&Record.typed());
  }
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
    useDefaultArgs(Ctor, 0, Loc);
    return;
  }
  // Without a constructor, the members get their default values, and
  // are made, as the constructor the compiler would write in C++ does:
  // where that is, the class. The elements of a std::array are made where
  // the array is, as those of a C array.
  bool Elements = R->getArrayStorage();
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
  // [expr.const]/17.2: what the members cannot compute makes the
  // constructor the compiler writes immediate, and the object a constant.
  // Run before Blame, which says where the object is made.
  llvm::scope_exit Whole([&] {
    if (AtClass)
      computeWholeObject(R, nullptr, Before, MadeAt);
  });
  // Left out of "T{...}", it is made as from "{}": its default values are
  // part of that initialization, at its '}' (Loc).
  if (!Unevaluated)
    useMemberDefaults(R, FromList ? Loc : R->getNameLoc(),
                      /*Fresh=*/!FromList, nullptr);
  if (AtClass) {
    CurrentSite = {R->getNameLoc(), nullptr, R, &typedBody()};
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
  // not be remembered as done. Each element of an array is destroyed.
  T = getBaseElementType(T);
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
                                   llvm::ArrayRef<Expr *> Args, bool AllowAuto,
                                   const Expr *Site, bool CopyInit) {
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
  // Each time "Box{3}" is looked at it is the same type.
  if (Site)
    Ty = Body->madeFor(Site, PackIndices);
  if (!Ty) {
    Ty = deduceClassTemplate(Template, Args, Written, CopyInit);
    if (Site && Ty)
      Body->setMadeFor(Site, PackIndices, Ty);
  }
  const auto *Named = dyn_cast<NamedTypeRepr>(Written);
  return Ty && Named && Named->isConst() ? Ty.withConst() : Ty;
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
        (Ty || !Param->TypeNamesParam) && !fitsValueParam(Ty, Arg.Ty))
      continue;
    if (!Record(Param - T->getParams().begin(), Arg))
      return false;
    // "template<typename T, T N> f(W<N>)": the value says what T is
    // ([temp.deduct.type]/13).
    if (Param->TypeNamesParam &&
        !deduceTemplateArgs(T, Param->ValueType, Arg.Ty, Deduced, Conflict,
                            Other))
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

static bool mentionsParam(const TypeRepr *R, const TemplateDecl *T,
                          llvm::function_ref<bool(size_t)> Open);
static bool inParam(const NamedTypeRepr *R, const TemplateDecl *T);

bool Sema::fitsValueParam(QualType ParamTy, QualType Ty) {
  if (!ParamTy || !hasPlaceholder(ParamTy))
    return ParamTy == Ty;
  QualType Auto;
  return deducePlaceholder(ParamTy, Ty, Auto) == Ty;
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
  // have a member type that is the argument's type. "Shapes::Box<T>" does,
  // if Shapes is known.
  if (!Named ||
      (Named->getOuter() && (!Named->hasTemplateArgs() || inParam(Named, T))))
    return true;
  // "const T" matched against "const int32_t" gives T = int32_t. No
  // reference is a "const T", nor is a function.
  if (Named->isConst()) {
    if (A->isReference() || A->isFunction())
      return true;
    A = A.withoutConst();
  }

  if (Named->hasTemplateArgs()) {
    // "Vec<T>" where Vec is an alias template: what it stands for.
    if (const TypeRepr *Expanded = expandAliasRepr(Named, T))
      return deduceTemplateArgs(T, Expanded, A, Deduced, Conflict, Other,
                                Whole);
    // "vector<T>" matched against "vector<int32_t>", or against a class
    // derived from one, as in C++ ([temp.deduct.call]/4.3): the base of
    // that template, if there is one; more than one say nothing.
    const RecordDecl *R = A->isRecord() ? A->getRecordDecl() : nullptr;
    if (R && !isInstanceOf(R, Named, T)) {
      llvm::SmallVector<const RecordDecl *, 2> Found;
      llvm::SmallVector<const RecordDecl *, 4> Work{R};
      while (!Work.empty()) {
        const RecordDecl *C = Work.pop_back_val();
        for (const FieldDecl *Base : C->getBaseFields()) {
          if (!Base->getType()->isRecord())
            continue;
          const RecordDecl *B = Base->getType()->getRecordDecl();
          if (isInstanceOf(B, Named, T)) {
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
    if (!R || !R->getTemplate() ||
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

/// Whether the class that R, "S::Box<T>", is declared in depends on what the
/// parameters of T stand for.
static bool inParam(const NamedTypeRepr *R, const TemplateDecl *T) {
  return namesParamOf(R->getOuter(), T);
}

bool kern::namesParamOf(const TypeRepr *R, const TemplateDecl *T) {
  return mentionsParam(R, T, [](size_t) { return true; });
}

bool Sema::isForwardingReference(const TemplateDecl *T, const TypeRepr *P) {
  const auto *Ref = dyn_cast<ReferenceTypeRepr>(P);
  if (!Ref || !Ref->isRValue())
    return false;
  const auto *Named = dyn_cast<NamedTypeRepr>(Ref->getReferent());
  if (!Named || Named->isConst() || Named->getOuter() ||
      Named->hasTemplateArgs() || !Named->getQualifier().empty())
    return false;
  // Not one of the class that a guide is for ([temp.deduct.call]/3).
  const TemplateDecl *Class = T->getGuideFor();
  for (const TemplateParam &Param :
       T->getParams().drop_front(Class ? Class->getParams().size() : 0))
    if (Param.Name == Named->getName())
      return !Param.ValueType;
  return false;
}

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
bool Sema::isMadeFrom(const RecordDecl *R, const NamedTypeRepr *Written,
                      const TemplateDecl *Where) {
  if (isInstanceOf(R, Written, Where))
    return true;
  for (const FieldDecl *Base : R->getBaseFields()) {
    QualType B = Base->getType();
    if (B->isRecord() && isMadeFrom(B->getRecordDecl(), Written, Where))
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
      // "f<3>" of "template<char C>": this one does not take it, and
      // another one may. What no template could take is reported below.
      llvm::SmallVector<TemplateArg, 4> Tried;
      DiagTrap Unfit;
      llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Unfit);
      if (!resolveTemplateArgs(T, Written, Call.NameRange, Tried) &&
          Unfit.Errors && !Unfit.Undeclared)
        return Fail(Call.NameLoc, Call.NameRange,
                    "it does not take these template arguments: " +
                        Unfit.First);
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
    ClassPack = packSizesOf(T->getOuterClass()).of(ParamPack->getPacks());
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
    Fail(Call.Loc, Call.Range,
         "the constraint of '" + T->getName().str() +
             "' is not satisfied: " + Why,
         /*NoteDecl=*/true);
    Failure.Reached =
        RefusedAlone ? DeductionFailure::Kind : DeductionFailure::Constraint;
    return false;
  };
  if (Complete && !Quiet)
    return Constrained();
  size_t NumArgs =
      Call.Wanted ? Call.Wanted->getParams().size() : Call.Args.size();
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
  if (!ClassPack.value_or(0) && !Call.NameOnly)
    for (size_t I = 0; I != Params.size(); ++I)
      if (Params[I]->getDefaultArg()) {
        MinNeeded = I;
        break;
      }
  NumArgs += Call.MarkerParams;
  bool Fits = Interior || (Call.NameOnly && !Call.Wanted) ||
              (AtLeast ? NumArgs >= MinNeeded
                       : NumArgs >= MinNeeded && NumArgs <= Needed);
  NumArgs -= Call.MarkerParams;
  if (!Fits) {
    Fail(Call.Loc, Call.Range,
         "'" + T->getName().str() + "' takes " + (AtLeast ? "at least " : "") +
             (!AtLeast && MinNeeded != Needed ? llvm::utostr(MinNeeded) + " to "
                                              : std::string()) +
             llvm::utostr(AtLeast ? MinNeeded : Needed) + " argument" +
             (Needed == 1 ? "" : "s") + ", but " + llvm::utostr(NumArgs) +
             (NumArgs == 1 ? " was" : " were") + " given",
         /*NoteDecl=*/true);
    Failure.Reached = DeductionFailure::Count;
    return false;
  }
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
    return packSizesOf(T->getOuterClass()).of(Pack->getPacks());
  };
  // What the type A, given for the written type P, says about the
  // parameters; false if it cannot be one.
  auto Learn = [&](const TypeRepr *P, QualType A, llvm::SMLoc At,
                   llvm::SMRange Around) {
    const auto *Ref = dyn_cast<ReferenceTypeRepr>(P);
    // "tuple<Ts...>&" against a pair: as in C++, deduction fails, so this
    // template does not take part, unless the class is derived from a
    // tuple. Conversions are not looked for: the parameter's type is not
    // known yet. When what it names was written ("f<int32_t>(x)"), the
    // argument is converted instead.
    auto Open = [&](size_t I) { return !WrittenArg[I]; };
    if (const auto *Named =
            dyn_cast<NamedTypeRepr>(Ref ? Ref->getReferent() : P);
        Named && Named->hasTemplateArgs() && !inParam(Named, T) &&
        mentionsParam(Named, T, Open) && namesClassTemplate(Named, T)) {
      QualType Object = A->isReference() ? A->getReferent() : A;
      if (Object->isRecord() && !isMadeFrom(Object->getRecordDecl(), Named, T))
        return Fail(At, Around,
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
        return Fail(At, Around,
                    "the parameter pack '" + TParams[Q].Name.str() + "' of '" +
                        T->getName().str() + "' is " + List(W.Elements) +
                        " where a parameter pack before "
                        "other parameters expands it, and this argument "
                        "makes it " +
                        List(W.Other));
      if (OnlyWritten)
        return Fail(At, Around,
                    "the parameter pack '" + TParams[Q].Name.str() + "' of '" +
                        T->getName().str() + "' starts with " +
                        List(W.Elements) +
                        " as written, and this argument "
                        "makes it " +
                        List(W.Other));
      return Fail(At, Around,
                  "the parameter pack '" + TParams[Q].Name.str() + "' of '" +
                      T->getName().str() + "' would be " + List(W.Elements) +
                      " for an earlier argument and " + List(W.Other) +
                      " for this one");
    }
    if (!Deduced)
      return Fail(At, Around,
                  "template parameter '" + TParams[Conflict].Name.str() +
                      "' of '" + T->getName().str() + "' would be '" +
                      toString(Args[Conflict]) +
                      "' for an earlier argument and '" + toString(Other) +
                      "' for this one; say which: '" + T->getName().str() +
                      "<...>(...)'");
    return true;
  };
  if (Call.Wanted) {
    const TypeRepr *P = Pattern->getReturnTypeRepr();
    if (P && !Learn(P, Call.Wanted->getReturnType(), Call.Loc, Call.Range))
      return false;
  }
  if (Call.Result) {
    // "operator T&()": the reference says nothing about the type.
    const TypeRepr *P = Pattern->getReturnTypeRepr();
    if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(P))
      P = Ref->getReferent();
    if (!Learn(P, Call.Result, Call.Loc, Call.Range))
      return false;
  }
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
    const Operand &Arg = Call.Wanted ? Operand() : Call.Args[I];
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
    // A number made of literals is an int32_t here.
    QualType A = Call.Wanted                ? Call.Wanted->getParams()[I]
                 : Arg.K == Operand::Number ? Ctx.getInt32Type()
                 : Arg.K == Operand::Functions
                     ? typeOfFunctionFor(T, P, Args, Arg)
                     : Arg.type();
    const auto *Ref = dyn_cast<ReferenceTypeRepr>(P);
    if (Call.Wanted) {
      // The type of a parameter against the type of a parameter
      // ([temp.deduct.type]/10).
      if (isForwardingReference(T, P) && A->isReference() &&
          !A->isRValueReference())
        P = Ref->getReferent();
    } else if (!A) {
      // It says nothing.
    } else if (isForwardingReference(T, P)) {
      // "T&&" with T a parameter of this template takes anything, as in
      // C++: for an object that is still in use T is "X&", and "T&&"
      // then is "X&" as well; for anything else T is "X".
      if (Arg.isLValue()) {
        P = Ref->getReferent();
        A = Ctx.getReferenceType(A);
      } else if (!Arg.isXValue()) {
        A = A.withoutConst();
      }
    } else if (!Ref || Ref->isRValue()) {
      A = A.withoutConst();
    }
    if (A && !Learn(P, A, Arg.loc(), Arg.range()))
      return false;
    if (!InPack)
      continue;
    for (unsigned Q : Expanded) {
      if (E < Packs[Q].size())
        continue;
      if (Fixed[Q])
        return Fail(Arg.loc(), Arg.range(),
                    "the parameter pack '" + TParams[Q].Name.str() + "' of '" +
                        T->getName().str() + "' is " + List(Packs[Q]) +
                        " where a parameter pack before "
                        "other parameters expands it, so this argument is "
                        "one too many for '" +
                        ParamPack->getName().str() + "'");
      if (Args[Q].isNull())
        return Fail(Arg.loc(), Arg.range(),
                    "an element of the parameter pack '" +
                        TParams[Q].Name.str() + "' of '" + T->getName().str() +
                        "' cannot be worked out from this argument");
      Packs[Q].push_back(Args[Q]);
    }
  }
  if (Interior && (!Call.NameOnly || Call.Wanted)) {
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
      if (Ty && Arg.IsValue && fitsValueParam(Ty, Arg.Ty))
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

//===----------------------------------------------------------------------===//
// Which of two function templates is more specialized (spec §8.6)
//===----------------------------------------------------------------------===//

namespace {

/// Matches the types written in one template, P, against those written in
/// another, A: finds what the parameters of P would have to stand for so
/// that P's type becomes A's. The parameters of A stand for themselves,
/// as types nothing else is known about.
///
/// Both are compared as what they say (TemplateShape.h): an alias is what
/// it stands for, a parameter its position. A value other than a
/// parameter on its own is compared by its tokens.
///
/// Ordering: to find out which of two functions is more specialized. What says
/// nothing about a parameter in a call, "typename I<T>::type" or "N + 1",
/// is then no obstacle, provided that something else says what the
/// parameter is ([temp.deduct.partial]/11): ask with isComplete at the end.
class ShapeMatcher {
public:
  ShapeMatcher(ShapeBuilder &Shapes, const TemplateDecl *P, bool Ordering)
      : Shapes(Shapes), P(P), Ordering(Ordering), Bound(P->getParams().size()) {
  }

  bool isComplete() const {
    return llvm::all_of(Needed, [&](unsigned I) {
      return Bound[I] || P->getParams()[I].IsPack;
    });
  }

  bool match(const Shape *Pr, const Shape *Ar, bool IgnoreConst) {
    bool PConst = !IgnoreConst && Pr->Const;
    bool AConst = !IgnoreConst && Ar->Const;
    if (Pr->K == Shape::Param) {
      // "int32_t N" does not stand for a parameter "auto V"; the other way
      // round it does.
      if (Pr->Flag)
        return Ar->isValue() &&
               (Ar->K != Shape::Param ||
                match(Pr->Kids[0], Ar->Kids[0], /*IgnoreConst=*/true)) &&
               bind(Pr->Index, Ar);
      // "const T" against "const X" gives T = X; against a type that is
      // not const it gives nothing.
      if (Ar->isValue() || (PConst && !AConst))
        return false;
      return bind(Pr->Index,
                  AConst && !PConst ? Ar : Shapes.withConst(Ar, false));
    }
    if (Ordering && (Pr->K == Shape::Member || Pr->K == Shape::Decltype ||
                     Pr->K == Shape::Value || Pr->K == Shape::PackIndex)) {
      size_t Before = Needed.size();
      ShapeBuilder::addParams(Pr, Needed);
      if (Needed.size() != Before)
        return Pr->isValue() == Ar->isValue();
    }
    // The type of a parameter "auto V".
    if (Pr->K == Shape::Builtin &&
        Pr->Index == unsigned(BuiltinTypeKind::Auto) && PConst == AConst)
      return true;
    if (Pr->K != Ar->K || PConst != AConst || Pr->Flag != Ar->Flag)
      return false;
    switch (Pr->K) {
    case Shape::Builtin:
      return Pr->Index == Ar->Index;
    case Shape::Value:
    case Shape::Decltype:
      return Pr->Text == Ar->Text;
    case Shape::Pointer:
    case Shape::Reference:
      return match(Pr->Kids[0], Ar->Kids[0], false);
    case Shape::Function:
      return match(Pr->Kids[0], Ar->Kids[0], false) &&
             matchList(llvm::ArrayRef(Pr->Kids).drop_front(),
                       llvm::ArrayRef(Ar->Kids).drop_front());
    case Shape::PackIndex:
      // "Ts...[I]" against "Us...[J]": the pack as a parameter of its own,
      // and the index as a value is.
      return match(Pr->Kids[0], Ar->Kids[0], false) &&
             match(Pr->Kids[1], Ar->Kids[1], false);
    case Shape::Member:
      // "T::Kind" against "U::Kind": the same member of what T and U
      // match as.
      return Pr->Text == Ar->Text &&
             match(Pr->Kids[0], Ar->Kids[0], false) &&
             matchList(llvm::ArrayRef(Pr->Kids).drop_front(),
                       llvm::ArrayRef(Ar->Kids).drop_front());
    case Shape::Named:
    case Shape::Unresolved:
      // "list<Ts...>" against "list<int32_t, Us...>": the pack takes the
      // rest, as at the top.
      return Pr->D == Ar->D && Pr->Text == Ar->Text &&
             matchList(Pr->Kids, Ar->Kids);
    case Shape::PackExpansion:
      return Pr == Ar;
    case Shape::Param:
      break;
    }
    return false;
  }

  /// Forgets what parameter I was found to stand for: a pack stands for
  /// something else in each position.
  void unbind(unsigned I) { Bound[I] = nullptr; }

  /// Lists of template arguments or of parameter types. The last one of
  /// P may be a pack expansion, which takes the rest of A's, one at a
  /// time; A's own expansion only matches it.
  bool matchList(llvm::ArrayRef<const Shape *> PL,
                 llvm::ArrayRef<const Shape *> AL) {
    auto TailOf = [](llvm::ArrayRef<const Shape *> L) -> const Shape * {
      return !L.empty() && L.back()->K == Shape::PackExpansion ? L.back()
                                                               : nullptr;
    };
    const Shape *PTail = TailOf(PL), *ATail = TailOf(AL);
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
    if (AHead < PHead || PTail->Packs.empty())
      return false;
    for (size_t I = 0; I != PHead; ++I)
      if (!match(PL[I], AL[I], false))
        return false;
    auto Unbind = [&] {
      for (unsigned Pack : PTail->Packs)
        unbind(Pack);
    };
    for (size_t I = PHead; I != AHead; ++I) {
      Unbind();
      if (!match(PTail->Kids[0], AL[I], false))
        return false;
    }
    if (ATail) {
      Unbind();
      return match(PTail->Kids[0], ATail->Kids[0], false);
    }
    return true;
  }

private:
  bool bind(unsigned I, const Shape *S) {
    if (!Bound[I]) {
      Bound[I] = S;
      return true;
    }
    return Bound[I] == S;
  }

  ShapeBuilder &Shapes;
  const TemplateDecl *P;
  bool Ordering;
  std::vector<const Shape *> Bound;
  /// The parameters named where nothing is said about them.
  llvm::SmallVector<unsigned, 4> Needed;
};

const Shape *withoutReference(const Shape *S) {
  return S->K == Shape::Reference ? S->Kids[0] : S;
}

} // namespace

bool Sema::ComparedParam::isPack() const {
  return Written && Written->isPack();
}

llvm::SmallVector<Sema::ComparedParam, 4>
Sema::comparedParams(const TemplateDecl *T, const TemplateDecl *Other,
                     size_t Given) {
  const auto *F = cast<FunctionDecl>(T->getPattern());
  auto HasObject = [](const TemplateDecl *Of) {
    const auto *G = cast<FunctionDecl>(Of->getPattern());
    return Of->getOuterClass() && G->isMethod() && !G->isConstructor();
  };
  llvm::SmallVector<ComparedParam, 4> Out;
  // "x + y" can mean "x.operator+(y)" and "operator+(x, y)": the object
  // is then a parameter like the others ([temp.func.order]/3).
  if (HasObject(T) && !HasObject(Other)) {
    Shape Object;
    Object.K = Shape::Reference;
    Object.Flag = F->getRefQualifier() == FunctionDecl::RefQualifier::RValue;
    Object.Kids.push_back(Shapes.withConst(
        Shapes.of(T->getOuterClass()->getType()), F->isConst()));
    Out.push_back({Shapes.intern(std::move(Object)), nullptr});
  }
  // Those that the call has arguments for ([temp.func.order]/3). How many
  // a pack before other parameters takes is not known here.
  llvm::ArrayRef<ParamDecl *> Params = F->getParams();
  if (Params.size() > Given &&
      llvm::none_of(Params.drop_back(),
                    [](const ParamDecl *P) { return P->isPack(); }))
    Params = Params.take_front(Given);
  for (const ParamDecl *P : Params)
    Out.push_back({Shapes.of(P->getTypeRepr(), T), P});
  return Out;
}

bool Sema::isAtLeastAsSpecialized(const TemplateDecl *A, const TemplateDecl *B,
                                  size_t GivenA, size_t GivenB) {
  const auto *AF = cast<FunctionDecl>(A->getPattern());
  const auto *BF = cast<FunctionDecl>(B->getPattern());
  auto AP = comparedParams(A, B, GivenA), BP = comparedParams(B, A, GivenB);
  // A parameter pack takes any number of arguments. A's lists are then
  // of every length from its other parameters up, which B only accepts
  // with a pack of its own that starts no later. Without a pack A's
  // lists have one length, which B accepts with as many parameters, or
  // with a pack for those it has not got.
  // References and const are left out, as they are when a call is
  // matched.
  ShapeMatcher Matcher(Shapes, B, /*Ordering=*/true);
  auto MatchTypes = [&](const Shape *Bt, const Shape *At) {
    return Matcher.match(withoutReference(Bt), withoutReference(At),
                         /*IgnoreConst=*/true);
  };
  auto Match = [&](const ComparedParam &Bp, const ComparedParam &Ap) {
    return MatchTypes(Bp.Type, Ap.Type);
  };
  // Conversion operators are told apart by the type they convert to
  // ([temp.deduct.partial]/3).
  if (AF->isConversion() && BF->isConversion()) {
    return MatchTypes(Shapes.of(BF->getReturnTypeRepr(), B),
                      Shapes.of(AF->getReturnTypeRepr(), A)) &&
           Matcher.isComplete();
  }
  // B's pack stands for something else in each place it is matched.
  auto Unbind = [&](const ComparedParam &Pack) {
    for (size_t K = 0; K != B->getParams().size(); ++K)
      if (B->getParams()[K].IsPack &&
          llvm::is_contained(Pack.Written->getPacks(), B->getParams()[K].Name))
        Matcher.unbind(K);
  };
  auto FirstPack = [](llvm::ArrayRef<ComparedParam> Ps) {
    return size_t(
        llvm::find_if(Ps, [](const ComparedParam &P) { return P.isPack(); }) -
        Ps.begin());
  };
  size_t AK = FirstPack(AP), BK = FirstPack(BP);
  if (AK + 1 < AP.size() || BK + 1 < BP.size()) {
    // A parameter pack before other parameters. For a call: which parameter
    // an argument is for is known up to the first pack, so the parameters to
    // there are compared, as clang does ([temp.deduct.partial]/3). B's pack
    // takes the rest of A's ones; without a pack B takes as many as A has.
    size_t AN = std::min(AK + 1, AP.size()), BN = std::min(BK + 1, BP.size());
    bool BEndsInPack = BK < BP.size();
    size_t BHead = BEndsInPack ? BK : BN;
    if (BEndsInPack ? AN < BHead : AN != BN)
      return false;
    for (size_t I = 0; I != BHead; ++I)
      if (AP[I].isPack() || !Match(BP[I], AP[I]))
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
      auto Names = [&](llvm::ArrayRef<ComparedParam> Ps) {
        return llvm::any_of(Ps, [&](const ComparedParam &P) {
          return P.Written && mentionsParam(P.Written->getTypeRepr(), B,
                                            [&](size_t I) { return I == Q; });
        });
      };
      llvm::ArrayRef<ComparedParam> All = BP;
      if (Names(All.drop_front(BN)) && !Names(All.take_front(BN)))
        return false;
    }
    return Matcher.isComplete();
  }
  bool APack = AK < AP.size(), BPack = BK < BP.size();
  size_t AFixed = AP.size() - APack, BFixed = BP.size() - BPack;
  if (APack ? !BPack || AFixed < BFixed
            : BPack ? AFixed < BFixed : AFixed != BFixed)
    return false;
  for (size_t I = 0; I != AP.size(); ++I) {
    // Position I of B: its own parameter, or one more element of its
    // pack, which stands for a type of its own each time.
    bool InBPack = I >= BFixed;
    if (InBPack)
      Unbind(BP.back());
    if (!Match(BP[InBPack ? BFixed : I], AP[I]))
      return false;
  }
  return Matcher.isComplete();
}

bool Sema::isPartialAtLeastAsSpecialized(const TemplateDecl *A,
                                         const TemplateDecl *B) {
  const TemplateDecl *Primary = B->getPrimary();
  // B's arguments, with B's parameters standing for anything, can be
  // made into A's, with A's standing for types nothing is known about.
  auto ShapesOf = [&](const TemplateDecl *T) {
    llvm::SmallVector<const Shape *, 4> Out;
    for (const TypeRepr *Arg : cast<RecordDecl>(T->getPattern())->getSpecArgs())
      Out.push_back(Shapes.of(Arg, T));
    // Those left out are the default arguments of the template.
    ShapeBuilder::Env Names;
    llvm::ArrayRef<TemplateParam> Params = Primary->getParams();
    for (size_t I = 0; I != Params.size() && !Params[I].IsPack; ++I) {
      if (I == Out.size())
        Out.push_back(Shapes.of(Params[I].Default, Names, Primary->getModule(),
                                Primary->getFile()));
      if (Out[I]->K == Shape::PackExpansion)
        break;
      Names[Params[I].Name].Shapes.push_back(Out[I]);
    }
    return Out;
  };
  ShapeMatcher Matcher(Shapes, B, /*Ordering=*/false);
  return Matcher.matchList(ShapesOf(B), ShapesOf(A));
}

int Sema::comparePartialSpecialization(const TemplateDecl *A,
                                       const TemplateDecl *B) {
  bool AB = isPartialAtLeastAsSpecialized(A, B);
  bool BA = isPartialAtLeastAsSpecialized(B, A);
  return AB == BA ? 0 : AB ? -1 : 1;
}

int Sema::compareSpecialization(const TemplateDecl *A, const TemplateDecl *B,
                                size_t GivenA, size_t GivenB) {
  bool AB = isAtLeastAsSpecialized(A, B, GivenA, GivenB);
  bool BA = isAtLeastAsSpecialized(B, A, GivenB, GivenA);
  if (AB != BA)
    return AB ? -1 : 1;
  if (!AB)
    return 0;
  // The same without references and const. Then "const T&" is more
  // specialized than "T&": the latter also takes what is not const. And
  // "T&" or "const T&" is more specialized than "T&&", which as a
  // forwarding reference takes everything (C++ [temp.deduct.partial]/9).
  auto AP = comparedParams(A, B, GivenA), BP = comparedParams(B, A, GivenB);
  bool ABetter = false, BBetter = false;
  for (size_t I = 0; I != std::min(AP.size(), BP.size()); ++I) {
    const Shape *AR = AP[I].Type, *BR = BP[I].Type;
    if (AR->K != Shape::Reference || BR->K != Shape::Reference)
      continue;
    if (AR->Flag != BR->Flag) {
      (AR->Flag ? BBetter : ABetter) = true;
      continue;
    }
    bool AC = AR->Kids[0]->Const, BC = BR->Kids[0]->Const;
    ABetter |= AC && !BC;
    BBetter |= BC && !AC;
  }
  if (ABetter != BBetter)
    return ABetter ? -1 : 1;
  // "f(T)" before "f(T, Us...)": a pack at the end where the other has no
  // parameter ([temp.deduct.partial]/11).
  const auto *AF = cast<FunctionDecl>(A->getPattern());
  const auto *BF = cast<FunctionDecl>(B->getPattern());
  size_t AN = AF->getParams().size(), BN = BF->getParams().size();
  if (!AF->getParamPack() == !BF->getParamPack())
    return 0;
  return BF->getParamPack() ? (AN < BN ? -1 : 0) : (BN < AN ? 1 : 0);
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
      if (D && !CurModule->declares(D))
        D = nullptr; // of another module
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
         Shapes.of(AP[I].ValueType, A) != Shapes.of(BP[I].ValueType, B)))
      return false;
  // The parameters are their positions, so the same types are the same
  // shapes: "f(T, U)" and "f(U, T)" are two templates.
  llvm::ArrayRef<ParamDecl *> AF = cast<FunctionDecl>(A->getPattern())->getParams();
  llvm::ArrayRef<ParamDecl *> BF = cast<FunctionDecl>(B->getPattern())->getParams();
  if (AF.size() != BF.size())
    return false;
  for (size_t I = 0; I != AF.size(); ++I)
    if (AF[I]->isPack() != BF[I]->isPack() ||
        Shapes.of(AF[I]->getTypeRepr(), A) != Shapes.of(BF[I]->getTypeRepr(), B))
      return false;
  return true;
}

bool Sema::isSameFunctionTemplate(const TemplateDecl *A,
                                  const TemplateDecl *B) {
  llvm::ArrayRef<TemplateParam> AP = A->getParams(), BP = B->getParams();
  if (AP.size() != BP.size())
    return false;
  for (size_t I = 0; I != AP.size(); ++I)
    if (AP[I].IsPack != BP[I].IsPack)
      return false;
  const TypeRepr *AR = cast<FunctionDecl>(A->getPattern())->getReturnTypeRepr();
  const TypeRepr *BR = cast<FunctionDecl>(B->getPattern())->getReturnTypeRepr();
  return haveSameSignature(A, B) &&
         (AR && BR ? Shapes.of(AR, A) == Shapes.of(BR, B) : !AR && !BR) &&
         sameConstraint(A, B);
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
  for (auto &Prev : List) {
    if (!haveSameSignature(Prev, T))
      continue;
    // Templates that require different things are different templates.
    if (!sameConstraint(Prev, T))
      continue;
    bool Twice = cast<FunctionDecl>(Prev->getPattern())->getBody() &&
                 cast<FunctionDecl>(T->getPattern())->getBody();
    error(T->getNameLoc(),
          Twice ? "redefinition of '" + T->getName() +
                      "': there is already a template of this name with the "
                      "same parameters"
                : "'" + T->getName() +
                      "' is declared twice; a template is "
                      "written once, with its definition, and can be used "
                      "before it");
    note(Prev->getNameLoc(), Twice ? "previous definition is here"
                                   : "the other declaration is here");
    if (!cast<FunctionDecl>(Prev->getPattern())->getBody())
      Prev = T;
    return;
  }
  List.push_back(T);
}

FunctionDecl *Sema::deduceConversion(const TemplateDecl *T, const Operand &O) {
  const auto *Pattern = cast<FunctionDecl>(T->getPattern());
  if (!Pattern->takesOneArgument() ||
      (O.K != Operand::Typed && O.K != Operand::Number))
    return nullptr;
  TemplateCall Call;
  Call.NameLoc = Call.Loc = O.loc();
  Call.NameRange = Call.Range = O.range();
  Call.Args = O;
  llvm::SmallVector<TemplateArg, 2> Args;
  DeductionFailure Failure;
  if (!findCallTemplateArgs(T, Call, /*Quiet=*/true, Args, Failure))
    return nullptr;
  return instantiateFunction(T, Args, O.loc());
}

FunctionDecl *Sema::signatureOfGuide(const TemplateDecl *Guide,
                                     llvm::ArrayRef<TemplateArg> Args,
                                     llvm::SMLoc Loc, bool NamesMember) {
  const TemplateDecl *T = Guide->getGuideFor();
  auto Made = [&](const RecordDecl *Class) -> FunctionDecl * {
    auto *F = cast<FunctionDecl>(
        cloneSignature(Guide->getPattern(), Ctx, packSizes(Guide, Args)));
    F->setTemplate(Guide, Ctx.copyArray<TemplateArg>(Args));
    F->setModule(Guide->getModule());
    ConstraintScope In(*this, Guide->getModule(), Guide->getFile(),
                       Guide->getParams(), Args, Loc);
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    if (Class) {
      bindOuterClass(Class);
      CurRecord = Class;
    }
    return resolveSignature(F) && !Quiet.Errors ? F : nullptr;
  };
  if (!NamesMember)
    if (FunctionDecl *F = Made(nullptr))
      return F;
  // "typename A<T>::value_type" is there once the class is.
  llvm::SmallVector<TemplateArg, 4> Own;
  auto ByParam = argsByParam(Guide->getParams(), Args);
  for (size_t I = 0; I != T->getParams().size(); ++I) {
    if (T->getParams()[I].IsPack && I + 1 != T->getParams().size())
      return nullptr;
    llvm::append_range(Own, ByParam[I]);
  }
  QualType Class = instantiateClass(T, Own, Loc);
  return Class ? Made(Class->getRecordDecl()) : nullptr;
}

FunctionDecl *Sema::chooseFunction(const FunctionNames &Names,
                                   const FunctionType *Wanted, llvm::SMLoc Loc,
                                   llvm::SMRange Range, bool *Ambiguous) {
  llvm::SmallVector<FunctionDecl *, 4> Found;
  // The parameters first: what "auto" stands for may take checking a body.
  auto Fits = [&](FunctionDecl *F) {
    if (!F->getReturnType())
      return false;
    if (!Wanted)
      return true;
    llvm::SmallVector<QualType, 4> Params;
    for (const ParamDecl *P : F->getParams())
      Params.push_back(P->getType());
    return Ctx.getFunctionType(Wanted->getReturnType(), Params, F->isVariadic())
                   .getType() == Wanted &&
           requireReturnType(F, Loc, Range) &&
           functionTypeOf(F).getType() == Wanted;
  };
  for (FunctionDecl *F : Names.Functions)
    if (checkMemberConstraint(F, nullptr) && Fits(F))
      Found.push_back(F);
  for (const TemplateDecl *T : Names.Templates) {
    TemplateCall Call;
    Call.Written = Names.Written;
    Call.NameLoc = Call.Loc = Loc;
    Call.NameRange = Call.Range = Range;
    Call.NameOnly = true;
    Call.Wanted = Wanted;
    llvm::SmallVector<TemplateArg, 2> Args;
    DeductionFailure Failure;
    if (findCallTemplateArgs(T, Call, /*Quiet=*/true, Args, Failure))
      if (FunctionDecl *F = instantiateFunction(T, Args, Loc); F && Fits(F))
        Found.push_back(F);
  }
  for (FunctionDecl *F : Found)
    if (llvm::all_of(Found, [&](FunctionDecl *Other) {
          return F == Other || (Wanted && winsTie(F, Other));
        }))
      return F;
  if (Ambiguous)
    *Ambiguous = !Found.empty();
  return nullptr;
}

/// Whether a value of type A is one that a parameter written P could take,
/// as far as that can be seen from what is written.
bool Sema::couldTake(const TemplateDecl *T, const TypeRepr *P, QualType A) {
  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(P))
    return couldTake(T, Ref->getReferent(),
                     A->isReference() ? A->getReferent() : A);
  if (const auto *Named = dyn_cast<NamedTypeRepr>(P))
    if (Named->hasTemplateArgs())
      if (const TypeRepr *Expanded = expandAliasRepr(Named, T))
        return couldTake(T, Expanded, A);
  if (const auto *Ptr = dyn_cast<PointerTypeRepr>(P))
    return A->isPointer() && couldTake(T, Ptr->getPointee(), A->getPointee());
  if (const auto *Builtin = dyn_cast<BuiltinTypeRepr>(P))
    return Builtin->getBuiltinKind() == BuiltinTypeKind::Auto ||
           Ctx.getBuiltinType(Builtin->getBuiltinKind()).getType() ==
               A.getType();
  const auto *Fn = dyn_cast<FunctionTypeRepr>(P);
  if (!Fn)
    return true;
  const auto *G = dyn_cast<FunctionType>(A.getType());
  if (!G || G->isVariadic() != Fn->isVariadic() ||
      !couldTake(T, Fn->getReturnType(), G->getReturnType()))
    return false;
  llvm::ArrayRef<TypeRepr *> Params = Fn->getParams();
  bool Tail = !Params.empty() && isa<PackExpansionTypeRepr>(Params.back());
  if (Tail)
    Params = Params.drop_back();
  if (Tail ? G->getParams().size() < Params.size()
           : G->getParams().size() != Params.size())
    return false;
  for (size_t I = 0; I != Params.size(); ++I)
    if (!couldTake(T, Params[I], G->getParams()[I]))
      return false;
  return true;
}

QualType Sema::typeOfFunctionFor(const TemplateDecl *T, const TypeRepr *P,
                                 llvm::ArrayRef<TemplateArg> Known,
                                 const Operand &O) {
  auto TypeOf = [&](FunctionDecl *F) {
    return requireReturnType(F, O.loc(), O.range())
               ? Ctx.getPointerType(functionTypeOf(F))
               : QualType();
  };
  if (FunctionDecl *F = chooseFunction(*O.Names, nullptr, O.loc(), O.range()))
    return TypeOf(F);
  if (!O.Names->Templates.empty())
    return {};
  QualType Only;
  for (FunctionDecl *F : O.Names->Functions) {
    QualType A = TypeOf(F);
    if (!A || !couldTake(T, P, A))
      continue;
    llvm::SmallVector<TemplateArg, 4> Deduced(Known);
    unsigned Conflict;
    TemplateArg Other;
    PackDeduction Whole;
    if (!deduceTemplateArgs(T, P, A, Deduced, Conflict, Other, &Whole))
      continue;
    if (Only)
      return {};
    Only = A;
  }
  return Only;
}

FunctionDecl *Sema::deduceConversionTo(const TemplateDecl *T, QualType To,
                                       llvm::SMLoc Loc) {
  if (cast<FunctionDecl>(T->getPattern())->isClosureConversion())
    return closureConversionTo(T->getOuterClass(), To.getNonReferenceType(),
                               Loc);
  TemplateCall Call;
  Call.NameLoc = Call.Loc = Loc;
  Call.Result = To.getNonReferenceType().withoutConst();
  llvm::SmallVector<TemplateArg, 2> Args;
  DeductionFailure Failure;
  if (!findCallTemplateArgs(T, Call, /*Quiet=*/true, Args, Failure))
    return nullptr;
  return instantiateFunction(T, Args, Loc);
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
          !sameConstraint(Prev, T))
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
    if (!checkFunctionMemberName(R, T))
      continue;
    // As at namespace scope: the same parameters, whatever they are
    // called, and the same requirements make the same template.
    for (size_t J = 0; J != I; ++J) {
      const TemplateDecl *Prev = Templates[J];
      const auto *PF = cast<FunctionDecl>(Prev->getPattern());
      bool SameName = PF->isConversion() && F->isConversion()
                          ? isSameFunctionTemplate(Prev, T)
                          : Prev->getName() == T->getName();
      if (!SameName || PF->isConst() != F->isConst() ||
          PF->getRefQualifier() != F->getRefQualifier() ||
          !haveSameSignature(Prev, T) || !sameConstraint(Prev, T))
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

bool Sema::checkBitCast(BuiltinCallExpr *E, const Expr *Arg, QualType From,
                        QualType To) {
  // The object's bytes are copied: each type has to be one whose
  // objects are nothing but their bytes, and the sizes have to match.
  auto Copyable = [&](QualType T, const char *Role) {
    if (T->isVoid() || T->isReference() || T->isFunction()) {
      error(Role[0] == 'm' ? E->getTypeArg()->getRange().Start
                           : Arg->getLoc(),
            "'std::bit_cast' " + llvm::Twine(Role) + " objects, not a '" +
                toString(T) + "'",
            Role[0] == 'm' ? E->getTypeArg()->getRange()
                           : Arg->getRange());
      return false;
    }
    if (!requireComplete(T, E) || !hasLayout(T))
      return false;
    const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
    if (R && !settleSpecialMembers(R, E))
      return false;
    if (R && !R->isTriviallyCopyable()) {
      error(Role[0] == 'm' ? E->getTypeArg()->getRange().Start
                           : Arg->getLoc(),
            "'std::bit_cast' copies bytes, so it " + llvm::Twine(Role) +
                " trivially copyable types only, and '" + toString(T) +
                "' is not: copying one runs code (spec §5.4)",
            Role[0] == 'm' ? E->getTypeArg()->getRange()
                           : Arg->getRange());
      note(R->getNameLoc(), "'" + R->getName() + "' is declared here");
      return false;
    }
    return true;
  };
  if (!Copyable(To.withoutConst(), "makes") || !Copyable(From, "reads"))
    return false;
  uint64_t ToSize = getLayout(To).Size, FromSize = getLayout(From).Size;
  if (ToSize != FromSize) {
    error(E->getLoc(),
          "'std::bit_cast' makes a '" + toString(To) + "' (" +
              llvm::Twine(ToSize) + " bytes) from a '" + toString(From) +
              "' (" + llvm::Twine(FromSize) + " bytes): the two have to "
              "be of one size",
          E->getRange());
    return false;
  }
  return true;
}

//===----------------------------------------------------------------------===//
// Constraints (spec §8.7)
//===----------------------------------------------------------------------===//

const ConceptDecl *Sema::findConcept(llvm::StringRef Qualifier,
                                     llvm::StringRef Name,
                                     llvm::SMRange Range, bool *Hidden) {
  if (Qualifier.empty()) {
    const auto *C = llvm::dyn_cast_if_present<ConceptDecl>(lookup(Name));
    if (C && Hidden && !isUsedNameUnambiguous(C, Name, Range)) {
      *Hidden = true;
      return nullptr;
    }
    return C;
  }
  const ModuleDecl *Mod;
  {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    if (!findModule(Qualifier, Range, Mod))
      return nullptr;
  }
  noteName(Mod, Name);
  const auto *C = llvm::dyn_cast_if_present<ConceptDecl>(Mod->Names.lookup(Name));
  if (!C || Mod == CurModule || Mod->exports(Name))
    return C;
  if (Hidden)
    *Hidden = !checkExported(Mod, C, Name, Range);
  return nullptr;
}

bool Sema::isTemplateVariable(const DeclRefExpr *E, bool *Hidden) {
  llvm::StringRef Name = E->getName();
  if (E->getQualifier().empty())
    return isVariableTemplate(lookup(Name));
  const ModuleDecl *Mod;
  {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    if (!findModule(E->getQualifier(), E->getRange(), Mod))
      return false;
  }
  noteName(Mod, Name);
  const Decl *D = Mod->Names.lookup(Name);
  if (!isVariableTemplate(D))
    return false;
  if (Mod == CurModule || Mod->exports(Name))
    return true;
  *Hidden = !checkExported(Mod, D, Name, E->getRange());
  return false;
}

void Sema::checkConceptNames(Expr *E) {
  if (!E)
    return;
  E = const_cast<Expr *>(withoutParens(E));
  if (auto *B = dyn_cast<BinaryExpr>(E)) {
    if (B->getOp() == BinaryOp::LogicalAnd ||
        B->getOp() == BinaryOp::LogicalOr) {
      checkConceptNames(B->getLHS());
      checkConceptNames(B->getRHS());
    }
  } else if (auto *F = dyn_cast<FoldExpr>(E)) {
    checkConceptNames(F->getPattern());
  } else if (auto *Ref = dyn_cast<DeclRefExpr>(E);
             Ref && Ref->hasTemplateArgs()) {
    bool Reported = false;
    if (!findConcept(Ref->getQualifier(), Ref->getName(), Ref->getRange(),
                     &Reported) &&
        !Reported && !isTemplateVariable(Ref, &Reported) && !Reported &&
        NotConcepts.insert(Ref).second)
      error(Ref->getLoc(), "'" + Ref->getName() + "' is not a concept",
            Ref->getRange());
  }
}

bool Sema::resolveConceptArgs(const ConceptDecl *C,
                              llvm::ArrayRef<TypeRepr *> Written,
                              llvm::SMRange Range,
                              llvm::SmallVectorImpl<TemplateArg> &Args) {
  return resolveArgsFor(
      {C->getName(), C->getNameLoc(), C->getParams(), /*Exact=*/true, C},
      Written, Range, Args);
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

bool Sema::sameConstraint(const TemplateDecl *A, const TemplateDecl *B) {
  return Shapes.sameConstraint(A->getRequiresClause(), Shapes.paramsOf(A),
                               B->getRequiresClause(), Shapes.paramsOf(B));
}

bool Sema::sameConstraint(const Expr *A, const Expr *B) {
  return Shapes.sameConstraint(A, {}, B, {});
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
    const RecordDecl *Outer = std::exchange(AskedWhileSettling, nullptr);
    bool Holds = checkMemberConstraint(F, nullptr);
    const RecordDecl *Asked = std::exchange(AskedWhileSettling, Outer);
    // Errors inside a constraint only make it false; this one must not
    // be lost, or the class would quietly be something else.
    if (Asked == R) {
      if (!R->isValid()) // it contains itself, which has been reported
        continue;
      error(F->getRequiresClause()->getLoc(),
            "this requires clause decides how objects of '" +
                toString(R->getType()) +
                "' are copied or destroyed, and its answer depends on just "
                "that: it needs an object of the class, or of one that "
                "holds it",
            F->getRequiresClause()->getRange());
      continue;
    }
    // It is part of the clause of another class, which reports it.
    if (Asked) {
      AskedWhileSettling = Asked;
      continue;
    }
    if (!Holds) {
      R->dropSpecialMember(F);
      DroppedMembers[R].push_back(F);
    }
  }
}

std::string Sema::whyDropped(const RecordDecl *R, bool Assignment, bool Move) {
  // One that moves copies if it cannot move, so either is what is missing.
  auto It = DroppedMembers.find(R);
  if (It == DroppedMembers.end())
    return "";
  const FunctionDecl *Found = nullptr;
  for (const FunctionDecl *F : It->second) {
    if (F->getParams().size() != 1 || F->isConstructor() == Assignment)
      continue;
    bool Moves = F->getParams()[0]->getType()->isRValueReference();
    if (Moves == Move || (Move && !Found))
      Found = F;
  }
  if (!Found)
    return "";
  std::string Why;
  InstantiationScope Scope(*this, R);
  isMemberConstraintSatisfied(Found, &Why);
  bool Moves = Found->getParams()[0]->getType()->isRValueReference();
  return std::string("its ") + (Moves ? "move " : "copy ") +
         (Assignment ? "assignment" : "constructor") + " is not there: " + Why;
}

bool Sema::checkConstraintOf(const Decl *D, llvm::ArrayRef<TemplateArg> Args,
                             const Expr *Clause, std::string *Why,
                             llvm::function_ref<bool()> Check) {
  if (needsNewStack()) {
    bool Holds = false;
    onNewStack([&] { Holds = checkConstraintOf(D, Args, Clause, Why, Check); });
    return Holds;
  }
  bool Again = llvm::any_of(OpenConstraints, [&](const OpenConstraint &C) {
    return C.D == D && C.Args == Args;
  });
  // A special member whose clause is being checked is called by it.
  if (const auto *F = dyn_cast<FunctionDecl>(D);
      Again && F && F->isSpecialMember())
    return checkSettled(F->getParent(), Clause->getLoc());
  if (Again || ConstraintDepth >= MaxInstantiationDepth) {
    ConstraintLedToItself = true;
    std::string Name = "'" + D->getName().str() + "'";
    if (ReportedCycles.insert(D).second) {
      llvm::SaveAndRestore<DiagTrap *> Aloud(Trap, nullptr);
      error(Clause->getLoc(),
            Again ? "whether this constraint of " + Name +
                        " holds depends on itself: checking it asks whether " +
                        Name + " can be used with the same types"
                  : "checking this constraint of " + Name + " is more than " +
                        std::to_string(MaxInstantiationDepth) +
                        " constraints deep; it probably leads to itself",
            Clause->getRange());
    }
    return false;
  }
  OpenConstraints.push_back({D, Args});
  bool Holds = Check();
  OpenConstraints.pop_back();
  // Not the whole way there, which can be hundreds of steps.
  if (!Holds && ConstraintLedToItself && Why)
    *Why = "it leads to itself";
  if (OpenConstraints.empty())
    ConstraintLedToItself = false;
  return Holds;
}

bool Sema::checkMemberConstraint(const FunctionDecl *F, std::string *Why) {
  if (!F->getRequiresClause())
    return true;
  // The class was settled with this one in it: its clause holds, or it has
  // been reported.
  const RecordDecl *R = F->getParent();
  // The operator() of a lambda in a template: decided when the closure
  // type was made.
  if (R->isClosure()) {
    auto It = UnsatisfiedClosureCalls.find(F);
    if (It == UnsatisfiedClosureCalls.end())
      return true;
    if (Why)
      *Why = It->second;
    return false;
  }
  if (F->isSpecialMember() && R->isKnown(Property::SpecialMembers))
    return true;
  return checkConstraintOf(F, {}, F->getRequiresClause(), Why, [&] {
    return isMemberConstraintSatisfied(F, Why);
  });
}

bool Sema::isMemberConstraintSatisfied(const FunctionDecl *F,
                                       std::string *Why) {
  const RecordDecl *R = F->getParent();
  const TemplateDecl *T = R->getPatternTemplate();
  ConstraintScope In(*this, T->getModule(), T->getFile(), T->getParams(),
                     R->getPatternArgs(), F->getNameLoc(), T->getOuterClass());
  CurRecord = R;
  UnevaluatedClass = R;
  // As in the class: its name alone is the class made from the template.
  CurScope->Names[T->getName()] =
      Ctx.create<TypeAliasDecl>(T->getName(), T->getNameLoc(), R->getType());
  // The clause can name the parameters of the function.
  Scope Params(CurScope);
  for (ParamDecl *P : F->getParams())
    if (!P->getName().empty() && P->getType())
      CurScope->Names[P->getName()] = P;
  return isSatisfied(F->getRequiresClause(), Why);
}

bool Sema::checkTemplateConstraint(const TemplateDecl *T,
                                   llvm::ArrayRef<TemplateArg> Args,
                                   std::string *Why) {
  if (!T->getRequiresClause())
    return true;
  return checkConstraintOf(T, Args, T->getRequiresClause(), Why, [&] {
    return isTemplateConstraintSatisfied(T, Args, Why);
  });
}

bool Sema::isTemplateConstraintSatisfied(const TemplateDecl *T,
                                         llvm::ArrayRef<TemplateArg> Args,
                                         std::string *Why) {
  ConstraintScope In(*this, T->getModule(), T->getFile(), T->getParams(), Args,
                     T->getNameLoc(), T->getOuterClass());
  // Its expressions are not evaluated, so they can name the data members
  // of the class without an object, as in C++.
  if (T->getOuterClass() && !T->getOuterClass()->isClosure())
    UnevaluatedClass = T->getOuterClass();
  // What is written after the parameters of a function can name them.
  // One whose type does not exist for these arguments has no name here;
  // the type is reported when the function is made.
  Scope Params(CurScope);
  if (T->clauseNamesParams()) {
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
      CurScope->Names[P->getName()] = P;
    }
  }
  return isSatisfied(T->getRequiresClause(), Why);
}

bool Sema::isConceptSatisfied(const ConceptDecl *C,
                              llvm::ArrayRef<TemplateArg> Args,
                              std::string *Why) {
  // A concept that leads to itself: "concept A = A<T*>".
  if (ConstraintDepth >= MaxInstantiationDepth) {
    ConstraintLedToItself = true;
    error(C->getNameLoc(), "checking the concept '" + C->getName() +
                               "' is more than " +
                               llvm::Twine(MaxInstantiationDepth) +
                               " concepts deep; it probably leads to itself");
    return false;
  }
  std::string Inner;
  bool Satisfied;
  {
    ConstraintScope In(*this, C->getModule(), C->getFile(), C->getParams(),
                       Args, C->getNameLoc());
    Satisfied = isSatisfied(C->getConstraint(), Why ? &Inner : nullptr);
  }
  if (ConstraintLedToItself) {
    Inner = "it leads to itself";
    if (ConstraintDepth == 0 && OpenConstraints.empty())
      ConstraintLedToItself = false;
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
      RefusedAlone = false;
      if (Why)
        *Why = "neither side of '" + sourceText(B->getRange()) + "' holds";
      return false;
    }
  }
  if (auto *R = dyn_cast<RequiresExpr>(Inner)) {
    bool Holds = checkRequirements(R, Why);
    RefusedAlone = false;
    return Holds;
  }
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
            Value = toString(C->getArg());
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
    if (!C && !Hidden && isTemplateVariable(Ref, &Hidden))
      return isTrue(E, Why); // "is_pointer_v<T>"
    // Anything else with template arguments has to be a concept. One that
    // is not is a mistake in the constraint, whatever it is asked about:
    // calling it "not satisfied" would drop a candidate without a word.
    if (!C) {
      if (!Hidden && NotConcepts.insert(Ref).second)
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
      bool Holds = isConceptSatisfied(C, Args, Why);
      RefusedAlone = !Holds && Args.size() == 1;
      return Holds;
    }
  }

  bool Holds = isTrue(E, Why);
  RefusedAlone = false;
  return Holds;
}

bool Sema::isTrue(Expr *E, std::string *Why) {
  // It is not run by the program: what it names is not used by that.
  DiagTrap Quiet;
  QualType Ty;
  hir::Expr *Cond = nullptr;
  TypedChecker C(*this, typedBody());
  {
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    llvm::SaveAndRestore InUnevaluated(Unevaluated, true);
    if (Operand O = C.settle(C.check(E), Ctx.getBoolType())) {
      Ty = O.type().withoutConst();
      Cond = C.finish(C.value(O.E));
    }
  }
  // As a name that is not a concept: "not satisfied" would hide it.
  if (Quiet.Undeclared)
    error(E->getLoc(), Quiet.First, E->getRange());
  if (Quiet.Errors || !Cond) {
    if (Why)
      *Why = "'" + sourceText(E->getRange()) + "' is not valid: " + Quiet.First;
    return false;
  }
  if (!Ty->isBool()) {
    error(E->getLoc(),
          "a constraint has to be of type 'bool', not '" + toString(Ty) + "'",
          E->getRange());
    if (Why)
      *Why = "'" + sourceText(E->getRange()) + "' is not a 'bool'";
    return false;
  }
  std::optional<llvm::APSInt> Value = evaluateConstant(Cond, "a constraint");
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
  Scope Params(CurScope);

  auto Fail = [&](llvm::SMRange Range, const llvm::Twine &Reason) {
    if (Why)
      *Why = ("'" + sourceText(Range) + "' " + Reason).str();
    return false;
  };

  // Outside a template an invalid requirement is an error, not 'false'
  // ([expr.prim.req.general]/5): nothing could make it valid.
  DiagTrap *QuietOrNot = InInstantiation ? nullptr : Trap;
  auto TrapFor = [&](DiagTrap &Quiet) {
    return InInstantiation ? &Quiet : QuietOrNot;
  };

  // The parameters only give names to objects of some type; there never
  // are such objects. Their types depend on the template arguments, so
  // each check declares its own.
  for (const ParamDecl *Written : E->getParams()) {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, TrapFor(Quiet));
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
    CurScope->Names[Written->getName()] =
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
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, TrapFor(Quiet));
    if (Req.TheKind == Requirement::Type) {
      if (!resolveType(Req.Repr) || Quiet.Errors)
        return Fail(Req.Repr->getRange(), "is not valid: " + Quiet.First);
      continue;
    }
    TypedChecker C(*this, typedBody());
    Operand O = C.settle(C.check(Req.E));
    if (Quiet.Errors || !O)
      return Fail(Req.E->getRange(), "is not valid: " + Quiet.First);
    if (Req.TheKind != Requirement::Compound || !Req.Repr)
      continue;

    // "{ e } -> C<Args>": C<decltype((e)), Args> holds. The type of an
    // expression that names an object is a reference to it.
    QualType ExprTy =
        O.isPlace() ? Ctx.getReferenceType(O.type(), O.isXValue()) : O.type();
    const auto *Named = cast<NamedTypeRepr>(Req.Repr);
    llvm::ArrayRef<TypeRepr *> Written = Named->getTemplateArgs();
    // The two the compiler provides.
    bool IsSame = Named->getName() == "same_as";
    if (Named->getQualifier() == "std" &&
        (IsSame || Named->getName() == "convertible_to")) {
      if (Written.size() != 1) {
        Trap = Trapped.get();
        error(Named->getRange().Start,
              "'std::" + Named->getName() +
                  "' after '->' takes one type, as in 'std::" +
                  Named->getName() + "<int32_t>'",
              Named->getRange());
        return Fail(Named->getRange(), "takes one type");
      }
      QualType Wanted = resolveType(Written[0]);
      if (!Wanted || Quiet.Errors)
        return Fail(Written[0]->getRange(), "is not valid: " + Quiet.First);
      bool Holds = IsSame ? ExprTy == Wanted
                          : !Wanted->isVoid() && C.convert(O, Wanted).Rank >= 0;
      if (!Holds)
        return Fail(Req.E->getRange(),
                    "has type '" + toString(ExprTy) + "', which " +
                        (IsSame ? "is not '" : "does not convert to '") +
                        toString(Wanted) + "'");
      continue;
    }
    const ConceptDecl *Wanted =
        findConcept(Named->getQualifier(), Named->getName(), Named->getRange());
    if (!Wanted) {
      Trap = Trapped.get();
      error(Named->getRange().Start,
            "'" + Named->getName() + "' is not a concept; what follows '->' "
            "says which concept the type of the expression satisfies",
            Named->getRange());
      return Fail(Named->getRange(), "is not a concept");
    }
    llvm::SmallVector<TemplateArg, 2> Args;
    Args.push_back(ExprTy);
    if (!resolveConceptArgs(Wanted, Written, Named->getRange(), Args) ||
        Quiet.Errors)
      return Fail(Named->getRange(), "is not valid: " + Quiet.First);
    Trap = Trapped.get();
    std::string Inner;
    if (!isConceptSatisfied(Wanted, Args, Why ? &Inner : nullptr)) {
      if (Why)
        *Why = "the type of '" + sourceText(Req.E->getRange()) + "': " + Inner;
      return false;
    }
  }
  return true;
}

std::optional<bool> Sema::holdsAsWritten(DeclRefExpr *E,
                                         const ConceptDecl *C) {
  if (!E->hasTemplateArgs()) {
    error(E->getLoc(),
          "'" + E->getName() + "' is a concept; say what it is asked about: '" +
              E->getName() + "<...>'",
          E->getRange());
    return std::nullopt;
  }
  llvm::SmallVector<TemplateArg, 2> Args;
  if (!resolveConceptArgs(C, E->getTemplateArgs(), E->getRange(), Args))
    return std::nullopt;
  return isConceptSatisfied(C, Args, nullptr);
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

  /// What a template parameter name stands for: its position in the
  /// template the constraint belongs to, or what a concept was asked
  /// about, in those terms.
  using Env = ShapeBuilder::Env;

  /// Whether P, written in template PWhere, requires everything Q,
  /// written in QWhere, does. The names in each mean what they mean where
  /// it is written.
  bool subsumes(Expr *P, const Env &PEnv, const TemplateDecl *PWhere,
                Expr *Q, const Env &QEnv, const TemplateDecl *QWhere) {
    Clauses PWays, QNeeds;
    bool Ok = true;
    // Nothing required: holds in one way, in which nothing is known.
    if (P)
      PWays = normalForm(P, PEnv, PWhere->getModule(), PWhere->getFile(),
                         /*Disjunctive=*/true, 0, Ok);
    else
      PWays.emplace_back();
    if (Q)
      QNeeds = normalForm(Q, QEnv, QWhere->getModule(), QWhere->getFile(),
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

  unsigned atom(const Expr *E, const Env &Params, const ModuleDecl *Mod,
                TranslationUnit *File) {
    // Only the parameters the condition names make it what it is:
    // "Small<T>" in "concept Both<T, U>" is the same condition whatever U
    // is. Its tokens have them replaced by what they stand for.
    std::string Key = S.Shapes.tokens(E, Params);
    // The condition a shorthand stands for has no text of its own that
    // names the parameter: "Key auto x".
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
      for (const TypeRepr *Arg : Ref->getTemplateArgs())
        Key += " <" + ShapeBuilder::keyOf(S.Shapes.of(Arg, Params, Mod, File));
    for (size_t I = 0; I != Atoms.size(); ++I)
      if (Atoms[I].first == E && Atoms[I].second == Key)
        return I;
    Atoms.push_back({E, std::move(Key)});
    return Atoms.size() - 1;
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
          Inside[C->getParams()[I].Name].Shapes.push_back(
              S.Shapes.of(Ref->getTemplateArgs()[I], Params, Mod, File));
        return normalForm(C->getConstraint(), Inside, C->getModule(),
                          C->getFile(), Disjunctive, Depth + 1, Ok);
      }
    }
    return {Clause{atom(Inner, Params, Mod, File)}};
  }

  Sema &S;
  std::vector<std::pair<const Expr *, std::string>> Atoms;
};

int Sema::compareConstraints(const TemplateDecl *A, const TemplateDecl *B) {
  if (!A->getRequiresClause() && !B->getRequiresClause())
    return 0;
  ConstraintOrder Order(*this);
  const ConstraintOrder::Env &AEnv = Shapes.paramsOf(A);
  const ConstraintOrder::Env &BEnv = Shapes.paramsOf(B);
  bool AB = Order.subsumes(A->getRequiresClause(), AEnv, A,
                           B->getRequiresClause(), BEnv, B);
  bool BA = Order.subsumes(B->getRequiresClause(), BEnv, B,
                           A->getRequiresClause(), AEnv, A);
  return AB == BA ? 0 : AB ? -1 : 1;
}

int Sema::compareConstraints(const FunctionDecl *A, const FunctionDecl *B) {
  if (A->getParent() != B->getParent() ||
      (!A->getRequiresClause() && !B->getRequiresClause()))
    return 0;
  const TemplateDecl *T = A->getParent()->getTemplate();
  ConstraintOrder Order(*this);
  const ConstraintOrder::Env &Params = Shapes.paramsOf(T);
  bool AB = Order.subsumes(A->getRequiresClause(), Params, T,
                           B->getRequiresClause(), Params, T);
  bool BA = Order.subsumes(B->getRequiresClause(), Params, T,
                           A->getRequiresClause(), Params, T);
  return AB == BA ? 0 : AB ? -1 : 1;
}

//===----------------------------------------------------------------------===//
// Type aliases (spec §4.7)
//===----------------------------------------------------------------------===//

QualType Sema::resolveAlias(AliasDecl *A, llvm::SMLoc Loc) {
  if (!ask(A, Property::Type, [&] { workOutAlias(A); }, Loc))
    return {};
  return A->getType();
}

void Sema::workOutAlias(AliasDecl *A) {
  QualType Ty;
  if (const RecordDecl *Parent = A->getParentClass();
      Parent && Parent->isInstantiated()) {
    // A member of a class made from a template: the template parameters
    // stand for the arguments of the class.
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, Parent);
      CurRecord = Parent;
      Resolving = A;
      Ty = resolveType(A->getTarget(), /*AllowAuto=*/false,
                       /*AllowFunction=*/true);
    }
    noteInstantiation(Parent, ErrorsBefore);
  } else if (Parent && Parent->getLocal()) {
    whereWritten(Parent, [&] {
      Resolving = A;
      Ty = resolveType(A->getTarget(), /*AllowAuto=*/false,
                       /*AllowFunction=*/true);
    });
  } else {
    // In the module and the file the alias is written in, whoever asks;
    // for a member, inside its class.
    // What naming the type looks up belongs to the alias: every module
    // that uses the name depends on it.
    ConstraintScope In(*this, A->getModule(), A->getFile(), {}, {},
                       A->getNameLoc());
    CurUses = Deps ? &Deps->of(A) : nullptr;
    // A mistake in it is a mistake, also when the first to ask is a
    // requires-expression.
    Trap = nullptr;
    Unevaluated = false;
    InInstantiation = false;
    CurRecord = A->getParentClass();
    Resolving = A;
    Ty = resolveType(A->getTarget(), /*AllowAuto=*/false,
                     /*AllowFunction=*/true);
  }
  // The module of the alias depends on the same things: what it tells
  // the modules that use the name changes with them.
  if (Deps) {
    const UseSet &Own = Deps->of(A);
    UseSet &Module = Deps->of(A->getModule());
    Module.addAll(Own);
  }
  A->setType(Ty);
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
    ConstraintScope In(*this, T->getModule(), T->getFile(), T->getParams(),
                       Args, T->getNameLoc(), T->getOuterClass());
    llvm::SaveAndRestore Deeper(AliasDepth, AliasDepth + 1);
    Resolving = T->getPattern();
    Ty = resolveType(cast<AliasDecl>(T->getPattern())->getTarget(),
                     /*AllowAuto=*/false, /*AllowFunction=*/true);
  }
  // The mistake is in what the alias stands for; this is who named it.
  if (!Ty && Diags.getNumErrors() != Before && AliasDepth == 0)
    Diags.note(Loc, "in '" + Name() + "', named here");
  return Ty;
}

/// Writes out what an alias template stands for.
class Sema::AliasExpander {
public:
  explicit AliasExpander(Sema &S) : S(S) {}

  /// What Written stands for if it names an alias template where it is
  /// written, in module Mod and file File. Null if it does not, or if
  /// what it stands for cannot be written out.
  /// Class: the one it is written in, if any.
  const TypeRepr *expand(const NamedTypeRepr *Written, const ModuleDecl *Mod,
                         TranslationUnit *File, const RecordDecl *Class) {
    if (auto It = S.ExpandedAliases.find(Written);
        It != S.ExpandedAliases.end())
      return It->second;
    const Decl *D = find(S, Written, Mod, File, Class);
    const TypeRepr *Expanded = nullptr;
    const auto *Alias = llvm::dyn_cast_if_present<TemplateDecl>(D);
    // "S<int32_t>::Pair<U>": what S is made for cannot be written into it.
    const RecordDecl *Of = Alias ? Alias->getOuterClass() : nullptr;
    if (Of && Of->isInstantiated() && Written->getOuter())
      Alias = nullptr;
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
                          const ModuleDecl *Mod, TranslationUnit *File,
                          const RecordDecl *Class = nullptr) {
    ConstraintScope Scope(S, Mod, File, {}, {}, Written->getRange().Start,
                          Class);
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(S.Trap, &Quiet);
    if (Written->getOuter()) {
      QualType Outer =
          S.resolveType(const_cast<TypeRepr *>(Written->getOuter()));
      if (!Outer || !Outer->isRecord())
        return nullptr;
      return S.findMemberType(Outer->getRecordDecl(), Written->getName());
    }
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
      return unlessNamed(Target, Params);
    }
    if (const auto *Fn = dyn_cast<FunctionTypeRepr>(Target)) {
      const TypeRepr *Ret =
          substituteIn(Fn->getReturnType(), Alias, Args, Find);
      llvm::SmallVector<TypeRepr *, 4> NewParams;
      if (!Ret ||
          !substituteList(Fn->getParams(), Alias, Args, Find, NewParams))
        return nullptr;
      return Ctx.create<FunctionTypeRepr>(
          const_cast<TypeRepr *>(Ret), Ctx.copyArray<TypeRepr *>(NewParams),
          Fn->getParamNames(), Fn->isVariadic(), Target->getRange());
    }
    const auto *Named = dyn_cast<NamedTypeRepr>(Target);
    if (!Named) // "decltype(x)", "Ts...[0]"
      return isa<BuiltinTypeRepr>(Target) ? Target
                                          : unlessNamed(Target, Params);
    if (Named->getOuter()) {
      // "typename T::Kind": the member of what T stands for.
      const TypeRepr *Outer = substituteIn(Named->getOuter(), Alias, Args, Find);
      llvm::SmallVector<TypeRepr *, 2> NewArgs;
      if (!Outer ||
          !substituteList(Named->getTemplateArgs(), Alias, Args, Find, NewArgs))
        return nullptr;
      return made(Ctx.create<NamedTypeRepr>(
          Named->getName(), Named->isConst(), Named->getRange(),
          llvm::StringRef(), Ctx.copyArray<TypeRepr *>(NewArgs),
          Named->hasTemplateArgs(), Outer));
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
            expand(Named, Alias->getModule(), Alias->getFile(),
                   Alias->getOuterClass()))
      return substituteIn(Inner, Alias, Args, Find);
    llvm::SmallVector<TypeRepr *, 2> NewArgs;
    if (!substituteList(Named->getTemplateArgs(), Alias, Args, Find, NewArgs))
      return nullptr;
    return made(Ctx.create<NamedTypeRepr>(
        Named->getName(), Named->isConst(), Named->getRange(),
        Named->getQualifier(), Ctx.copyArray<TypeRepr *>(NewArgs), true));
  }

  /// Template arguments or the parameters of a function type in terms of
  /// Args. False if they cannot be written out.
  template <typename FindFn>
  bool substituteList(llvm::ArrayRef<TypeRepr *> List,
                      const TemplateDecl *Alias,
                      llvm::ArrayRef<TypeRepr *> Args, FindFn &Find,
                      llvm::SmallVectorImpl<TypeRepr *> &NewArgs) {
    llvm::ArrayRef<TemplateParam> Params = Alias->getParams();
    bool HasPack = !Params.empty() && Params.back().IsPack;
    size_t Fixed = Params.size() - (HasPack ? 1 : 0);
    ASTContext &Ctx = S.Ctx;
    for (const TypeRepr *Arg : List) {
      if (const auto *X = dyn_cast<PackExpansionTypeRepr>(Arg)) {
        // "Ts..." with Ts the pack of the alias: what was given for it.
        if (HasPack &&
            llvm::is_contained(X->getPacks(), Params.back().Name)) {
          if (namesOnly(X->getPattern()) != Params.back().Name)
            return false;
          for (TypeRepr *Given : Args.drop_front(Fixed))
            NewArgs.push_back(Given);
          continue;
        }
        // An expansion of another pack, whose pattern may name the
        // other parameters of the alias.
        const TypeRepr *Pattern = substituteIn(X->getPattern(), Alias, Args,
                                               Find);
        if (!Pattern)
          return false;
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
        return false;
      NewArgs.push_back(const_cast<TypeRepr *>(New));
    }
    return true;
  }

  /// What holds an expression is kept as it is; one that names a parameter
  /// of the alias cannot be.
  static const TypeRepr *unlessNamed(const TypeRepr *R,
                                     llvm::ArrayRef<TemplateParam> Params) {
    llvm::StringRef Text(R->getRange().Start.getPointer(),
                         R->getRange().End.getPointer() -
                             R->getRange().Start.getPointer());
    return llvm::any_of(
               Params,
               [&](const TemplateParam &P) { return Text.contains(P.Name); })
               ? nullptr
               : R;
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

const Decl *Sema::findWritten(const NamedTypeRepr *N, const ModuleDecl *Mod,
                              TranslationUnit *File) {
  return AliasExpander::find(*this, N, Mod, File);
}

const TypeRepr *Sema::expandAliasRepr(const NamedTypeRepr *Written,
                                      const TemplateDecl *Where) {
  if (inParam(Written, Where))
    return nullptr;
  return AliasExpander(*this).expand(Written, Where->getModule(),
                                     Where->getFile(), Where->getOuterClass());
}

bool Sema::isInstanceOf(const RecordDecl *R, const NamedTypeRepr *Written,
                        const TemplateDecl *Where) {
  const TemplateDecl *T = R->getTemplate();
  if (!T || T->getName() != Written->getName())
    return false;
  // Two modules, and two classes, can each have a template of the name.
  const Decl *D = AliasExpander::find(*this, Written, Where->getModule(),
                                      Where->getFile(), Where->getOuterClass());
  // In a class made from a template its name alone is the class.
  if (const auto *Itself = llvm::dyn_cast_if_present<TypeAliasDecl>(D);
      Itself && Itself->getType() && Itself->getType()->isRecord())
    D = Itself->getType()->getRecordDecl()->getTemplate();
  return !D || D == T;
}

bool Sema::namesClassTemplate(const NamedTypeRepr *Written,
                              const TemplateDecl *Where) {
  const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(
      AliasExpander::find(*this, Written, Where->getModule(), Where->getFile(),
                          Where->getOuterClass()));
  return T && !T->isAliasTemplate() && isa<RecordDecl>(T->getPattern());
}

//===----------------------------------------------------------------------===//
// Enums: here for ConstraintScope, like the aliases
//===----------------------------------------------------------------------===//

void Sema::completeEnum(EnumDecl *E) {
  askUnderlyingType(E, E->getNameLoc());
  // Asked by one of its own values, those before it are known.
  ask(E, Property::Value, [&] { workOutEnumValues(E); });
}

void Sema::workOutEnumValues(EnumDecl *E) {
  // One declared inside a class is part of the class: the other types
  // declared there can be named in its values, and what the values look
  // up belongs to the class.
  const RecordDecl *Class = E->getParentClass();
  const Decl *Owner = Class ? static_cast<const Decl *>(Class) : E;
  if (Class && Class->getLocal()) {
    whereWritten(Class, [&] {
      CodeRecord Record;
      Body = &Record;
      computeEnumValues(E);
    });
    return;
  }
  if (Class && Class->isInstantiated()) {
    // In a class made from a template the values can depend on the
    // template arguments. They are worked out when something asks for
    // them, so that a class whose enum cannot be given values for some
    // arguments is still usable for the rest, as in C++.
    InstantiationScope Scope(*this, Class);
    CodeRecord Record;
    Body = &Record;
    CurRecord = Class;
    computeEnumValues(E);
    return;
  }
  {
    // In the module and the file the enum is written in, whoever asks.
    // What the values look up belongs to the enum.
    ConstraintScope In(*this, E->getModule(), E->getFile(), {}, {},
                       E->getNameLoc());
    CurUses = Deps ? &Deps->of(Owner) : nullptr;
    Trap = nullptr;
    Unevaluated = false;
    InInstantiation = false;
    CurRecord = Class;
    computeEnumValues(E);
  }
  // The module of the enum depends on what its values looked up: what it
  // tells the modules that use the enum changes with them.
  if (Deps) {
    const UseSet &Own = Deps->of(Owner);
    UseSet &Module = Deps->of(E->getModule());
    Module.addAll(Own);
  }
}

void Sema::computeEnumValues(EnumDecl *E) {
  llvm::SaveAndRestore<const EnumDecl *> Valued(EnumBeingValued, E);
  llvm::SaveAndRestore<const Decl *> Its(Resolving, E);
  llvm::SaveAndRestore<unsigned> Compiling(CompileTimeOnly, CompileTimeOnly + 1);
  // Outside functions, a lambda in a value only ever runs while compiling,
  // as one in a static_assert; it is named after no variable.
  llvm::SaveAndRestore<const CodeRecord *> InValues(LambdaBody, Body);
  llvm::SaveAndRestore<const VarDecl *> NoVariable(LambdaVariable, nullptr);
  QualType U = E->getUnderlyingType();
  unsigned Width = U->getIntegerWidth();
  bool Signed = U->isSignedInteger();

  // Between the braces the names before the one being given a value can
  // be written on their own, and are integers there, as in C++:
  // "All = Read | Write". A lambda in a value sees them as well.
  Scope Names(CurScope);
  llvm::SaveAndRestore<Scope *> Around(AroundPiece, CurScope);

  llvm::StringMap<const EnumeratorDecl *> Seen;
  // The value the next name gets if none is written; empty after the
  // largest value of the type.
  std::optional<llvm::APSInt> Next =
      llvm::APSInt(llvm::APInt(Width, 0), !Signed);
  bool Guessing = false;
  for (EnumeratorDecl *Name : E->getEnumerators()) {
    if (!E->isDeprecated())
      Resolving = Name;
    auto [It, New] = Seen.insert({Name->getName(), Name});
    if (!New) {
      error(Name->getNameLoc(), "'" + E->getName() + "' has a name '" +
                                    Name->getName() + "' already");
      note(It->second->getNameLoc(), "it is here");
    }
    std::optional<llvm::APSInt> V;
    if (Expr *Init = Name->getInit()) {
      TypedChecker C(*this, typedBody());
      Operand O = C.settle(C.check(Init), U);
      // An object of a class with an 'implicit' conversion to the type the
      // enum is stored as, which is a converted constant expression in
      // C++ ([expr.const]/12).
      hir::Expr *Value = nullptr;
      if (O.isRecord()) {
        // Its value has to fit, as that of an integer does.
        llvm::SmallVector<QualType, 2> Gives = integralConversions(O);
        bool One = Gives.size() == 1 && Gives[0]->isInteger();
        Value = C.initialize(O, One ? Gives[0] : U, ConversionSite::Enumerator);
      } else if (O && O.type()->isInteger()) {
        Value = C.value(O.E);
      } else if (O) {
        QualType Ty = O.type().withoutConst();
        error(Init->getLoc(),
              "the value of a name of an enum is an integer, not a '" +
                  toString(Ty) + "'" +
                  (Ty->isEnum() || Ty->isBool() || Ty->isChar()
                       ? "; convert it, as in '" + toString(U) + "(...)'"
                       : ""),
              Init->getRange());
      }
      if ((Value = C.finish(Value))) {
        // Without a value the rest of the program is compiled on.
        V = evaluateConstant(Value, "the value of a name of an enum");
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
    // name that follows. None of them has a value anyone can use.
    Guessing = !V || (Guessing && !Name->getInit());
    if (Guessing)
      Name->setGuessed();
    if (!V)
      V = llvm::APSInt(llvm::APInt(Width, 0), !Signed);
    Name->setValue(V->getZExtValue());
    Name->setValued();
    if (New)
      CurScope->Names[Name->getName()] =
          Ctx.create<ConstantDecl>(Name->getName(), Name->getNameLoc(),
                                   Guessing ? QualType() : U, Name->getValue());
    if (*V == llvm::APSInt::getMaxValue(Width, !Signed))
      Next.reset();
    else
      Next = llvm::APSInt(*V + llvm::APSInt(llvm::APInt(Width, 1), !Signed),
                          !Signed);
  }
}

bool Sema::resolveStaticMember(EnumeratorExpr *E, const RecordDecl *R,
                               Named &N) {
  noteContents(R);
  if (R->isMissing()) {
    markBroken();
    return false;
  }
  std::string Name = R->getQualifiedName() + "::" + E->getName().str();
  // "Circle::origin" may be a member of Shape.
  if (!checkUnambiguousMember(R, E->getName(), E->getNameLoc()))
    return false;
  const RecordDecl *Through = R;
  R = memberScope(R, E->getName());
  if (VarDecl *V = R->findStaticVar(E->getName()))
    return checkMemberAccess(R, V, V->getAccess(), E->getNameLoc(), Through) &&
           checkGlobal(V, E->getLoc()) && N.is(V, V->getType());
  // "Limits::max<int32_t>"
  if (const TemplateDecl *T = R->findNestedTemplate(E->getName());
      isVariableTemplate(T)) {
    if (!checkMemberAccess(R, T, T->getAccess(), E->getNameLoc(), Through))
      return false;
    VarDecl *V = templateVariable(T, E);
    return V && N.is(V, V->getType());
  }
  askMethods(R, E->getName());
  if (hasMemberFunction(R, E->getName())) {
    N.Written = E->getTemplateArgs();
    if (!staticMethods(R, E->getName(), E->hasTemplateArgs(), N,
                       E->isAddressOperand())) {
      // C++ has "&Class::f", a pointer to a member function; Kern does
      // not (spec §3.1).
      error(E->getNameLoc(),
            "'" + Name + "' is a member function that is not static, which "
            "cannot be used as a value; a lambda can call it",
            E->getRange());
      return false;
    }
    return true;
  }
  if (const Decl *M = findObjectMember(R, E->getName())) {
    // "Base::m" in a member function: this->Base::m
    // ([class.mfct.non.static]/2).
    const RecordDecl *Self = implicitObjectClass();
    if (const auto *F = dyn_cast<FieldDecl>(M);
        F && !Unevaluated && Self && !inStaticMember() &&
        (Self == R || Self->derivesFrom(R))) {
      askField(const_cast<RecordDecl *>(F->getParent()),
               const_cast<FieldDecl *>(F));
      if (!F->getType() || !checkMemberAccess(R, F, F->getAccess(),
                                              E->getNameLoc(), Through, Self))
        return false;
      if (!checkUnambiguousBase(Self, Through, E->getLoc()))
        return false;
      N.Through = Through;
      return N.is(F, implicitMemberType(F, E->getNameLoc(), E->getRange()));
    }
    // "decltype(S::m)", "requires { S::m; }": an operand that is not
    // evaluated needs no object ([expr.prim.id.general]/3.3).
    if (const auto *F = dyn_cast<FieldDecl>(M); F && Unevaluated) {
      // In a member function it is still a member of *this.
      if (Self && !inStaticMember() &&
          !checkUnambiguousBase(Self, Through, E->getLoc()))
        return false;
      askField(const_cast<RecordDecl *>(F->getParent()),
               const_cast<FieldDecl *>(F));
      if (!F->getType() ||
          !checkMemberAccess(R, F, F->getAccess(), E->getNameLoc(), Through))
        return false;
      return N.is(F, F->getType());
    }
    error(E->getNameLoc(),
          "'" + Name + "' is a member that each object has; use it on an "
          "object, as in 'o." + E->getName() + "'",
          E->getRange());
    return false;
  }
  error(E->getNameLoc(),
        "'" + R->getQualifiedName() + "' has no static member '" +
            E->getName() + "'" + insteadOfMember(R, E->getName()),
        E->getRange());
  note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
  return false;
}

bool Sema::resolveName(EnumeratorExpr *E, Named &N) {
  QualType T = resolveType(E->getTypeRepr()).withoutConst();
  if (!T)
    return false;
  if (T->isRecord())
    return resolveStaticMember(E, T->getRecordDecl(), N);
  if (!T->isEnum()) {
    error(E->getNameLoc(),
          "'" + toString(T) + "' is not an enum or a class; '::' after the "
          "name of a type is for the names of an enum and the static "
          "members of a class",
          E->getRange());
    return false;
  }
  auto *D = const_cast<EnumDecl *>(T->getEnumDecl());
  completeEnum(D);
  const EnumeratorDecl *Name = D->findEnumerator(E->getName());
  if (!Name) {
    error(E->getNameLoc(),
          "'" + D->getName() + "' has no name '" + E->getName() + "'",
          E->getRange());
    note(D->getNameLoc(), "'" + D->getName() + "' is declared here");
    return false;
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
      return false;
    }
    error(E->getNameLoc(),
          "the value of '" + E->getName() + "' is not known yet here; a name "
          "of an enum can use the names before it",
          E->getRange());
    return false;
  }
  if (Name->isGuessed())
    return false; // reported where its value is written
  // Between the braces of its enum a name has the type the enum is
  // stored as, as in C++: "All = Flags::Read | Flags::Write".
  if (D == EnumBeingValued)
    T = D->getUnderlyingType();
  return N.is(Name, T);
}

void Sema::reportUsedWithoutBody() {
  for (auto [F, Loc] : UsedWithoutBody) {
    const RecordDecl *R = F->getParent();
    if (F->getDefinition() ||
        (R && Ctx.isDefinitionRejected(R->getName(), F->getName())))
      continue;
    const ModuleDecl *M = F->getOwningModule();
    std::string Name =
        "'" +
        (R                                   ? R->getQualifiedName() + "::"
         : M != CurModule && !M->isRoot() ? M->getNamespace().str() + "::"
                                             : std::string()) +
        (F->isConstructor()  ? std::string("constructor")
         : F->isDestructor() ? std::string("destructor")
                             : F->getName().str()) +
        "'";
    // A virtual function is used by the table of its class, which has no
    // place in the source.
    if (!Loc.isValid() && F->isVirtual()) {
      error(F->getNameLoc(),
            Name + " is never defined; a virtual function that is not pure "
                   "needs a definition, which the table of virtual functions "
                   "of its class refers to");
      continue;
    }
    error(Loc.isValid() ? Loc : F->getNameLoc(),
          Name + " is used but never defined; a function is defined in the "
                 "module that declares it");
    if (Loc.isValid())
      note(F->getNameLoc(), Name + " is declared here");
  }
  UsedWithoutBody.clear();
}
