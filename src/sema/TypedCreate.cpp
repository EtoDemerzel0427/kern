// How TypedChecker makes objects: "T{a, b}", "T(a)" and "{a, b}".

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

hir::Expr *TypedChecker::create(QualType T, InitListExpr *E) {
  if (!S.requireComplete(T, E))
    return nullptr;
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  if (!expand(Args))
    return nullptr;
  llvm::SmallVector<Expr *, 8> Slots;
  if (E->isDesignated()) {
    if (!S.placeDesignated(E, T.withoutConst(), Slots)) {
      standalone(E->getArgs());
      return fail("no such member");
    }
    Args = Slots;
  }
  return createFrom(T, Args, E->isParenthesized(), E);
}

Operand TypedChecker::createWritten(InitListExpr *E) {
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  const auto *B = llvm::dyn_cast_or_null<BuiltinTypeRepr>(E->getTypeRepr());
  if (!expand(Args))
    return {};
  if (!B || B->getBuiltinKind() != BuiltinTypeKind::Auto) {
    QualType T = S.resolveOrDeduceType(E->getTypeRepr(), Args,
                                       /*AllowAuto=*/false, E);
    return T ? typed(create(T, E), E) : invalid("no type");
  }
  // "auto(x)": of the type "auto y = x;" would have.
  if (Args.size() != 1) {
    S.error(E->getLoc(),
            "'auto(x)' makes a copy of one value, but " +
                llvm::Twine(Args.size()) + " were given",
            E->getRange());
    standalone(Args);
    return invalid("another number of values");
  }
  Operand O = settle(check(Args[0]));
  if (!O)
    return O;
  QualType T = O.type().withoutConst();
  if (T->isVoid()) {
    S.error(E->getLoc(), "cannot create a value of type 'void'");
    return invalid("a value of type void");
  }
  return typed(T->isRecord() ? createFrom(T, Args, E->isParenthesized(), E, {O})
                             : value(O.E),
               E);
}

void TypedChecker::standalone(llvm::ArrayRef<Expr *> Args) {
  for (Expr *E : Args) {
    if (auto *D = llvm::dyn_cast_or_null<DesignatedExpr>(E))
      E = D->getValue();
    if (InitListExpr *L = untypedList(E))
      standalone(L->getArgs());
    else if (E)
      settle(check(E));
  }
}

/// A value for a part of an object, a T.
hir::Expr *TypedChecker::element(Expr *E, QualType T) {
  Operand O;
  if (InitListExpr *L = untypedList(E))
    O = typed(fromList(T.getNonReferenceType().withoutConst(), L, true), E);
  else
    O = check(E);
  return initialize(O, T);
}

/// A T made of Args, null for a member that is skipped, for what E writes.
hir::Expr *TypedChecker::createFrom(QualType T, llvm::ArrayRef<Expr *> Args,
                                    bool Parenthesized, Expr *E,
                                    Operands Values) {
  T = T.withoutConst();
  // "T{{1, 2, 3}}" is what "= {1, 2, 3}" makes. Inside a "{...}" without a
  // type the inner one is for the first member.
  if (!untypedList(E) && Args.size() == 1)
    if (InitListExpr *Inner = untypedList(Args[0]);
        Inner && !(isa<InitListExpr>(E) &&
                   cast<InitListExpr>(E)->isDesignated()))
      return fromInnerList(T, Inner, E);
  if (!T->isRecord())
    return createValue(T, Args, Parenthesized, E);
  const RecordDecl *R = T->getRecordDecl();
  if (E != S.BaseInit && !S.requireConcrete(R, E->getLoc(), E->getRange()))
    return fail("an abstract class");

  if (Args.size() == 1 && Args[0] && !untypedList(Args[0]) &&
      !dependsOnHint(Args[0])) {
    if (Values.empty())
      Values.push_back(check(Args[0]));
    // The name of several functions waits for the parameter it is passed to.
    if (Values[0].K != Operand::Functions)
      Values[0] = settle(Values[0]);
    if (!Values[0])
      return nullptr;
    // "T(T(x))": the value is the object, made in its place. Not for a
    // base, whose object is not a whole one.
    const Operand &O = Values[0];
    if (O.isRecord() && O.type().getType() == T.getType() && !O.isPlace() &&
        !isa<hir::Cond>(O.E) && E != S.BaseInit)
      return O.E;
    if (const FunctionDecl *F = conversionTo(T, O))
      return value(throughFunction(O, F, T));
  }
  if (R->hasConstructors()) {
    if (!S.checkSettled(R, E->getLoc(), E->getRange()))
      return nullptr;
    if (Values.empty())
      for (Expr *Arg : Args)
        Values.push_back(check(Arg));
    return construct(T, Values, E);
  }
  return aggregate(T, Args, Values, E);
}

