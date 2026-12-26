// Class template argument deduction (spec §8.8, [over.match.class.deduct]):
// "Box b{3};" is a Box<int32_t>.
//
// Each way of making an object is written as a function template that takes
// the same arguments, a guide, and the call "Box(3)" chooses among them by
// the rules every call follows. What the guide that is chosen stands for the
// parameters of the class is the answer. Nothing is made from the class
// itself to find out.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

class Sema::ClassDeduction {
public:
  ClassDeduction(Sema &S, const TemplateDecl *T, llvm::ArrayRef<Expr *> Args,
                 const TypeRepr *Written, bool CopyInit)
      : S(S), Ctx(S.Ctx), T(T), Class(cast<RecordDecl>(T->getPattern())),
        Written(Written), Args(Args), CopyInit(CopyInit) {}

  QualType run();

private:
  using GuideKind = TemplateDecl::GuideKind;
  using ParamList = llvm::SmallVector<ParamDecl *, 4>;

  bool readArgs();
  Operand lookAt(TypedChecker &C, Expr *E);

  TemplateDecl *guide(ParamList &Params, const Decl *From,
                      llvm::ArrayRef<TemplateParam> Own = {},
                      Expr *Requires = nullptr, bool NamesParams = false,
                      TypeRepr *Count = nullptr);
  ParamDecl *param(const TypeRepr *Type, const Decl *From);
  void constructorGuides();
  void listGuides();
  void memberGuide();
  void arrayGuide(const FieldDecl *Elements);
  void copyGuide();

  const TypeRepr *inGuide(const TypeRepr *R);
  static const TypeRepr *listElement(const FunctionDecl *Ctor);
  bool isInitializerList() const {
    return T->getName() == "initializer_list" && T->getModule() &&
           T->getModule()->getName() == "std";
  }

  struct Way {
    TemplateDecl *Guide;
    bool Explicit;
  };
  bool choose(TypedChecker &C, bool WithExplicit);
  llvm::SmallVector<TemplateArg, 4> classArgs(const FunctionDecl *F);
  std::string named(const FunctionDecl *F);
  void explain();

  Sema &S;
  ASTContext &Ctx;
  const TemplateDecl *T;
  const RecordDecl *Class;
  const TypeRepr *Written;
  llvm::ArrayRef<Expr *> Args;
  bool CopyInit;
  /// "= {1, 2, 3}": only what takes a list of elements can be meant.
  bool IsList = false;
  /// "Box{.value = 1}": the members the values are for.
  llvm::SmallVector<llvm::StringRef, 4> Members;
  llvm::SmallVector<Expr *, 4> Values;
  Operands Given;

  llvm::SmallVector<Way, 4> Ways;
  /// A parameter names a type of the class.
  bool NamesMember = false;
  /// Those chosen, more than one if none is the best.
  llvm::SmallVector<const FunctionDecl *, 2> Found;
  /// Why the others are not possible.
  llvm::SmallVector<std::pair<const TemplateDecl *, std::string>, 4> Refused;
};

//===----------------------------------------------------------------------===//
// The arguments
//===----------------------------------------------------------------------===//

/// The value of E, as an argument of a call.
Operand Sema::ClassDeduction::lookAt(TypedChecker &C, Expr *E) {
  Operand O = C.check(E);
  bool Waits = O.K == Operand::Functions || (O.K == Operand::Number && O.Plain);
  return Waits ? O : C.settle(O);
}

bool Sema::ClassDeduction::readArgs() {
  auto Refuse = [&](const Expr *Arg, const char *What) {
    S.error(Arg->getLoc(),
            "the template arguments of '" + T->getName() +
                "' cannot be worked out from " + What + "; write them: '" +
                T->getName() + "<...>'",
            Arg->getRange());
    return false;
  };
  if (InitListExpr *List = Args.size() == 1 ? untypedList(Args[0]) : nullptr) {
    IsList = true;
    Args = List->getArgs();
    if (!S.expandArgs(Args))
      return false;
    for (Expr *Arg : Args)
      if (untypedList(Arg))
        return Refuse(Arg, "an element written '{...}'");
    return true;
  }
  for (Expr *Arg : Args) {
    if (const auto *D = dyn_cast<DesignatedExpr>(Arg)) {
      Members.push_back(D->getName());
      Values.push_back(D->getValue());
    }
    if (isa<PackExpansionExpr>(Arg))
      return Refuse(Arg, "a pack");
  }
  if (!Members.empty())
    Args = Values;
  return true;
}