/// "T{{a, b}}"
hir::Expr *TypedChecker::fromInnerList(QualType T, InitListExpr *Inner,
                                       Expr *E) {
  if (S.takesList(T))
    return fromList(T, Inner, /*Nested=*/false);
  std::string Name = "'" + toString(T) + "'";
  if (S.stdTemplateName(T) == "initializer_list")
    S.error(E->getLoc(),
            "a 'std::initializer_list' only refers to its elements, which "
            "would be gone at the end of this expression; declare it, "
            "'std::initializer_list<T> x = {...};'",
            E->getRange());
  else
    S.error(Inner->getLoc(),
            "'T{{...}}' makes a container from a list of elements, and " +
                Name + " has no constructor that takes a "
                "'std::initializer_list'; write '" + toString(T) + "{...}'",
            Inner->getRange());
  standalone(Inner->getArgs());
  return fail("no constructor takes a list");
}

/// "int32_t{x}", "bool(x)", "void()": a T that is no class.
hir::Expr *TypedChecker::createValue(QualType T, llvm::ArrayRef<Expr *> Args,
                                     bool Parenthesized, Expr *E) {
  bool Valid = true;
  if (T->isVoid() && !Args.empty()) {
    S.error(E->getLoc(), "cannot create a value of type 'void'");
    Valid = false;
  } else if (Args.size() > 1) {
    S.error(Args[1]->getLoc(), "a value of type '" + toString(T) +
                                   "' is initialized from a single value");
    Valid = false;
  }
  if (!Valid) {
    standalone(Args);
    return fail("another number of values");
  }
  if (Args.empty()) // "lanes_{}": each element as if made without a value
    return make<hir::Simple>(T->isArray() ? hir::Kind::Default
                                          : hir::Kind::Zero,
                             T, E->getLoc());
  Operand O = settle(check(Args[0]), getRepresentation(T));
  if (!O)
    return nullptr;
  // "T(x)" is a cast.
  if (Parenthesized && !S.isImplicitlyConvertible(O.type(), T) &&
      isCastable(O.type().withoutConst(), T))
    return convertValue(value(O.E), T);
  return value(apply(O, convert(O, T, AnyFunctions)));
}

/// "Meters(f)": the conversion operator of f to a T, if a T is not made from
/// f directly. T is written out, so it need not be 'implicit'.
const FunctionDecl *TypedChecker::conversionTo(QualType T, const Operand &O) {
  const RecordDecl *R = T->getRecordDecl();
  if (!O.isRecord() || O.type()->getRecordDecl() == R)
    return nullptr;
  auto Converts = [&](QualType To) {
    return To && S.isImplicitlyConvertible(
                     O.type(), To.getNonReferenceType().withoutConst());
  };
  auto Takes = [&](const FunctionDecl *C) {
    return C->takesOneArgument() && Converts(C->getParams()[0]->getType());
  };
  auto Deduces = [&](const TemplateDecl *C) {
    return S.deduceConversion(C, O) != nullptr;
  };
  bool Direct =
      R->hasConstructors()
          ? llvm::any_of(R->getUsableConstructorTemplates(), Deduces) ||
                llvm::any_of(R->getUsableConstructors(), Takes)
          : !R->getFields().empty() && Converts(partType(R, 0));
  bool Ambiguous = false;
  return Direct ? nullptr : findFunction(O, T, AnyFunctions, Ambiguous);
}