//===----------------------------------------------------------------------===//
// The guides
//===----------------------------------------------------------------------===//

/// A type written in the class as the guide has it: "Box" alone is
/// "Box<T>" there.
const TypeRepr *Sema::ClassDeduction::inGuide(const TypeRepr *R) {
  auto Inner = [&](const TypeRepr *Old) {
    return const_cast<TypeRepr *>(inGuide(Old));
  };
  auto List = [&](llvm::ArrayRef<TypeRepr *> Old,
                  llvm::SmallVectorImpl<TypeRepr *> &New) {
    for (TypeRepr *P : Old)
      New.push_back(Inner(P));
    return Old != llvm::ArrayRef<TypeRepr *>(New);
  };
  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(R)) {
    TypeRepr *To = Inner(Ref->getReferent());
    return To == Ref->getReferent() ? R
                                    : Ctx.create<ReferenceTypeRepr>(
                                          To, Ref->isRValue(), R->getRange());
  }
  if (const auto *Ptr = dyn_cast<PointerTypeRepr>(R)) {
    TypeRepr *To = Inner(Ptr->getPointee());
    return To == Ptr->getPointee()
               ? R
               : Ctx.create<PointerTypeRepr>(To, R->isConst(), R->getRange());
  }
  if (const auto *X = dyn_cast<PackExpansionTypeRepr>(R)) {
    TypeRepr *Of = Inner(X->getPattern());
    return Of == X->getPattern() ? R
                                 : Ctx.create<PackExpansionTypeRepr>(
                                       Of, X->getPacks(), R->getRange());
  }
  if (const auto *Fn = dyn_cast<FunctionTypeRepr>(R)) {
    TypeRepr *Ret = Inner(Fn->getReturnType());
    llvm::SmallVector<TypeRepr *, 4> Params;
    return List(Fn->getParams(), Params) || Ret != Fn->getReturnType()
               ? Ctx.create<FunctionTypeRepr>(Ret,
                                              Ctx.copyArray<TypeRepr *>(Params),
                                              llvm::ArrayRef<llvm::StringRef>(),
                                              Fn->isVariadic(), R->getRange())
               : R;
  }
  const auto *Named = dyn_cast<NamedTypeRepr>(R);
  if (!Named || Named->getOuter() || !Named->getQualifier().empty())
    return R;
  if (Named->hasTemplateArgs()) {
    llvm::SmallVector<TypeRepr *, 4> New;
    return List(Named->getTemplateArgs(), New)
               ? Ctx.create<NamedTypeRepr>(Named->getName(), R->isConst(),
                                           R->getRange(), llvm::StringRef(),
                                           Ctx.copyArray<TypeRepr *>(New),
                                           /*HasTemplateArgs=*/true)
               : R;
  }
  llvm::StringRef Name = Named->getName();
  NamesMember |= Class->findAlias(Name) || Class->findNested(Name) ||
                 Class->findEnum(Name);
  if (Name != T->getName())
    return R;
  llvm::SmallVector<TypeRepr *, 4> Own;
  for (const TemplateParam &P : T->getParams()) {
    TypeRepr *Arg;
    if (P.ValueType)
      Arg = Ctx.create<ValueTypeRepr>(
          Ctx.create<DeclRefExpr>(P.Name, R->getRange()), R->getRange());
    else
      Arg = Ctx.create<NamedTypeRepr>(P.Name, /*IsConst=*/false, R->getRange());
    if (P.IsPack)
      Arg = Ctx.create<PackExpansionTypeRepr>(
          Arg, Ctx.copyArray<llvm::StringRef>({P.Name}), R->getRange());
    Own.push_back(Arg);
  }
  return Ctx.create<NamedTypeRepr>(Name, R->isConst(), R->getRange(),
                                   llvm::StringRef(),
                                   Ctx.copyArray<TypeRepr *>(Own),
                                   /*HasTemplateArgs=*/true);
}

/// A parameter of a guide, for what From says takes a value.
ParamDecl *Sema::ClassDeduction::param(const TypeRepr *Type, const Decl *From) {
  return Ctx.create<ParamDecl>(const_cast<TypeRepr *>(inGuide(Type)),
                               From->getName(), From->getNameLoc(),
                               From->getRange());
}