/// The type of member I, or of each element of a std::array.
QualType TypedChecker::partType(const RecordDecl *R, size_t I) {
  if (const FieldDecl *Elements = R->getArrayStorage())
    return Elements->getType() ? Elements->getType()->getElementType()
                               : QualType();
  return memberFor(R, I)->getType();
}

/// The member that value I of "S{1, 2}" is for. If that is an anonymous
/// union, the value is for the union's first member, as in C++, where the
/// braces around it can be left out.
const FieldDecl *TypedChecker::memberFor(const RecordDecl *R, size_t I) {
  const FieldDecl *F = R->getFields()[I];
  while (const RecordDecl *Union = F->getAnonymousUnion()) {
    if (Union->getFields().empty())
      break;
    F = Union->getFields()[0];
  }
  return F;
}

/// A class without constructors: a value for each member, in order
/// ([dcl.init.aggr]). Values has the first one, if it was looked at.
hir::Expr *TypedChecker::aggregate(QualType T, llvm::ArrayRef<Expr *> Args,
                                   Operands &Values, Expr *E) {
  const RecordDecl *R = T->getRecordDecl();
  const auto *List = dyn_cast<InitListExpr>(E);
  // "T{x}" where x is itself a T copies or moves it, and "Shape{circle}" the
  // Shape that is part of the circle.
  if (Args.size() == 1 && !untypedList(Args[0]) &&
      !(List && List->isDesignated())) {
    Operand Whole = Values.empty() ? check(Args[0]) : Values[0];
    if (Whole.K != Operand::Functions &&
        (Whole.K != Operand::Number || !Whole.Plain))
      Whole = settle(Whole,
                     R->getFields().empty() ? QualType() : partType(R, 0));
    if (!Whole)
      return nullptr;
    if (Whole.isRecord() && Whole.type()->getRecordDecl()->derivesFrom(R))
      return newValue(Whole.type()->getRecordDecl() == R
                          ? Whole.E
                          : toBase(place(Whole.E), R),
                      Whole, ConversionSite::Initialization);
    Values.assign({Whole});
  }

  if (!S.isListable(T, Args, E)) {
    standalone(Args.drop_front(Values.size()));
    return fail("no list of members");
  }
  llvm::SmallVector<hir::Expr *, 8> Members;
  bool Valid = true;
  for (size_t I = 0; I != Args.size(); ++I) {
    // "{...}" is for the member as it is, also for an anonymous union.
    bool InUnion = Args[I] && !R->getArrayStorage() &&
                   R->getFields()[I]->getAnonymousUnion() &&
                   !untypedList(Args[I]);
    QualType Part = InUnion || R->getArrayStorage()
                        ? partType(R, I)
                        : R->getFields()[I]->getType();
    hir::Expr *Member = !Args[I] || !Part   ? nullptr
                        : I < Values.size() ? initialize(Values[I], Part)
                                            : element(Args[I], Part);
    if (Member && InUnion)
      Member = inUnions(memberFor(R, I), Member, R);
    Members.push_back(Member);
    Valid &= !Args[I] || Members.back();
  }
  if (!Valid || !S.canLeaveOut(T, Args, E))
    return nullptr;
  return make<hir::Aggregate>(R->getArrayStorage() ? hir::Kind::Array
                                                   : hir::Kind::Aggregate,
                              Out.list(Members), closingBraceOf(E), T,
                              E->getLoc());
}

hir::Expr *TypedChecker::construct(QualType T, Operands &Args, Expr *E) {
  const RecordDecl *R = T->getRecordDecl();
  Candidates C;
  C.As = Candidates::Constructor;
  C.Name = R->getName();
  C.Site = E;
  C.Made = R;
  for (FunctionDecl *F : R->getUsableConstructors())
    if (!S.isLeftToBase(F, R, Args.size()))
      C.Functions.push_back(F);
  // Those the compiler declared are not in that list.
  if (Args.size() == 1)
    for (FunctionDecl *F : {R->getCopyConstructor(), R->getMoveConstructor()})
      if (F && F->isImplicit())
        C.Functions.push_back(F);
  for (const TemplateDecl *CT : R->getUsableConstructorTemplates())
    C.Templates.push_back({CT, false});
  Choice Found = resolve(C, Args);
  if (!Found)
    return fail("no constructor fits");

  if (Found.F == R->getCopyConstructor() ||
      Found.F == R->getMoveConstructor()) {
    hir::Expr *From = Found.Args[0];
    // A value is made where the new object is, and nothing is copied.
    if (auto *Made = dyn_cast<hir::Temp>(From))
      return Made->Init;
    if (Found.F->isDefaulted() || Found.F->isImplicit())
      return make<hir::Copy>(From, Found.F == R->getMoveConstructor(),
                             E->getLoc());
  }
  auto *Made = make<hir::Construct>(S.constructorFor(R, Found.F),
                                    Out.list(Found.Args), T, E->getLoc());
  Made->Written = E;
  return Made;
}