/// "template <the class's, Own> requires ... void Box(Params)". Count: what
/// the last parameter of the class is if nothing else says so.
TemplateDecl *Sema::ClassDeduction::guide(ParamList &Params, const Decl *From,
                                          llvm::ArrayRef<TemplateParam> Own,
                                          Expr *Requires, bool NamesParams,
                                          TypeRepr *Count) {
  llvm::SmallVector<TemplateParam, 4> All(T->getParams());
  if (Count)
    All.back().Default = Count;
  All.append(Own.begin(), Own.end());
  auto *F = Ctx.create<FunctionDecl>(
      Ctx.create<BuiltinTypeRepr>(BuiltinTypeKind::Void, /*IsConst=*/false,
                                  From->getRange()),
      T->getName(), From->getNameLoc(), Ctx.copyArray<ParamDecl *>(Params),
      /*Body=*/nullptr, /*IsExternC=*/false, /*IsVariadic=*/false,
      From->getRange());
  auto *G = Ctx.create<TemplateDecl>(T->getName(), From->getNameLoc(),
                                     Ctx.copyArray<TemplateParam>(All), F,
                                     From->getRange());
  G->setModule(T->getModule());
  G->setFile(T->getFile());
  G->setGuideFor(T, Own.empty() ? GuideKind::Constructor
                                : GuideKind::ConstructorTemplate);
  // What the class asks for, and what the constructor does.
  Expr *Both = T->getRequiresClause();
  if (Both && Requires)
    Both = Ctx.create<BinaryExpr>(BinaryOp::LogicalAnd, Both, Requires,
                                  Requires->getLoc(), Requires->getRange());
  G->setRequiresClause(Both ? Both : Requires);
  if (NamesParams)
    G->setClauseNamesParams();
  return G;
}

void Sema::ClassDeduction::constructorGuides() {
  auto Add = [&](const FunctionDecl *Ctor, llvm::ArrayRef<TemplateParam> Own,
                 Expr *Requires, bool NamesParams) {
    ParamList Params;
    for (const ParamDecl *P : Ctor->getParams()) {
      Params.push_back(param(P->getTypeRepr(), P));
      Params.back()->setDefaultArg(P->getDefaultArg());
      if (P->isPack())
        Params.back()->setPack(P->getPacks());
    }
    Ways.push_back({guide(Params, Ctor, Own, Requires, NamesParams),
                    !Ctor->isConverting()});
  };
  for (const FunctionDecl *Ctor : Class->getConstructors())
    Add(Ctor, {}, Ctor->getRequiresClause(), Ctor->getRequiresClause());
  for (const TemplateDecl *CT : Class->getConstructorTemplates())
    Add(cast<FunctionDecl>(CT->getPattern()), CT->getParams(),
        CT->getRequiresClause(), CT->clauseNamesParams());
}

/// T in "std::initializer_list<T>", "const std::initializer_list<T>&", the
/// only parameter of Ctor.
const TypeRepr *Sema::ClassDeduction::listElement(const FunctionDecl *Ctor) {
  if (!Ctor->takesOneArgument())
    return nullptr;
  const TypeRepr *P = Ctor->getParams()[0]->getTypeRepr();
  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(P))
    P = Ref->getReferent();
  const auto *Named = dyn_cast<NamedTypeRepr>(P);
  if (!Named || Named->getName() != "initializer_list" ||
      Named->getTemplateArgs().size() != 1 ||
      (!Named->getQualifier().empty() && Named->getQualifier() != "std"))
    return nullptr;
  return Named->getTemplateArgs()[0];
}

/// "std::vector v = {1, 2, 3};": each element against the type that the
/// elements of the list have.
void Sema::ClassDeduction::listGuides() {
  auto Add = [&](const TypeRepr *Element, const Decl *From,
                 llvm::ArrayRef<TemplateParam> Own, Expr *Requires,
                 bool Explicit) {
    ParamList Params;
    for (size_t I = 0; I != Args.size(); ++I)
      Params.push_back(param(Element, From));
    Ways.push_back({guide(Params, From, Own, Requires), Explicit});
  };
  for (const FunctionDecl *Ctor : Class->getConstructors())
    if (const TypeRepr *Element = listElement(Ctor))
      Add(Element, Ctor, {}, Ctor->getRequiresClause(), !Ctor->isConverting());
  for (const TemplateDecl *CT : Class->getConstructorTemplates()) {
    const auto *Ctor = cast<FunctionDecl>(CT->getPattern());
    if (const TypeRepr *Element = listElement(Ctor))
      Add(Element, Ctor, CT->getParams(), CT->getRequiresClause(),
          !Ctor->isConverting());
  }
  if (isInitializerList())
    Add(Ctx.create<NamedTypeRepr>(T->getParams()[0].Name, /*IsConst=*/false,
                                  T->getRange()),
        T, {}, nullptr, /*Explicit=*/false);
}