hir::Expr *TypedChecker::fromList(QualType T, InitListExpr *E, bool Nested) {
  const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
  llvm::ArrayRef<Expr *> Elems = E->getArgs();
  if (!expand(Elems))
    return nullptr;
  if (!S.requireComplete(T, E))
    return nullptr;
  if (Nested && !S.takesList(T) &&
      S.stdTemplateName(T) != "initializer_list") {
    if (R && R->hasConstructors() && !Elems.empty()) {
      S.error(E->getLoc(),
              "a '{...}' without a type lists the elements of a container or "
              "the members of a class without constructors; to call a "
              "constructor of '" + toString(T) + "' write '" + toString(T) +
                  "{...}'",
              E->getRange());
      standalone(Elems);
      return fail("no constructor takes a list");
    }
    return create(T, E);
  }
  if (R && !R->hasConstructors() && R->getArrayStorage())
    return create(T, E);

  // The list itself, or the constructor that takes it.
  QualType ListTy = T;
  const FunctionDecl *Ctor = nullptr;
  Operands Values;
  if (S.stdTemplateName(T) != "initializer_list") {
    llvm::SmallVector<const FunctionDecl *, 2> Found;
    if (R)
      for (const FunctionDecl *F : R->getUsableConstructors())
        if (S.listConstructorElement(F))
          Found.push_back(F);
    if (Found.size() > 1) {
      // A list fits as well as its worst element does.
      for (Expr *Elem : Elems)
        Values.push_back(check(Elem));
      llvm::SmallVector<const FunctionDecl *, 2> Best;
      int BestRank = 4;
      for (const FunctionDecl *F : Found) {
        int Worst = 0;
        for (const Operand &O : Values) {
          if (O.K == Operand::List)
            continue;
          int Rank = convert(settle(O), S.listConstructorElement(F)).Rank;
          Worst = Rank < 0 ? 4 : std::max(Worst, Rank);
        }
        if (Worst < BestRank)
          Best.clear();
        if (Worst <= BestRank && Worst < 4) {
          Best.push_back(F);
          BestRank = Worst;
        }
      }
      if (Best.size() != 1) {
        explainList(T, E, Best.empty() ? Found : Best, !Best.empty());
        return fail("no constructor takes the list");
      }
      Found = std::move(Best);
    }
    if (Found.empty() || !S.checkMemberConstraint(Found[0], nullptr)) {
      explainList(T, E, Found, false);
      return fail("no constructor takes the list");
    }
    Ctor = Found[0];
    if (!S.checkMemberAccess(Ctor->getParent(), Ctor, Ctor->getAccess(),
                             E->getLoc(), R, R) ||
        !S.checkInherited(R, Ctor, E->getLoc(), E->getRange()))
      return nullptr;
    ListTy = Ctor->getParams()[0]->getType().getNonReferenceType()
                 .withoutConst();
  }
  QualType ElemTy = ListTy->getRecordDecl()->getTemplateArgs()[0].Ty;
  llvm::SmallVector<hir::Expr *, 8> Made;
  for (size_t I = 0; I != Elems.size(); ++I) {
    Made.push_back(I < Values.size() && Values[I].K != Operand::List
                       ? initialize(Values[I], ElemTy)
                       : element(Elems[I], ElemTy));
    if (!Made.back())
      return nullptr;
  }
  return make<hir::List>(Out.list(Made), ListTy, ElemTy,
                         S.constructorFor(R, Ctor), Ctor ? T : ListTy,
                         E->getLoc());
}