/// "std::array a = {1, 2, 3};": each value against the type of the elements,
/// and N is how many there are, as C++'s deduction guide for it says.
void Sema::ClassDeduction::arrayGuide(const FieldDecl *Elements) {
  const auto *Bound = dyn_cast<DeclRefExpr>(Elements->getBound());
  if (!Bound || Args.empty() || T->getParams().back().Name != Bound->getName())
    return;
  ParamList Params;
  for (size_t I = 0; I != Args.size(); ++I)
    Params.push_back(param(Elements->getTypeRepr(), Elements));
  llvm::SMRange At = Elements->getRange();
  auto *Count = Ctx.create<ValueTypeRepr>(
      Ctx.create<IntegerLiteral>(Ctx.copyString(llvm::utostr(Args.size())), At),
      At);
  Ways.push_back({guide(Params, T, {}, nullptr, false, Count), false});
}

/// A class without constructors is made from values for its first members, or
/// for those that are named; a pack that is the last member takes the rest
/// ([over.match.class.deduct]/1). A value that is for no member is left out:
/// what is wrong with it is said when the object is made.
void Sema::ClassDeduction::memberGuide() {
  ParamList Params;
  if (!Members.empty()) {
    Operands Used;
    for (auto [Name, Value] : llvm::zip(Members, Given)) {
      if (const FieldDecl *F = Class->findField(Name)) {
        Params.push_back(param(F->getTypeRepr(), F));
        Used.push_back(Value);
      }
    }
    Given = std::move(Used);
  } else {
    for (size_t I = 0;
         I != Class->getFields().size() && Params.size() != Args.size(); ++I) {
      const FieldDecl *F = TypedChecker::memberFor(Class, I);
      Params.push_back(param(F->getTypeRepr(), F));
      if (!F->isPack())
        continue;
      if (I + 1 != Class->getFields().size())
        return;
      Params.back()->setPack(F->getPacks());
      break;
    }
    if (Params.empty() || !Params.back()->isPack())
      Given.truncate(Params.size());
  }
  Ways.push_back({guide(Params, T), false});
}

/// "Box{b}" with b a Box<int32_t> is a copy of b.
void Sema::ClassDeduction::copyGuide() {
  ParamList Params{param(
      Ctx.create<NamedTypeRepr>(T->getName(), /*IsConst=*/false, T->getRange()),
      T)};
  TemplateDecl *Copy = guide(Params, T);
  Copy->setGuideFor(T, GuideKind::Copy);
  Ways.push_back({Copy, false});
}

//===----------------------------------------------------------------------===//
// The choice
//===----------------------------------------------------------------------===//

bool Sema::ClassDeduction::choose(TypedChecker &C, bool WithExplicit) {
  TypedChecker::Candidates Possible;
  Possible.Name = T->getName();
  Refused.clear();
  llvm::SMLoc Loc = Written->getRange().Start;
  for (const Way &W : Ways) {
    if (W.Explicit && !WithExplicit)
      continue;
    TemplateCall Call;
    Call.Loc = Call.NameLoc = Loc;
    Call.Range = Call.NameRange = Written->getRange();
    Call.Args = Given;
    llvm::SmallVector<TemplateArg, 2> Deduced;
    DeductionFailure Failure;
    if (!S.findCallTemplateArgs(W.Guide, Call, /*Quiet=*/true, Deduced,
                                Failure)) {
      if (Failure.Reported)
        return true;
      Refused.push_back({W.Guide, std::move(Failure.Message)});
    } else if (FunctionDecl *F =
                   S.signatureOfGuide(W.Guide, Deduced, Loc, NamesMember)) {
      Possible.Functions.push_back(F);
    }
  }
  TypedChecker::Choice Result;
  Operands Copy = Given;
  C.compare(Possible, Copy, Result);
  if (Result)
    Found.push_back(Result.F);
  else if (Result.K == TypedChecker::Choice::Ambiguous)
    for (const TypedChecker::Candidate &F : Result.All)
      if (F.Reached == TypedChecker::Stage::Fits)
        Found.push_back(F.F);
  return !Found.empty();
}

/// What F, made from a guide, has for the parameters of the class, as an
/// instance of the class keeps them.
llvm::SmallVector<TemplateArg, 4>
Sema::ClassDeduction::classArgs(const FunctionDecl *F) {
  const TemplateDecl *G = F->getTemplate();
  auto ByParam = argsByParam(G->getParams(), F->getTemplateArgs());
  llvm::SmallVector<TemplateArg, 4> Out;
  size_t Count = T->getParams().size();
  for (size_t I = 0; I != Count; ++I) {
    if (T->getParams()[I].IsPack && I + 1 != Count)
      Out.push_back(TemplateArg::value(
          Ctx.getBuiltinType(BuiltinTypeKind::Size), ByParam[I].size()));
    llvm::append_range(Out, ByParam[I]);
  }
  return Out;
}

std::string Sema::ClassDeduction::named(const FunctionDecl *F) {
  std::string Out = "'" + T->getName().str() + "<";
  auto ByParam =
      argsByParam(F->getTemplate()->getParams(), F->getTemplateArgs());
  for (size_t I = 0; I != T->getParams().size(); ++I)
    for (const TemplateArg &Arg : ByParam[I])
      Out += (Out.back() == '<' ? "" : ", ") + toString(Arg);
  return Out + ">'";
}

void Sema::ClassDeduction::explain() {
  llvm::SMLoc Loc = Written->getRange().Start;
  std::string Name = "'" + T->getName().str() + "'";
  std::string Write = "'" + T->getName().str() + "<...>'";
  if (!Found.empty()) {
    S.error(Loc,
            Name + " could be " + named(Found[0]) + " or " + named(Found[1]) +
                " here; write the template arguments",
            Written->getRange());
  } else if (Args.empty()) {
    S.error(Loc,
            Name +
                " is a class template, and there are no values here to "
                "work out which one from; write its template arguments: " +
                Write,
            Written->getRange());
  } else {
    S.error(Loc,
            "the template arguments of " + Name +
                " cannot be worked out from " +
                (Args.size() == 1 ? "this value" : "these values") +
                "; write them: " + Write,
            Written->getRange());
    // Of a class with many constructors the list would say little.
    llvm::erase_if(Refused, [&](const auto &R) {
      return R.first->getNameLoc() == T->getNameLoc();
    });
    if (Refused.size() <= 3)
      for (auto &[G, Why] : Refused)
        S.note(G->getNameLoc(), "not with this constructor: " +
                                    llvm::StringRef(Why).split(';').first);
  }
  S.note(T->getNameLoc(), Name + " is declared here");
}

QualType Sema::ClassDeduction::run() {
  if (!readArgs())
    return {};
  // The values first: their types are what there is to go by.
  TypedChecker C(S, S.typedBody());
  bool Valid = true;
  for (Expr *Arg : Args) {
    Given.push_back(lookAt(C, Arg));
    Valid &= bool(Given.back());
  }
  if (!Valid) {
    C.finish(nullptr);
    return {};
  }

  if (const FieldDecl *Elements = Class->getArrayStorage();
      Elements && !Class->hasConstructors()) {
    arrayGuide(Elements);
  } else if (Class->hasConstructors() || isInitializerList()) {
    if (IsList)
      listGuides();
    // With no constructor for a list, the class is worked out all the same,
    // for what is said about it.
    if (Ways.empty() && Members.empty())
      constructorGuides();
  } else if (!Class->isUnion() || !Members.empty()) {
    memberGuide();
  }
  if (!IsList && Members.empty())
    copyGuide();

  // "Box b = 3;" goes through what is 'implicit'. If that leaves nothing, the
  // class is worked out all the same, for what is said about it.
  if (!(CopyInit && !IsList && choose(C, /*WithExplicit=*/false)))
    choose(C, /*WithExplicit=*/true);
  // That the constructor is ambiguous can be said once the class is known.
  if (Found.empty() || llvm::any_of(Found, [&](const FunctionDecl *F) {
        return classArgs(F) != classArgs(Found[0]);
      })) {
    explain();
    return {};
  }
  return S.instantiateClass(T, classArgs(Found[0]), Written->getRange().Start);
}

QualType Sema::deduceClassTemplate(const TemplateDecl *T,
                                   llvm::ArrayRef<Expr *> Args,
                                   const TypeRepr *Written, bool CopyInit) {
  return ClassDeduction(*this, T, Args, Written, CopyInit).run();
}
