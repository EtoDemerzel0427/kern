#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "llvm/ADT/Sequence.h"
#include "llvm/ADT/StringExtras.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// "{a, b}" with no type in front of it.
InitListExpr *untypedList(Expr *E) {
  auto *L = dyn_cast<InitListExpr>(E);
  return L && L->isBracedList() ? L : nullptr;
}

/// Whether F takes one argument, an object of class R.
bool takesOwnClass(const FunctionDecl *F, const RecordDecl *R) {
  if (!F->takesOneArgument() || !F->getParams()[0]->getType())
    return false;
  QualType P = F->getParams()[0]->getType().getNonReferenceType();
  return P->isRecord() && P->getRecordDecl() == R;
}

Category categoryOf(QualType Returned) {
  if (!Returned->isReference())
    return Category::Value;
  return Returned->isRValueReference() ? Category::Given : Category::Place;
}

/// The operator "a += b" computes with.
BinaryOp operationOf(BinaryOp Op) {
  switch (Op) {
  case BinaryOp::MulAssign: return BinaryOp::Mul;
  case BinaryOp::DivAssign: return BinaryOp::Div;
  case BinaryOp::RemAssign: return BinaryOp::Rem;
  case BinaryOp::AddAssign: return BinaryOp::Add;
  case BinaryOp::SubAssign: return BinaryOp::Sub;
  case BinaryOp::ShlAssign: return BinaryOp::Shl;
  case BinaryOp::ShrAssign: return BinaryOp::Shr;
  case BinaryOp::AndAssign: return BinaryOp::BitAnd;
  case BinaryOp::XorAssign: return BinaryOp::BitXor;
  case BinaryOp::OrAssign: return BinaryOp::BitOr;
  default: llvm_unreachable("not a compound assignment");
  }
}

} // namespace

Expr *kern::withoutParens(Expr *E) {
  while (auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  return E;
}

//===----------------------------------------------------------------------===//
// Full expressions
//===----------------------------------------------------------------------===//

hir::Expr *TypedChecker::discarded(Expr *E) {
  hir::Expr *H = adapt(check(E), {});
  if (!H)
    return nullptr;
  // An object is made even if nobody wants it; a number is read.
  return H->Ty->isRecord() ? place(H) : value(H);
}

hir::Expr *TypedChecker::condition(Expr *E) {
  Operand O = settle(check(E));
  if (!O)
    return nullptr;
  QualType T = O.type();
  if (T->isBool() || boolOperator(O))
    return toBool(O);
  S.error(E->getLoc(),
          "a condition must have type 'bool', not '" + toString(T) + "'" +
              (T->isPointer()   ? "; compare it with nullptr"
               : T->isInteger() ? "; compare it with 0"
                                : ""),
          E->getRange());
  return nullptr;
}

hir::Expr *TypedChecker::initializer(Expr *E, QualType T) {
  return initialize(check(E), T);
}

hir::Expr *TypedChecker::created(InitListExpr *E, QualType T) {
  if (S.Body->immediateOf(E))
    return adapt(check(E), {});
  return create(T, E);
}

hir::Expr *TypedChecker::constant(Expr *E, QualType T,
                                  const FunctionDecl *Through) {
  if (T->isVoid())
    return discarded(E);
  if (Through)
    return throughFunction(
        settle(check(E), Through->isConstructor()
                             ? Through->getParams()[0]->getType()
                             : QualType()),
        Through, T.getNonReferenceType());
  // "T x{a}", which is written nowhere as an expression.
  if (auto *L = dyn_cast<InitListExpr>(E);
      L && !L->getTypeRepr() && !L->isBracedList())
    return create(T, L);
  return initialize(check(E), T);
}

hir::Expr *TypedChecker::returned(Expr *E, QualType T) {
  Operand O = check(E);
  if (T->isVoid())
    return adapt(O, {});
  // "return local;" moves: the variable is about to be destroyed.
  if (T->isRecord() && O.isRecord() && isa<DeclRefExpr>(withoutParens(E)))
    if (auto *L = dyn_cast<hir::Local>(O.E); L && !L->Ty.isConst()) {
      QualType Declared;
      if (const auto *P = dyn_cast<ParamDecl>(L->D))
        Declared = P->getType();
      else if (const auto *V = dyn_cast<VarDecl>(L->D);
               V && !V->isStaticLocal() && !V->getBoundTo())
        Declared = S.varType(V);
      if (Declared &&
          (!Declared->isReference() || Declared->isRValueReference()))
        L->Cat = Category::Given;
    }
  return initialize(O, T, ConversionSite::Return);
}

//===----------------------------------------------------------------------===//
// Operands
//===----------------------------------------------------------------------===//

hir::Expr *TypedChecker::adapt(const Operand &O, QualType Want) {
  if (Want)
    Want = Want.getNonReferenceType();
  switch (O.K) {
  case Operand::Invalid:
    return nullptr;
  case Operand::Typed:
    return O.E;
  case Operand::List:
    if (!Want)
      return fail("a list with no type");
    return fromList(Want.withoutConst(), cast<InitListExpr>(O.Syntax),
                    /*Nested=*/false);
  case Operand::Functions:
    if (Want && Want->isFunctionPointer())
      for (const FunctionDecl *F : O.Overloads)
        if (S.functionTypeOf(F) == Want->getPointee().withoutConst())
          return functionValue(F, O.Syntax->getLoc());
    explainFunctions(O, Want);
    return fail("the name of several functions");
  case Operand::Number:
    break;
  }
  QualType T = S.literalHint(Want);
  T = T && T->isInteger() ? T.withoutConst() : Ctx.getInt32Type();
  unsigned Width = T->getIntegerWidth();
  for (hir::Expr *N : O.Open) {
    N->Ty = T;
    // "-128" fits where 128 does not.
    const auto *Minus = dyn_cast<hir::Unary>(N);
    bool Negated = Minus && Minus->Op == UnaryOp::Minus;
    const auto *L = dyn_cast<hir::Int>(Negated ? Minus->X : N);
    if (!L)
      continue;
    uint64_t Max = T->isSignedInteger()
                       ? (uint64_t(1) << (Width - 1)) - (Negated ? 0 : 1)
                   : Negated ? 0
                             : ~uint64_t(0) >> (64 - Width);
    // (The literal itself comes before the '-' and is looked at with it.)
    bool Signed = !Negated && llvm::any_of(O.Open, [&](const hir::Expr *P) {
      const auto *U = dyn_cast<hir::Unary>(P);
      return U && U->Op == UnaryOp::Minus && U->X == L;
    });
    if (!Signed && L->Value > Max) {
      // As it is written, "1'000".
      llvm::StringRef Text(L->Loc.getPointer(), 80);
      Text = Text.take_while(
          [](char C) { return llvm::isAlnum(C) || C == '\''; });
      std::string Shown = "literal " + (Negated ? "-" + Text : Text).str() +
                          " does not fit in '" + toString(T) + "'";
      if (!Want || !S.literalHint(Want)->isInteger())
        Shown += ", the type of an integer literal when nothing else decides "
                 "it; name the type, e.g. 'int64_t(" + Text.str() + ")'";
      S.error(L->Loc, Shown,
              llvm::SMRange(L->Loc, llvm::SMLoc::getFromPointer(Text.end())));
      return fail("a literal that does not fit");
    }
  }
  return O.E;
}

TypedChecker::Facts::Facts(TypedChecker &C, llvm::ArrayRef<Operand> Ops)
    : In(C.S.Body) {
  Seen.setOverlay(C.S.Body);
  for (const Operand &O : Ops) {
    // "p->f()" and 'this' have no expression that is the object.
    Expr *E = O.Syntax ? O.Syntax
                       : C.Ctx.create<ObjectArgExpr>(nullptr, llvm::SMRange());
    Args.push_back(E);
    if (O.K != Operand::Typed && O.K != Operand::Number)
      continue;
    // A number is an int32_t here, unless the call says otherwise.
    Seen.setType(E, O.type() ? O.type() : C.Ctx.getInt32Type(), O.isLValue());
    if (O.isPlace() && !O.isLValue())
      Seen.setXValue(E);
  }
  C.S.Body = &Seen;
}

//===----------------------------------------------------------------------===//
// Places and values
//===----------------------------------------------------------------------===//

hir::Expr *TypedChecker::value(hir::Expr *E) {
  if (!E || !E->isPlace())
    return E;
  if (auto *T = dyn_cast<hir::Temp>(E)) // made only to be named
    return T->Init;
  if (E->Ty->isRecord()) // a const object cannot be moved from
    return make<hir::Copy>(E, E->Cat == Category::Given && !E->Ty.isConst(),
                           E->Loc);
  // Reading what was chosen is choosing what to read.
  if (auto *C = dyn_cast<hir::Cond>(E))
    return make<hir::Cond>(C->If, value(C->Then), value(C->Else),
                           C->Ty.withoutConst(), Category::Value, C->Loc);
  return make<hir::Read>(E, E->Loc);
}

hir::Expr *TypedChecker::place(hir::Expr *E) {
  return !E || E->isPlace() ? E : make<hir::Temp>(E, E->Loc);
}

hir::Expr *TypedChecker::toBase(hir::Expr *Place, const RecordDecl *Base) {
  if (!Place || !Base || Place->Ty->getRecordDecl() == Base)
    return Place;
  QualType T = Base->getType();
  return make<hir::Base>(Place, Place->Ty.isConst() ? T.withConst() : T,
                         Place->Loc);
}

hir::Expr *TypedChecker::field(hir::Expr *Object, const FieldDecl *F,
                               llvm::SMLoc Loc) {
  bool Const = Object->Ty.isConst();
  Object = toBase(Object, F->getParent());
  // What a reference member names has nothing to do with this object.
  if (F->getType()->isReference())
    return make<hir::Field>(Object, F, F->getType()->getReferent(),
                            Category::Place, Loc);
  // The storage of std::array stands for its first element.
  QualType T = getBaseElementType(F->getType());
  return make<hir::Field>(Object, F,
                          Const && !F->isMutable() ? T.withConst() : T,
                          Object->Cat, Loc);
}

hir::Expr *TypedChecker::convertValue(hir::Expr *V, QualType To,
                                      llvm::SMLoc Loc) {
  if (!V || V->Ty.getType() == To.getType())
    return V;
  return make<hir::Convert>(V, To.withoutConst(), Loc.isValid() ? Loc : V->Loc);
}

hir::Expr *TypedChecker::variable(const Decl *D, QualType T, llvm::SMLoc Loc) {
  const auto *V = dyn_cast<VarDecl>(D);
  if (V && V->isStaticLocal()) {
    // One of an enclosing function, if this is a lambda.
    const ClosureInfo *C = S.currentClosure();
    if (V->getBoundTo()) {
      const BindingInfo *B = C ? C->findStaticBinding(V) : nullptr;
      if (!B)
        B = S.Body->var(V).Binding;
      return B ? bound(*B, Loc) : fail("a name bound to nothing");
    }
    const StaticLocalRef *Found = C ? C->findStatic(V) : nullptr;
    if (!Found)
      Found = Out.staticLocal(V);
    return make<hir::Static>(Found, T, Loc);
  }
  QualType Declared = T;
  if (V)
    Declared = S.Body->var(V).Ty;
  else if (const auto *P = dyn_cast<ParamDecl>(D))
    Declared = P->getType();
  if (!Declared)
    return fail("a variable without a type");
  return make<hir::Local>(D, Declared, T, Loc);
}

hir::Expr *TypedChecker::bound(const BindingInfo &B, llvm::SMLoc Loc) {
  const VarDecl *Object = B.Name->getBoundTo();
  const ClosureInfo *C = S.currentClosure();
  const StaticLocalRef *Outer = C ? C->findStatic(Object) : nullptr;
  QualType T = Outer ? Outer->Ty : S.Body->var(Object).Ty;
  hir::Expr *E = variable(Object, T.getNonReferenceType(), Loc);
  if (!E)
    return nullptr;
  E = field(toBase(E, B.Field->getParent()), B.Field, Loc);
  // The storage of std::array names its first element.
  if (!E || B.Element == 0)
    return E;
  QualType Elem = B.Ty.getNonReferenceType();
  return make<hir::Index>(
      make<hir::AddrOf>(E, Ctx.getPointerType(Elem), Loc),
      make<hir::Int>(B.Element, Ctx.getBuiltinType(BuiltinTypeKind::Int64),
                     Loc),
      Loc);
}

hir::Expr *TypedChecker::thisPointer(const Expr *E) {
  QualType T = S.implicitObjectType();
  if (!T || S.inStaticMember())
    return fail("no object here");
  return make<hir::This>(E, Ctx.getPointerType(T), E->getLoc());
}

hir::Expr *TypedChecker::thisObject(const Expr *E) {
  hir::Expr *This = thisPointer(E);
  return This ? make<hir::Deref>(This, E->getLoc()) : nullptr;
}

//===----------------------------------------------------------------------===//
// Conversions
//===----------------------------------------------------------------------===//

TypedChecker::Conversion TypedChecker::convert(const Operand &From, QualType To,
                                               FunctionUse Use) {
  Conversion C;
  C.To = To;
  QualType Ty = From.type();
  if (!Ty || !To)
    return C;
  auto Is = [&](Conversion::Kind K, int Rank) {
    C.K = K;
    C.Rank = Rank;
  };
  auto Through = [&](QualType Target, Conversion::Kind K) {
    if (Use == NoFunctions)
      return;
    bool Ambiguous = false;
    C.Through = findFunction(From, Target, Use, Ambiguous);
    if (C.Through)
      Is(K, 3);
    else if (Ambiguous)
      Is(Conversion::Ambiguous, 3);
  };

  if (!To->isReference()) {
    if (Ty->isPointer() && To->isPointer()) {
      // A class pointer to void* is worse than to any of its bases.
      QualType Pointee = To->getPointee();
      C.Up = Pointee->isVoid() && Ty->getPointee()->isRecord()
                 ? 1 << 20
                 : std::max(Sema::baseDistance(Ty->getPointee(), Pointee), 0);
    }
    if (S.isImplicitlyConvertible(Ty, To))
      Is(Conversion::Value, Ty.getType() == To.getType() ? 0 : 2);
    else
      Through(To, Conversion::Value);
    return C;
  }

  // A reference ([dcl.init.ref]): to the object, or to its base.
  QualType Referent = To->getReferent();
  bool Takes = To->isRValueReference() ? !From.isLValue()
                                       : Referent.isConst() || From.isLValue();
  bool Same = Ty.getType() == Referent.getType();
  C.Up = std::max(Sema::baseDistance(Ty, Referent), 0);
  if (Same || C.Up) {
    if (!Takes || (Ty.isConst() && !Referent.isConst()))
      return C;
    // "T&" fits an object that is not const better than "const T&".
    bool Adds = Same && Referent.isConst() && !To->isRValueReference() &&
                !(From.isLValue() && Ty.isConst());
    Is(Conversion::Bind, !Same ? 2 : Adds ? 1 : 0);
  } else if (To->isRValueReference() || Referent.isConst()) {
    if (S.isImplicitlyConvertible(Ty, Referent)) {
      Is(Conversion::BindTemporary, 2);
    } else {
      Through(Referent.withoutConst(), Conversion::BindTemporary);
      // "T&& r = o;" where o gives out a T that is still in use.
      if (C.Through && To->isRValueReference() && C.Through->isConversion())
        if (QualType Gives = C.Through->getReturnType();
            categoryOf(Gives) == Category::Place &&
            Gives->getReferent().getType() == Referent.getType()) {
          C.Through = nullptr;
          Is(Conversion::None, -1);
          return C;
        }
    }
  } else if (Use != NoFunctions) {
    if ((C.Through = findReferenceFunction(From, Referent)))
      Is(Conversion::Bind, 3);
  }
  // A "T&&" binds a temporary made for it better than a "const T&".
  if (C.Rank >= 2)
    C.Ref = To->isRValueReference() || !Referent.isConst() ? 1 : 2;
  return C;
}

hir::Expr *TypedChecker::apply(const Operand &From, const Conversion &C,
                               ConversionSite Site) {
  if (!From)
    return nullptr;
  if (!C || C.K == Conversion::Ambiguous || slices(From, C.To)) {
    explain(From, C, Site);
    return fail("no conversion");
  }
  QualType Target = C.To.getNonReferenceType();
  // Through a consteval function: computed already.
  const ConstValue *V =
      From.Syntax && C.K != Conversion::Bind
          ? S.Body->convertedImmediateOf(From.Syntax)
          : nullptr;
  hir::Expr *E = V ? make<hir::Const>(V, Target.withoutConst(),
                                      Category::Value, From.E->Loc)
                 : C.Through ? throughFunction(From, C.Through, Target)
                             : From.E;
  if (!E || !onlyOneBase(E->Ty, Target, From.E->Loc))
    return nullptr;
  switch (C.K) {
  case Conversion::None:
  case Conversion::Ambiguous:
    break;
  case Conversion::Value:
    return convertValue(Site == ConversionSite::Assignment
                            ? value(E)
                            : newValue(E, From, Site),
                        Target,
                        From.Syntax ? From.Syntax->getLoc() : llvm::SMLoc());
  case Conversion::Bind:
    return Target->isRecord() ? toBase(place(E), Target->getRecordDecl())
                              : place(E);
  case Conversion::BindTemporary:
    return place(C.Through ? E : convertValue(value(E), Target));
  }
  llvm_unreachable("no such conversion is applied");
}

bool TypedChecker::onlyOneBase(QualType From, QualType To, llvm::SMLoc Loc) {
  if (From->isPointer() && To->isPointer()) {
    From = From->getPointee();
    To = To->getPointee();
  }
  return !From->isRecord() || !To->isRecord() ||
         S.checkUnambiguousBase(From->getRecordDecl(), To->getRecordDecl(),
                                Loc);
}

hir::Expr *TypedChecker::newValue(hir::Expr *E, const Operand &Of,
                                  ConversionSite Site) {
  // A temporary is made where the new object is wanted.
  if (E && E->Ty->isRecord() && E->isPlace() && !isa<hir::Temp>(E)) {
    bool Moves = E->Cat == Category::Given && !E->Ty.isConst();
    if (!S.checkCopyOrMove(E->Ty,
                           Moves ? Sema::InitSource::Move
                                 : Sema::InitSource::Copy,
                           Site, Of.Syntax->getLoc(), Of.Syntax->getRange()))
      return nullptr;
    // "std::move(x)" is where it happens, not x.
    return make<hir::Copy>(E, Moves, Of.Syntax->getLoc());
  }
  return value(E);
}

hir::Expr *TypedChecker::initialize(const Operand &From, QualType To,
                                    ConversionSite Site) {
  Operand O = settle(From, To);
  return O ? apply(O, convert(O, To), Site) : nullptr;
}

const FunctionDecl *TypedChecker::findFunction(const Operand &From, QualType To,
                                               FunctionUse Use,
                                               bool &Ambiguous) {
  QualType Ty = From.type();
  if (Ty.getType() == To.getType())
    return nullptr;
  // How well From fits what the function is called with, and then how well
  // what it gives fits To.
  struct Candidate {
    const FunctionDecl *F;
    int Object, Rank;
  };
  llvm::SmallVector<Candidate, 4> Found;
  auto Consider = [&](const FunctionDecl *F, int Object, int Rank) {
    if (Rank >= 0 && F->getReturnType() && S.checkMemberConstraint(F, nullptr))
      Found.push_back({F, Object, Rank});
  };
  if (To->isRecord()) {
    const RecordDecl *R = To->getRecordDecl();
    // One conversion through a function at a time (spec §5.2).
    auto Constructor = [&](const FunctionDecl *F) {
      Consider(F, 0, convert(From, F->getParams()[0]->getType(), NoFunctions)
                         .Rank);
    };
    for (const FunctionDecl *F : R->getConstructors())
      if (F->isConverting())
        Constructor(F);
    for (const TemplateDecl *T : R->getConstructorTemplates())
      if (cast<FunctionDecl>(T->getPattern())->isConverting()) {
        const FunctionDecl *F;
        {
          Facts Known(*this, From);
          F = S.deduceConversion(T, Known.Args[0]);
        }
        if (F)
          Constructor(F);
      }
  }
  if (Ty->isRecord())
    for (const FunctionDecl *F : Ty->getRecordDecl()->getMethods()) {
      if (!F->isConversion() || !F->getReturnType() ||
          !(F->isConverting() || Use == AnyFunctions) ||
          !F->acceptsObject(Ty.isConst(), !From.isLValue()))
        continue;
      int Object = !Ty.isConst() && F->takesConstObject() ? 1 : 0;
      QualType Gives = F->getReturnType().getNonReferenceType();
      if (Gives.getType() == To.getType())
        Consider(F, Object, 0);
      else if (!To->isRecord() && S.isImplicitlyConvertible(Gives, To))
        Consider(F, Object, 2);
    }
  auto Beats = [&](const Candidate &A, const Candidate &B) {
    if (A.F->isConversion() && B.F->isConversion() && A.Object != B.Object)
      return A.Object < B.Object;
    return A.Rank != B.Rank ? A.Rank < B.Rank : S.winsTie(A.F, B.F);
  };
  for (const Candidate &C : Found)
    if (llvm::all_of(Found, [&](const Candidate &Other) {
          return &Other == &C || Beats(C, Other);
        }))
      return C.F;
  Ambiguous = !Found.empty();
  return nullptr;
}

const FunctionDecl *
TypedChecker::findReferenceFunction(const Operand &From, QualType To) {
  const FunctionDecl *Best = nullptr;
  if (!From.isRecord())
    return Best;
  bool Const = From.type().isConst();
  for (const FunctionDecl *F : From.type()->getRecordDecl()->getMethods()) {
    if (!F->isConversion() || !F->isConverting() || !F->getReturnType() ||
        categoryOf(F->getReturnType()) != Category::Place ||
        !F->acceptsObject(Const, !From.isLValue()))
      continue;
    QualType Gives = F->getReturnType()->getReferent();
    if (Gives.getType() != To.getType() || (Gives.isConst() && !To.isConst()) ||
        !S.checkMemberConstraint(F, nullptr))
      continue;
    if (!Best || (Best->takesConstObject() && !F->takesConstObject()))
      Best = F;
  }
  return Best;
}

hir::Expr *TypedChecker::throughFunction(const Operand &From,
                                         const FunctionDecl *F, QualType To) {
  if (!From)
    return nullptr;
  llvm::SMLoc Loc = From.Syntax ? From.Syntax->getLoc() : From.E->Loc;
  if (!S.checkMemberAccess(F->getParent(), F, F->getAccess(), Loc) ||
      S.rejectDeleted(F, Loc,
                      From.Syntax ? From.Syntax->getRange() : llvm::SMRange()))
    return nullptr;
  if (F->isConstructor()) {
    hir::Expr *Arg =
        apply(From, convert(From, F->getParams()[0]->getType(), NoFunctions),
              ConversionSite::Argument);
    return Arg ? make<hir::Construct>(F, Out.list(Arg), To.withoutConst(), Loc)
               : nullptr;
  }
  hir::Expr *Made = callOn(F, From.E, From.Syntax);
  if (!Made || Made->Ty.getType() == To.getType())
    return Made;
  return convertValue(value(Made), To);
}

const FunctionDecl *TypedChecker::boolOperator(const Operand &O) {
  bool Ambiguous = false;
  const FunctionDecl *F =
      O.isRecord() ? findFunction(O, Ctx.getBoolType(), AnyFunctions, Ambiguous)
                   : nullptr;
  // Only "operator bool": what converts to a number is no condition.
  return F && F->getReturnType().getNonReferenceType()->isBool() ? F : nullptr;
}

hir::Expr *TypedChecker::toBool(const Operand &From) {
  Operand O = settle(From);
  if (!O)
    return nullptr;
  if (O.type()->isBool())
    return value(O.E);
  const FunctionDecl *F = boolOperator(O);
  return F ? value(throughFunction(O, F, Ctx.getBoolType()))
           : fail("a condition that is not a bool");
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

bool TypedChecker::instantiate(Candidates &C, Operands &Args) {
  if (C.Templates.empty())
    return true;
  // "max<int64_t>(a, 1)" has nothing to work out: the arguments wait for
  // the parameters.
  bool Only = C.Templates.size() == 1 && C.Functions.empty() &&
              C.As != Candidates::Operator;
  llvm::ArrayRef<TemplateParam> Params = C.Templates[0].first->getParams();
  bool Complete = Only && !C.Written.empty() &&
                  C.Written.size() == Params.size() &&
                  llvm::none_of(Params, [](const TemplateParam &P) {
                    return P.IsPack;
                  }) &&
                  !isa<PackExpansionTypeRepr>(C.Written.back());
  if (!Complete)
    for (Operand &O : Args)
      if (O.K == Operand::Number && !O.Plain && !(O = settle(O)))
        return false;

  Places At = placesOf(C);
  Facts Known(*this, Args);
  for (auto [T, Member] : C.Templates) {
    bool OnObject = Member && C.HasObject &&
                    !cast<FunctionDecl>(T->getPattern())->isExplicitObject();
    Sema::TemplateCall Call;
    Call.Written = C.Written;
    Call.Loc = At.Loc;
    Call.Range = At.Range;
    Call.NameLoc = At.Name;
    Call.NameRange = At.NameRange;
    Call.Args = llvm::ArrayRef<Expr *>(Known.Args).drop_front(OnObject);
    Call.MarkerParams = C.Markers;
    llvm::SmallVector<TemplateArg, 2> Deduced;
    Sema::DeductionFailure Failure;
    if (!S.findCallTemplateArgs(T, Call, /*Quiet=*/!Only, Deduced, Failure)) {
      if (Failure.Reported)
        return false;
      if (Only) {
        // A constructor has nowhere to write template arguments.
        S.error(Failure.Loc,
                C.Made ? llvm::StringRef(Failure.Message).split(';').first
                       : llvm::StringRef(Failure.Message),
                Failure.Range);
        if (Failure.NoteDecl)
          S.note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
        return false;
      }
      C.Refused.push_back({T, std::move(Failure.Message)});
      continue;
    }
    FunctionDecl *F = S.instantiateFunction(T, Deduced, At.Name);
    if (!F)
      return false;
    if (!C.Made || !takesOwnClass(F, C.Made))
      C.Functions.push_back(F);
  }
  return true;
}

TypedChecker::Stage TypedChecker::judge(const FunctionDecl *F,
                                        const Candidates &C,
                                        const Operands &Args) {
  if (!F->getReturnType())
    return Stage::Broken;
  if (!S.checkMemberConstraint(F, nullptr))
    return Stage::Constraint;

  bool LacksObject = C.StaticOnly && F->isExplicitObject();
  size_t Params = F->getParams().size() - LacksObject;
  size_t Given = Args.size() - C.objectArgs(F);
  if (Params < C.Markers)
    return Stage::Count;
  size_t Most = Params - C.Markers;
  if (Given < std::min<size_t>(F->getMinArgs() - LacksObject, Most) ||
      (Given > Most && !F->isVariadic()))
    return Stage::Count;

  if (C.StaticOnly && (F->isMethod() || LacksObject))
    return Stage::NeedsObject;
  if (C.HasObject && F->isMethod()) {
    if (Args[0].type().isConst() && !F->isConst())
      return Stage::ConstObject;
    if (!F->acceptsObject(false, !Args[0].isLValue()))
      return Stage::Qualifier;
  }
  return Stage::Arguments;
}

void TypedChecker::compare(const Candidates &C, Operands &Args,
                           Choice &Result) {
  // Which of them could be meant.
  llvm::SmallVector<Candidate *, 8> Left;
  for (const FunctionDecl *F : C.Functions)
    Result.All.push_back({F, judge(F, C, Args), {}});
  auto Keep = [&](Stage At) {
    Left.clear();
    for (Candidate &F : Result.All) {
      Result.Reached = std::max(Result.Reached, F.Reached);
      if (F.Reached == At)
        Left.push_back(&F);
    }
  };
  Keep(Stage::Arguments);

  // A literal has no type to rank, but it is only ever a number, which
  // mostly leaves one candidate: "Buf{5}" is not Buf(const Buf&).
  if (Left.size() > 1) {
    auto Takes = [&](const FunctionDecl *F, size_t I) {
      if (Args[I].K != Operand::Number || !Args[I].Plain)
        return true;
      if (I < C.objectArgs(F))
        return false;
      QualType P = C.paramOf(F, I);
      if (!P)
        return true;
      if (P->isReference() && !P->isRValueReference() &&
          !P->getReferent().isConst())
        return false;
      P = P.getNonReferenceType();
      return P->isRecord() ? S.literalHint(P)->isInteger() : !P->isPointer();
    };
    auto TakesAll = [&](const Candidate *F) {
      return llvm::all_of(llvm::seq<size_t>(0, Args.size()),
                          [&](size_t I) { return Takes(F->F, I); });
    };
    if (llvm::any_of(Left, TakesAll)) {
      for (Candidate *F : Left)
        if (!TakesAll(F))
          F->Reached = Stage::Literal;
      Keep(Stage::Arguments);
    }
  }
  if (Left.empty())
    return;

  // An argument without a type gets that of its parameter, if there is only
  // one it can be.
  bool Only = Left.size() == 1;
  for (size_t I = 0; I != Args.size(); ++I) {
    QualType Common;
    bool Agree = true;
    for (const Candidate *F : Left) {
      QualType P = C.paramOf(F->F, I);
      if (P && !Only)
        P = P.getNonReferenceType().withoutConst();
      Agree &= P && (!Common || Common == P);
      Common = P;
    }
    Args[I] = settle(Args[I], Agree ? Common : QualType());
  }
  if (!Only && llvm::any_of(Args, [](const Operand &O) { return !O; })) {
    Result.Reached = Stage::Broken; // nothing to add to that
    return;
  }

  // How well each argument fits each candidate.
  for (Candidate *F : Left) {
    if (C.objectArgs(F->F)) {
      Conversion Object;
      Object.Rank = !Args[0].type().isConst() && F->F->isConst() ? 1 : 0;
      auto Qualifier = F->F->getRefQualifier();
      if (!Args[0].isLValue() && Qualifier != FunctionDecl::RefQualifier::None)
        Object.Ref = Qualifier == FunctionDecl::RefQualifier::RValue ? 1 : 2;
      F->Fit.push_back(Object);
    }
    for (size_t I = F->Fit.size(); I != Args.size(); ++I)
      if (QualType P = C.paramOf(F->F, I))
        F->Fit.push_back(convert(Args[I], P));
    if (llvm::all_of(F->Fit, [](const Conversion &C) { return bool(C); }))
      F->Reached = Stage::Fits;
  }
  // With one there is nothing to choose, and what is wrong with it can be
  // said for each argument (apply).
  if (Only) {
    Result.K = Choice::Found;
    Result.F = Left[0]->F;
    return;
  }

  // The best is worse than no other on any argument, and better on one.
  Keep(Stage::Fits);
  auto Order = [](const Conversion &A, const Conversion &B) {
    if (A.Rank != B.Rank)
      return A.Rank - B.Rank;
    if (A.Up && B.Up && A.Up != B.Up) // the nearer base
      return A.Up - B.Up;
    return A.Ref && B.Ref ? A.Ref - B.Ref : 0;
  };
  auto Beats = [&](const Candidate &A, const Candidate &B) {
    bool Better = false;
    for (auto [Mine, Other] : llvm::zip(A.Fit, B.Fit)) {
      if (Order(Mine, Other) > 0)
        return false;
      Better |= Order(Mine, Other) < 0;
    }
    return Better || S.winsTie(A.F, B.F);
  };
  for (const Candidate *F : Left)
    if (llvm::all_of(Left, [&](const Candidate *Other) {
          return F == Other || Beats(*F, *Other);
        })) {
      Result.K = Choice::Found;
      Result.F = F->F;
      return;
    }
  if (!Left.empty())
    Result.K = Choice::Ambiguous;
}

bool TypedChecker::mayUse(const Candidates &C, const FunctionDecl *F) {
  Places At = placesOf(C);
  if (S.rejectDeleted(F, At.Loc, At.Range))
    return false;
  if (C.Made) {
    if (S.isAccessibleHere(C.Made, F->getAccess(), C.Made) ||
        (F->getAccess() == AccessSpecifier::Protected && C.Site == S.BaseInit))
      return true;
    S.error(At.Loc, "this constructor of '" + C.Made->getName() + "' is " +
                        getSpelling(F->getAccess()), At.Range);
    S.note(F->getNameLoc(), "it is declared here");
    return false;
  }
  if (!F->getParent() || F->isInClosure() || F->isFriend())
    return true;
  // Through "using Base::f;" the name has the access of that declaration.
  Sema::MemberAccess Named = Sema::accessViaUsing(C.Naming, F, F->getParent());
  return S.checkMemberAccess(Named.Class, F, Named.Access, At.Name,
                             C.As == Candidates::Operator ? nullptr : C.Naming,
                             Named.Via);
}

TypedChecker::Choice TypedChecker::resolve(Candidates &C, Operands &Args) {
  Choice Result;
  bool Broken = llvm::any_of(Args, [](const Operand &O) { return !O; });
  if (!C.Templates.empty() && (Broken || !instantiate(C, Args)))
    return Result;
  compare(C, Args, Result);
  if (!Result) {
    if (!Broken || Result.Reached != Stage::Broken)
      explain(C, Result, Args);
    return Result;
  }
  const Candidate &Best = *llvm::find_if(
      Result.All, [&](const Candidate &F) { return F.F == Result.F; });
  for (size_t I = C.objectArgs(Best.F); I != Best.Fit.size(); ++I)
    Result.Args.push_back(
        apply(Args[I], Best.Fit[I], ConversionSite::Argument));
  if (Broken || llvm::is_contained(Result.Args, nullptr) ||
      !mayUse(C, Result.F))
    Result.K = Choice::NoMatch;
  return Result;
}

hir::Call *TypedChecker::makeCall(const Choice &Chosen, hir::Expr *Object,
                                  Expr *E, const RecordDecl *Naming) {
  const FunctionDecl *F = Chosen.F;
  if (F->isMethod())
    Object = toBase(toBase(Object, Naming), F->getParent());
  QualType Ret = F->getReturnType();
  return make<hir::Call>(F, Object, Out.list(Chosen.Args),
                         Ret->isReference() ? Ret->getReferent()
                                            : Ret.withoutConst(),
                         categoryOf(Ret), E->getLoc());
}

hir::Expr *TypedChecker::callOn(const FunctionDecl *F, hir::Expr *Object,
                                Expr *E) {
  Choice Only;
  Only.K = Choice::Found;
  Only.F = F;
  if (F->isMethod())
    return makeCall(Only, place(Object), E);
  // "operator bool(this const T& self)"
  Only.Args.push_back(initialize(typed(Object, E),
                                 F->getParams()[0]->getType(),
                                 ConversionSite::Argument));
  return Only.Args[0] ? makeCall(Only, nullptr, E) : nullptr;
}

void TypedChecker::addMembers(Candidates &C, const RecordDecl *R,
                              llvm::StringRef Name) {
  C.Scope = R = S.memberScope(R, Name);
  if (C.Written.empty())
    Sema::collectMethods(R, Name, C.Functions);
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  Sema::memberOverloads(R, Name, nullptr, &Templates);
  for (const TemplateDecl *T : Templates)
    C.Templates.push_back({T, true});
}

void TypedChecker::addModule(Candidates &C, const ModuleDecl *M,
                             llvm::StringRef Name) {
  auto Add = [&](const auto &Map, auto Each) {
    if (auto It = Map.find(Name); It != Map.end())
      for (auto *D : It->second)
        Each(D);
  };
  if (C.Written.empty())
    Add(M->Functions, [&](FunctionDecl *F) {
      if (M == S.CurModule || F->getCanonical()->isExported())
        C.Functions.push_back(F);
      else if (!C.Hidden)
        C.Hidden = F;
    });
  Add(M->FunctionTemplates, [&](TemplateDecl *T) {
    if (M == S.CurModule || T->isExported())
      C.Templates.push_back({T, false});
    else if (!C.Hidden)
      C.Hidden = T;
  });
}

void TypedChecker::addFriends(Candidates &C, llvm::StringRef Name,
                              Operands &Args) {
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  {
    Facts Known(*this, Args);
    S.collectHiddenFriends(Name, Known.Args, C.Functions, &Templates,
                           !C.Written.empty());
  }
  for (const TemplateDecl *T : Templates)
    C.Templates.push_back({T, false});
}

TypedChecker::Operand TypedChecker::callOperator(
    llvm::StringRef Spelling, Operands &Args, Expr *E, unsigned Markers,
    llvm::ArrayRef<FunctionDecl *> Extra, const FunctionDecl **Chosen,
    llvm::SmallVectorImpl<hir::Expr *> *Converted) {
  std::string Name = ("operator" + Spelling).str();
  Candidates C;
  C.As = Candidates::Operator;
  C.Name = Name;
  C.Site = E;
  C.Markers = Markers;
  C.Functions.append(Extra.begin(), Extra.end());
  if (Args[0].isRecord()) {
    C.HasObject = true;
    C.Naming = Args[0].type()->getRecordDecl();
    addMembers(C, C.Naming, Name);
  }
  // The others are in the modules of the types of the operands, so that
  // "a + b" means the same wherever it is written.
  llvm::SmallVector<const ModuleDecl *, 4> Modules;
  for (const Operand &O : Args)
    forEachUserTypeIn(O.type(), [&](const ModuleDecl *Home, llvm::StringRef) {
      if (!llvm::is_contained(Modules, Home))
        Modules.push_back(Home);
      return false;
    });
  for (const ModuleDecl *M : Modules)
    addModule(C, M, Name);
  addFriends(C, Name, Args);

  Choice Found = resolve(C, Args);
  if (!Found)
    return invalid("no operator function fits");
  if (Chosen)
    *Chosen = Found.F;
  if (Converted)
    Converted->append(Found.Args.begin(), Found.Args.end());
  if (Markers)
    Found.Args.push_back(make<hir::Int>(0, Ctx.getInt32Type(), E->getLoc()));
  hir::Call *Call =
      makeCall(Found, C.HasObject && isMember(Found.F) ? place(Args[0].E)
                                                       : nullptr, E);
  if (Call)
    Call->Virtual = Found.F->isMethod();
  return typed(Call, E);
}

bool TypedChecker::variadic(llvm::ArrayRef<Operand> Extra,
                            llvm::SmallVectorImpl<hir::Expr *> &Out) {
  bool Valid = true;
  for (const Operand &O : Extra) {
    hir::Expr *V = value(adapt(O, {}));
    if (!V) {
      Valid = false;
      continue;
    }
    std::string Why;
    if (V->Ty->isVoid())
      Why = "a 'void' value cannot be passed as an argument";
    else if (V->Ty->isRecord())
      Why = "a class object cannot be passed to a C variadic function";
    else if (V->Ty->isEnum()) // nothing says what it is to be read as
      Why = "a value of the enum '" + toString(V->Ty.withoutConst()) +
            "' cannot be passed to a C variadic function; convert it, as in "
            "'int32_t(...)'";
    if (!Why.empty()) {
      S.error(O.Syntax->getLoc(), Why, O.Syntax->getRange());
      Valid = false;
      continue;
    }
    // The C convention: small integers as int, float as double.
    if (V->Ty->isBuiltin(BuiltinTypeKind::Float))
      V = convertValue(V, Ctx.getDoubleType());
    else if (V->Ty->isBool() || V->Ty->isChar() ||
             (V->Ty->isInteger() && V->Ty->getIntegerWidth() < 32))
      V = convertValue(V, Ctx.getInt32Type());
    Out.push_back(V);
  }
  return Valid;
}

void TypedChecker::arguments(Expr *Owner, llvm::ArrayRef<Expr *> Written,
                             Operands &Out) {
  // "f(xs...)" is written out as "f(xs[0], xs[1])".
  Written = S.Body->argsOf(Owner, Written).drop_front(
      S.Body->hasObjectArg(Owner));
  for (Expr *E : Written)
    Out.push_back(check(E));
}

TypedChecker::Operand TypedChecker::callPointer(CallExpr *E, hir::Expr *Callee,
                                                Operands &Args) {
  Callee = value(Callee);
  const auto *Fn = cast<FunctionType>(Callee->Ty->getPointee().getType());
  llvm::SmallVector<hir::Expr *, 6> Passed;
  size_t NumParams = Fn->getParams().size();
  if (Args.size() < NumParams ||
      (Args.size() > NumParams && !Fn->isVariadic())) {
    S.error(E->getLoc(),
            "a function of type '" + toString(QualType(Fn)) + "' takes " +
                (Fn->isVariadic() ? "at least " : "") + llvm::Twine(NumParams) +
                (NumParams == 1 ? " argument" : " arguments") + ", but " +
                llvm::Twine(Args.size()) +
                (Args.size() == 1 ? " was" : " were") + " given",
            E->getRange());
    return invalid("another number of arguments");
  }
  for (size_t I = 0; I != NumParams; ++I)
    Passed.push_back(
        initialize(Args[I], Fn->getParams()[I], ConversionSite::Argument));
  if (!variadic(llvm::ArrayRef<Operand>(Args).drop_front(NumParams), Passed) ||
      llvm::is_contained(Passed, nullptr))
    return {};
  QualType Ret = Fn->getReturnType();
  return typed(make<hir::CallPointer>(
                   Callee, Out.list(Passed),
                   Ret->isReference() ? Ret->getReferent() : Ret.withoutConst(),
                   categoryOf(Ret), E->getLoc()),
               E);
}

/// "x(a)" where x is a value: a pointer to a function, or an object with
/// an operator().
TypedChecker::Operand TypedChecker::callValue(CallExpr *E, Operand Callee,
                                              Operands &Args) {
  hir::Expr *X = adapt(Callee, {});
  if (!X)
    return {};
  if (X->Ty->isFunctionPointer())
    return callPointer(E, X, Args);
  Expr *Written = withoutParens(E->getCallee());
  if (!X->Ty->isRecord()) {
    // Something with a name is said by its name.
    if (auto *Ref = dyn_cast<DeclRefExpr>(Written))
      S.error(Ref->getLoc(), "'" + Ref->getName() + "' is not a function",
              Ref->getRange());
    else if (auto *M = dyn_cast<MemberExpr>(Written))
      S.error(M->getNameLoc(),
              "'" + M->getName() + "' is a data member, not a function");
    else
      S.error(Written->getLoc(),
              "a value of type '" + toString(X->Ty.withoutConst()) +
                  "' cannot be called",
              Written->getRange());
    return invalid("what is called is no function");
  }
  Candidates C;
  C.As = Candidates::Object;
  C.Name = "operator()";
  C.Site = E;
  C.HasObject = true;
  C.Naming = X->Ty->getRecordDecl();
  if (const RecordDecl *R = S.memberScope(C.Naming, C.Name);
      !Sema::hasMemberFunction(R, C.Name)) {
    S.error(Written->getLoc(),
            "an object of type '" + toString(X->Ty.withoutConst()) +
                "' cannot be called: '" + R->getName() +
                "' has no 'operator()'",
            Written->getRange());
    S.note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
    return invalid("no operator()");
  }
  addMembers(C, C.Naming, C.Name);
  Args.insert(Args.begin(), typed(X, Callee.Syntax));
  Choice Found = resolve(C, Args);
  if (!Found)
    return invalid("no operator() fits");
  hir::Call *Call = makeCall(
      Found, isMember(Found.F) ? place(X) : nullptr, E);
  if (!Call)
    return {};
  Call->Virtual = true;
  Call->Site = E->getSiteLoc(/*CallsObject=*/true);
  return typed(Call, E);
}

TypedChecker::Operand TypedChecker::call(CallExpr *E) {
  Operands Args;
  arguments(E, E->getArgs(), Args);
  Expr *Callee = withoutParens(E->getCallee());
  Candidates C;
  C.Site = E;
  // The object, for a member function, and the base it is named through.
  Operand Object;
  const RecordDecl *Naming = nullptr;
  bool Virtual = false;
  auto OnThis = [&] {
    Object = typed(thisObject(E), nullptr);
    C.OnThis = true;
  };

  if (auto *Ref = dyn_cast<DeclRefExpr>(Callee);
      Ref && !Ref->getQualifier().empty()) {
    const ModuleDecl *M;
    if (!S.findModule(Ref->getQualifier(), Ref->getRange(), M))
      return invalid("no such module");
    Decl *D = M->Names.lookup(Ref->getName());
    if (llvm::isa_and_present<VarDecl>(D) || Sema::isVariableTemplate(D))
      return callValue(E, check(Ref), Args);
    C.Written = Ref->getTemplateArgs();
    C.Name = Ref->getName();
    addModule(C, M, C.Name);
    if (C.Functions.empty() && C.Templates.empty()) {
      S.lookupModuleFunctions(M, C.Name, Ref->getRange(), C.Functions);
      return invalid("no such function");
    }
  } else if (Ref) {
    Virtual = true;
    C.Written = Ref->getTemplateArgs();
    llvm::StringRef Name = C.Name = Ref->getName();
    Decl *D = S.lookup(Name);
    auto *F = llvm::dyn_cast_if_present<FunctionDecl>(D);
    auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
    if (Sema::isVariableTemplate(D) ||
        llvm::isa_and_present<VarDecl, ParamDecl, FieldDecl>(D))
      return callValue(E, check(Ref), Args);
    const RecordDecl *Owner = F && !F->isInClosure() ? F->getParent()
                              : T                    ? T->getOuterClass()
                                                     : nullptr;
    if (Owner) {
      const RecordDecl *Here = S.implicitObjectClass();
      bool NoObject =
          !S.hasThisOf(Owner) &&
          (S.inStaticMember() || !Here || !Here->derivesFrom(Owner) ||
           llvm::any_of(Owner->getMethods(),
                        [&](const FunctionDecl *M) {
                          return M->getName() == Name && M->isStatic();
                        }) ||
           llvm::any_of(Owner->getMemberTemplates(),
                        [&](const TemplateDecl *M) {
                          return M->getName() == Name &&
                                 cast<FunctionDecl>(M->getPattern())
                                     ->isStatic();
                        }));
      if (NoObject)
        C.StaticOnly = Owner;
      else
        OnThis();
      addMembers(C, NoObject ? Owner : Here, Name);
    } else {
      if (D)
        addModule(C, S.CurModule, Name);
      if (llvm::all_of(Args, [](const Operand &O) { return bool(O); }))
        addFriends(C, Name, Args);
      if (!D && C.Functions.empty() && C.Templates.empty()) {
        S.error(Ref->getLoc(), "use of undeclared name '" + Name + "'",
                Ref->getRange());
        S.noteOuterMember(Name);
        return invalid("no such function");
      }
    }
  } else if (auto *M = dyn_cast<MemberExpr>(Callee)) {
    hir::Expr *Of = objectOf(M);
    if (!Of)
      return {};
    C.Name = M->getName();
    C.Naming = Of->Ty->getRecordDecl();
    const RecordDecl *R = S.qualifiedMemberScope(M, C.Naming);
    if (!R)
      return invalid("no such member");
    if (!Sema::hasMemberFunction(R, C.Name)) {
      if (R->findField(C.Name) && !M->hasTemplateArgs())
        return callValue(E, check(M), Args);
      S.error(M->getNameLoc(), "'" + R->getName() +
                                   "' has no member function '" + C.Name + "'");
      S.note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return invalid("no such member function");
    }
    if (!M->getQualifier().empty())
      Naming = S.Body->get(M).NamingClass;
    Virtual = M->getQualifier().empty();
    C.Written = M->getTemplateArgs();
    Object = typed(Of, M->isArrow() ? nullptr : M->getBase());
    addMembers(C, R, M->getName());
  } else if (auto *Q = dyn_cast<EnumeratorExpr>(Callee);
             Q && S.namesMemberFunction(Q)) {
    const RecordDecl *R = S.resolveType(Q->getTypeRepr())->getRecordDecl();
    C.Written = Q->getTemplateArgs();
    C.Name = Q->getName();
    if (S.hasThisOf(R))
      OnThis();
    else
      C.StaticOnly = R;
    addMembers(C, R, Q->getName());
  } else {
    return callValue(E, check(Callee), Args);
  }

  if (C.OnThis && !Object)
    return {};
  if (Object) {
    C.HasObject = true;
    Args.insert(Args.begin(), Object);
  }
  Choice Found = resolve(C, Args);
  if (!Found)
    return invalid(Found.K == Choice::Ambiguous ? "an ambiguous call"
                                                : "no function fits");
  // What a C function takes for its "...".
  size_t Fixed = Found.F->getParams().size() +
                 (C.HasObject && isMember(Found.F));
  if (Args.size() > Fixed &&
      !variadic(llvm::ArrayRef<Operand>(Args).drop_front(Fixed), Found.Args))
    return {};
  // A static function is not given the object, which is still evaluated.
  bool Evaluated = Found.F->isMethod() || (Found.F->isStatic() && !C.OnThis);
  hir::Call *Call = makeCall(Found, Object && Evaluated ? Object.E : nullptr,
                             E, Naming);
  if (!Call)
    return {};
  Call->Virtual = Virtual;
  Call->Site = E->getSiteLoc(/*CallsObject=*/false);
  return typed(Call, E);
}

//===----------------------------------------------------------------------===//
// Creating objects
//===----------------------------------------------------------------------===//

hir::Expr *TypedChecker::create(QualType T, InitListExpr *E) {
  return createFrom(T, S.Body->argsOf(E, E->getArgs()), E->isParenthesized(),
                    E, E);
}

hir::Expr *TypedChecker::element(Expr *E, QualType T) {
  Operand O;
  if (InitListExpr *L = untypedList(E))
    O = typed(fromList(T.getNonReferenceType().withoutConst(), L, true), E);
  else
    O = check(E);
  return initialize(O, T);
}

hir::Expr *TypedChecker::createFrom(QualType T, llvm::ArrayRef<Expr *> Args,
                                    bool Parenthesized, InitListExpr *List,
                                    Expr *E) {
  T = T.withoutConst();
  bool Designated = List && List->isDesignated();
  // "T{{1, 2, 3}}" is what "= {1, 2, 3}" makes.
  if (!(List && List->isBracedList()) && Args.size() == 1 && !Designated)
    if (InitListExpr *Inner = untypedList(Args[0]))
      return fromList(T, Inner, /*Nested=*/false);

  if (!T->isRecord()) {
    if (Args.empty())
      return make<hir::Simple>(hir::Kind::Zero, T, E->getLoc());
    Operand O = settle(check(Args[0]), getRepresentation(T));
    if (!O)
      return nullptr;
    // "T(x)" is a cast.
    if (Parenthesized && !S.isImplicitlyConvertible(O.type(), T) &&
        isCastable(O.type().withoutConst(), T))
      return convertValue(value(O.E), T);
    return value(apply(O, convert(O, T, AnyFunctions)));
  }

  const RecordDecl *R = T->getRecordDecl();
  Operands Values;
  auto First = [&](QualType Want) -> Operand & {
    if (Values.empty())
      Values.push_back(settle(check(Args[0]), Want));
    return Values[0];
  };
  const FieldDecl *Elements = R->getArrayStorage();
  auto TypeAt = [&](size_t I) {
    return Elements ? Elements->getType()->getElementType()
                    : R->getFields()[I]->getType();
  };
  bool One = Args.size() == 1 && !Designated && !untypedList(Args[0]);
  if (One && !dependsOnHint(Args[0])) {
    Operand &O = First({});
    if (!O)
      return nullptr;
    // "T(T(x))": the value is the object, made in its place.
    if (O.type().getType() == T.getType() && !O.isPlace() &&
        !isa<hir::Cond>(O.E))
      return O.E;
    // "Meters(f)" through a conversion operator of f, if a Meters is not
    // made from f directly.
    if (O.isRecord() && O.type()->getRecordDecl() != R) {
      bool Ambiguous = false;
      auto Takes = [&](const FunctionDecl *C) {
        return C->takesOneArgument() && C->getParams()[0]->getType() &&
               S.isImplicitlyConvertible(O.type(), C->getParams()[0]
                                                       ->getType()
                                                       .getNonReferenceType());
      };
      auto Deduces = [&](const TemplateDecl *C) {
        Facts Known(*this, O);
        return S.deduceConversion(C, Known.Args[0]) != nullptr;
      };
      bool Direct =
          R->hasConstructors()
              ? llvm::any_of(R->getConstructorTemplates(), Deduces) ||
                    llvm::any_of(R->getConstructors(), Takes)
              : !R->getFields().empty() &&
                    S.isImplicitlyConvertible(O.type(), TypeAt(0));
      if (!Direct)
        if (const FunctionDecl *F =
                findFunction(O, T, AnyFunctions, Ambiguous))
          return value(throughFunction(O, F, T));
    }
  }

  if (R->hasConstructors()) {
    if (Values.empty())
      for (Expr *Arg : Args)
        Values.push_back(check(Arg));
    return construct(T, Values, E);
  }

  // "Shape{circle}" copies the Shape that is part of the circle.
  if (One) {
    Operand Whole = Values.empty() ? check(Args[0]) : Values[0];
    if (Whole.K != Operand::Number || !Whole.Plain)
      Whole = settle(Whole, R->getFields().empty() ? QualType() : TypeAt(0));
    if (!Whole)
      return nullptr;
    if (Whole.isRecord() && Whole.type()->getRecordDecl()->derivesFrom(R)) {
      if (Whole.type()->getRecordDecl() == R)
        return newValue(Whole.E, Whole, ConversionSite::Initialization);
      return newValue(toBase(place(Whole.E), R), Whole,
                      ConversionSite::Initialization);
    }
    if (Values.empty())
      Values.push_back(Whole);
  }
  if (R->isClosure() && !R->getFields().empty())
    return fail("a closure");

  // A value for each member, in order ([dcl.init.aggr]).
  llvm::SmallVector<hir::Expr *, 8> Members;
  auto Give = [&](size_t I, hir::Expr *V) {
    if (Members.size() <= I)
      Members.resize(I + 1);
    return (Members[I] = V) != nullptr;
  };
  if (Designated) {
    for (Expr *Arg : List->getArgs()) {
      auto *D = cast<DesignatedExpr>(Arg);
      const FieldDecl *F = R->findField(D->getName());
      if (!F || !Give(F->getIndex(), element(D->getValue(), F->getType())))
        return nullptr;
    }
  } else {
    size_t Slots =
        Elements ? Elements->getType()->getArraySize() : R->getFields().size();
    if (Args.size() > Slots)
      return fail("too many values");
    for (size_t I = 0; I != Args.size(); ++I)
      if (!Give(I, I < Values.size() ? initialize(Values[I], TypeAt(I))
                                     : element(Args[I], TypeAt(I))))
        return nullptr;
  }
  return make<hir::Aggregate>(Elements ? hir::Kind::Array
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
  for (FunctionDecl *F : R->getConstructors())
    C.Functions.push_back(F);
  // Those the compiler declared are not in that list.
  if (Args.size() == 1)
    for (FunctionDecl *F : {R->getCopyConstructor(), R->getMoveConstructor()})
      if (F && F->isImplicit())
        C.Functions.push_back(F);
  for (const TemplateDecl *CT : R->getConstructorTemplates())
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
  return make<hir::Construct>(Found.F, Out.list(Found.Args), T, E->getLoc());
}

hir::Expr *TypedChecker::fromList(QualType T, InitListExpr *E, bool Nested) {
  const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
  llvm::ArrayRef<Expr *> Elems = S.Body->argsOf(E, E->getArgs());
  if ((Nested && !S.takesList(T) &&
       S.stdTemplateName(T) != "initializer_list") ||
      (R && !R->hasConstructors() && R->getArrayStorage()))
    return createFrom(T, Elems, /*Parenthesized=*/false, E, E);

  // The list itself, or the constructor that takes it.
  QualType ListTy = T;
  const FunctionDecl *Ctor = nullptr;
  Operands Values;
  if (S.stdTemplateName(T) != "initializer_list") {
    llvm::SmallVector<const FunctionDecl *, 2> Found;
    if (R)
      for (const FunctionDecl *F : R->getConstructors())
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
    if (!S.checkMemberAccess(R, Ctor, Ctor->getAccess(), E->getLoc()))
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
  return make<hir::List>(Out.list(Made), ListTy, ElemTy, Ctor,
                         Ctor ? T : ListTy, E->getLoc());
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

TypedChecker::Operand TypedChecker::check(Expr *E) {
  // Computing while compiling is not part of the pilot; what comes out is.
  if (const ConstValue *V = S.Body->immediateOf(E)) {
    const ExprInfo &I = S.Body->get(E);
    return typed(make<hir::Const>(V, I.Ty,
                                  I.LValue   ? Category::Place
                                  : I.XValue ? Category::Given
                                             : Category::Value,
                                  E->getLoc()),
                 E);
  }
  return checkKind(E);
}

TypedChecker::Operand TypedChecker::checkKind(Expr *E) {
  llvm::SMLoc Loc = E->getLoc();
  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return integer(cast<IntegerLiteral>(E));
  case Expr::K_FloatLiteral: {
    auto *L = cast<FloatLiteral>(E);
    return typed(make<hir::Float>(Out.text(L->getDigits()),
                                  Ctx.getBuiltinType(
                                      L->isFloat() ? BuiltinTypeKind::Float
                                                   : BuiltinTypeKind::Double),
                                  Loc),
                 E);
  }
  case Expr::K_BoolLiteral:
    return typed(make<hir::Int>(cast<BoolLiteral>(E)->getValue(),
                                Ctx.getBoolType(), Loc),
                 E);
  case Expr::K_CharLiteral: {
    llvm::StringRef Body = cast<CharLiteral>(E)->getText().drop_front()
                               .drop_back();
    std::string Bytes;
    if (!S.decodeLiteralBody(Body, Loc, Bytes) || Bytes.size() != 1)
      return invalid("a broken literal");
    return typed(
        make<hir::Int>(uint8_t(Bytes[0]), Ctx.getCharType(), Loc), E);
  }
  case Expr::K_StringLiteral:
    return text(cast<StringLiteral>(E));
  case Expr::K_NullptrLiteral:
    return typed(make<hir::Simple>(hir::Kind::Null,
                                   Ctx.getBuiltinType(BuiltinTypeKind::NullPtr),
                                   Loc),
                 E);
  case Expr::K_Paren: {
    Operand O = check(cast<ParenExpr>(E)->getInner());
    if (O.K != Operand::List)
      O.Syntax = E;
    return O;
  }
  case Expr::K_DeclRef:
    return name(cast<DeclRefExpr>(E));
  case Expr::K_Enumerator:
    return qualifiedName(cast<EnumeratorExpr>(E));
  case Expr::K_This:
    return typed(thisPointer(E), E);
  case Expr::K_Unary:
    return unary(cast<UnaryExpr>(E));
  case Expr::K_Binary:
    return binary(cast<BinaryExpr>(E));
  case Expr::K_Conditional:
    return conditional(cast<ConditionalExpr>(E));
  case Expr::K_Call:
    return call(cast<CallExpr>(E));
  case Expr::K_Subscript:
    return subscript(cast<SubscriptExpr>(E));
  case Expr::K_Member:
    return member(cast<MemberExpr>(E));
  case Expr::K_Move:
    return move(cast<MoveExpr>(E));
  case Expr::K_Cast:
    return castTo(cast<CastExpr>(E));
  case Expr::K_InitList: {
    auto *L = cast<InitListExpr>(E);
    if (L->isBracedList())
      return Operand{Operand::List, false, nullptr, L};
    QualType T = S.Body->ownTypeOf(L); // the type that is written
    if (!T && L->getTypeRepr())
      T = S.resolveType(L->getTypeRepr());
    return T ? typed(create(T, L), E) : invalid("no type");
  }
  case Expr::K_PackElement: {
    // The pattern, where the names of the packs are one element of each.
    auto *P = cast<PackElementExpr>(E);
    llvm::SaveAndRestore<BodyInfo *> In(S.Body, P->getInfo());
    size_t Outer = S.PackIndices.size();
    for (const PackDecl *D : P->getPacks())
      S.PackIndices.push_back({D, P->getIndex()});
    Operand O = check(P->getPattern());
    S.PackIndices.resize(Outer);
    if (O.K != Operand::List)
      O.Syntax = E;
    return O;
  }
  case Expr::K_SizeofPack: {
    const PackDecl *P = S.findPack(cast<SizeofPackExpr>(E)->getName());
    if (!P)
      return invalid("no such pack");
    return typed(make<hir::Int>(P->getElements().size(),
                                Ctx.getBuiltinType(BuiltinTypeKind::Size), Loc),
                 E);
  }
  case Expr::K_Fold:
    if (cast<FoldExpr>(E)->getOp()) // the expression it stands for
      return S.Body->expansionOf(E).empty()
                 ? invalid("an expansion with an error")
                 : settle(check(S.Body->expansionOf(E)[0]));
    return inTurn(cast<FoldExpr>(E));
  case Expr::K_PackIndex:
    return packIndex(cast<PackIndexExpr>(E));
  case Expr::K_BuiltinCall:
    return builtin(cast<BuiltinCallExpr>(E));
  case Expr::K_TypeTrait: {
    auto Answer = S.answerTrait(cast<TypeTraitExpr>(E));
    return Answer ? typed(make<hir::Int>(Answer->first, Answer->second, Loc), E)
                  : Operand();
  }
  case Expr::K_Requires: // nothing between its braces is ever run
    return typed(make<hir::Int>(
                     S.checkRequirements(cast<RequiresExpr>(E), nullptr),
                     Ctx.getBoolType(), Loc),
                 E);
  case Expr::K_Try:
    return attempt(cast<TryExpr>(E));
  case Expr::K_Lambda:
    return lambda(cast<LambdaExpr>(E));
  case Expr::K_Designated:
    S.error(Loc,
            "'." + cast<DesignatedExpr>(E)->getName() +
                " = value' gives a member of a class without constructors its "
                "value, and this does not create one",
            E->getRange());
    return invalid("a designated initializer on its own");
  case Expr::K_PackExpansion:
    S.error(cast<PackExpansionExpr>(E)->getEllipsisLoc(),
            "'...' expands a parameter pack into a list of arguments: of a "
            "call, of 'T{...}', or of a template; one value is expected here");
    return invalid("an expansion on its own");
  case Expr::K_ObjectArg:
    break;
  }
  llvm_unreachable("not an expression of its own");
}

TypedChecker::Operand TypedChecker::integer(IntegerLiteral *E) {
  std::string Digits = E->getText().str();
  llvm::erase(Digits, '\'');
  llvm::StringRef Text = Digits;
  unsigned Radix = Text.consume_front_insensitive("0x")   ? 16
                   : Text.consume_front_insensitive("0b") ? 2
                                                          : 10;
  uint64_t Value;
  if (Text.getAsInteger(Radix, Value))
    return invalid("a broken literal");
  hir::Expr *L = make<hir::Int>(Value, QualType(), E->getLoc());
  return Operand{Operand::Number, /*Plain=*/true, L, E, Out.list(L)};
}

TypedChecker::Operand TypedChecker::text(StringLiteral *E) {
  llvm::StringRef Body =
      E->getText().drop_front(E->isCString() ? 2 : 1).drop_back();
  std::string Bytes;
  if (!S.decodeLiteralBody(Body, E->getLoc(), Bytes))
    return invalid("a broken literal");
  if (E->isCString())
    return typed(make<hir::String>(hir::Kind::String, Out.text(Bytes),
                                   Ctx.getPointerType(
                                       Ctx.getCharType().withConst()),
                                   E->getLoc()),
                 E);
  const RecordDecl *View = S.stringViewClass(E);
  return View ? typed(make<hir::String>(hir::Kind::StringView, Out.text(Bytes),
                                        View->getType(), E->getLoc()),
                      E)
              : Operand();
}

hir::Expr *TypedChecker::functionValue(const FunctionDecl *F, llvm::SMLoc Loc) {
  QualType T = F->getReturnType() ? S.functionTypeOf(F) : QualType();
  return T ? make<hir::Function>(F, Ctx.getPointerType(T), Loc) : nullptr;
}

TypedChecker::Operand
TypedChecker::names(llvm::ArrayRef<FunctionDecl *> Functions, Expr *E) {
  if (Functions.size() == 1)
    return typed(functionValue(Functions[0], E->getLoc()), E);
  return Operand{Operand::Functions,
                 false,
                 nullptr,
                 E,
                 {},
                 Ctx.copyArray<FunctionDecl *>(Functions)};
}

TypedChecker::Operand TypedChecker::name(DeclRefExpr *E) {
  llvm::SMLoc Loc = E->getLoc();
  if (E->hasTemplateArgs())
    return templateId(E);
  if (!E->getQualifier().empty()) {
    const ModuleDecl *M;
    if (!S.findModule(E->getQualifier(), E->getRange(), M))
      return invalid("no such module");
    if (auto *V =
            llvm::dyn_cast_or_null<VarDecl>(M->Names.lookup(E->getName())))
      return typed(make<hir::Global>(V, V->getType().getNonReferenceType(),
                                     Loc),
                   E);
    Candidates C;
    addModule(C, M, E->getName());
    if (C.Functions.empty())
      S.lookupModuleFunctions(M, E->getName(), E->getRange(), C.Functions);
    return C.Functions.empty() ? invalid("no such function")
                               : names(C.Functions, E);
  }
  Decl *D = S.lookup(E->getName());
  if (!D)
    return invalid("no such name");
  // "&n" in a lambda that captures the constexpr variable n: the member of
  // the closure. Its other uses are the constant.
  if (const RecordDecl *Class = S.currentClass();
      isa<ConstantDecl>(D) && E->isAddressOperand() && Class &&
      Class->getClosure())
    if (const FieldDecl *F = Class->findField(E->getName()))
      D = const_cast<FieldDecl *>(F);
  if (const auto *C = dyn_cast<ConstantDecl>(D))
    return typed(make<hir::Int>(C->getValue(), C->getType(), Loc), E);
  if (const auto *N = dyn_cast<EnumeratorDecl>(D))
    return typed(make<hir::Int>(N->getValue(), N->getParent()->getType(), Loc),
                 E);
  if (const auto *V = dyn_cast<VarDecl>(D)) {
    QualType T = V->isGlobal() ? V->getType() : S.varType(V);
    if (!T)
      return invalid("a variable without a type");
    T = T.getNonReferenceType();
    return V->isGlobal() ? typed(make<hir::Global>(V, T, Loc), E)
                         : typed(variable(V, T, Loc), E);
  }
  if (const auto *P = dyn_cast<ParamDecl>(D)) {
    QualType T = P->getType().getNonReferenceType();
    return typed(
        variable(P, S.ConstCopies.count(P) ? T.withConst() : T, Loc),
        E);
  }
  if (const auto *F = dyn_cast<FieldDecl>(D)) {
    // What a lambda captured is a variable to the code in it.
    const RecordDecl *Class = S.currentClass();
    if (Class && Class->getClosure() &&
        llvm::is_contained(Class->getFields(), F)) {
      QualType T = S.implicitMemberType(F, Loc, E->getRange());
      return typed(variable(F, T.getNonReferenceType(), Loc), E);
    }
    hir::Expr *This = thisObject(E);
    return This ? typed(field(This, F, Loc), E) : Operand();
  }
  if (const auto *F = dyn_cast<FunctionDecl>(D)) {
    if (F->isStatic() && F->getParent() && !F->isInClosure())
      return names(S.staticMethods(F->getParent(), E->getName()), E);
    Candidates C;
    addModule(C, S.CurModule, E->getName());
    return names(C.Functions, E);
  }
  return invalid("a name of something else");
}

TypedChecker::Operand TypedChecker::qualifiedName(EnumeratorExpr *E) {
  const Decl *D = S.Body->get(E).Target; // looking it up is not the pilot's
  if (const auto *N = llvm::dyn_cast_or_null<EnumeratorDecl>(D))
    return typed(
        make<hir::Int>(N->getValue(), S.Body->ownTypeOf(E), E->getLoc()), E);
  if (const auto *V = llvm::dyn_cast_or_null<VarDecl>(D))
    return typed(make<hir::Global>(V, V->getType().getNonReferenceType(),
                                   E->getLoc()),
                 E);
  // "Base::m" in a member function.
  if (const auto *F = llvm::dyn_cast_or_null<FieldDecl>(D)) {
    hir::Expr *This = thisObject(E);
    return This ? typed(field(This, F, E->getLoc()), E) : Operand();
  }
  if (const auto *F = llvm::dyn_cast_or_null<FunctionDecl>(D)) {
    llvm::SmallVector<FunctionDecl *, 2> Static =
        S.staticMethods(F->getParent(), E->getName());
    if (Static.empty()) // one with an explicit object
      return typed(functionValue(F, E->getLoc()), E);
    return names(Static, E);
  }
  return invalid("no such member");
}

TypedChecker::Operand TypedChecker::unary(UnaryExpr *E) {
  UnaryOp Op = E->getOp();
  llvm::SMLoc Loc = E->getLoc();
  Operand O = check(E->getOperand());
  if (!O)
    return O;
  if (O.K == Operand::Number) {
    if (Op == UnaryOp::Plus)
      return O;
    if (Op == UnaryOp::Minus || Op == UnaryOp::BitNot) {
      O.E = make<hir::Unary>(Op, O.E, QualType(), Loc);
      O.Syntax = E;
      llvm::SmallVector<hir::Expr *, 4> Open(O.Open.begin(), O.Open.end());
      Open.push_back(O.E);
      O.Open = Out.list(Open);
      return O;
    }
  }
  // "&f", which the type wanted chooses from.
  if (O.K == Operand::Functions && Op == UnaryOp::AddrOf)
    return O;
  O = settle(O);
  if (!O)
    return O;
  QualType T = O.type().withoutConst();

  if (Op != UnaryOp::AddrOf && (T->isRecord() || T->isEnum())) {
    const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
    if (Op == UnaryOp::LogicalNot && R &&
        !Sema::hasMemberFunction(S.memberScope(R, "operator!"), "operator!")) {
      std::string Before = Why;
      if (hir::Expr *B = toBool(O))
        return typed(make<hir::Unary>(Op, B, Ctx.getBoolType(), Loc), E);
      Why = Before;
    }
    // "+[](int32_t x) { ... }": the pointer the lambda converts to.
    if (Op == UnaryOp::Plus && R && R->isClosure())
      for (const FunctionDecl *F : R->getMethods())
        if (F->isClosureConversion() && F->getReturnType())
          return typed(throughFunction(O, F, F->getReturnType()), E);
    Operands Args{O};
    return callOperator(getSpelling(Op), Args, E, isPostfix(Op) ? 1 : 0);
  }

  switch (Op) {
  case UnaryOp::Plus:
  case UnaryOp::Minus:
  case UnaryOp::BitNot:
  case UnaryOp::LogicalNot:
    if (!(Op == UnaryOp::LogicalNot ? T->isBool()
          : Op == UnaryOp::BitNot   ? T->isInteger()
          : Op == UnaryOp::Plus     ? T->isArithmetic() || T->isPointer()
                                    : T->isArithmetic()))
      return invalid("no such operator");
    if (Op == UnaryOp::Plus)
      return typed(value(O.E), E);
    return typed(make<hir::Unary>(Op, value(O.E), T, Loc), E);
  case UnaryOp::Deref:
    if (!T->isPointer())
      return invalid("no pointer");
    // "*fp" is the function, whose value is the pointer again.
    if (T->isFunctionPointer())
      return typed(value(O.E), E);
    if (T->getPointee()->isVoid())
      return invalid("a pointer to nothing in particular");
    return typed(make<hir::Deref>(value(O.E), Loc), E);
  case UnaryOp::AddrOf:
    if (!O.isPlace() && T->isFunctionPointer())
      return typed(O.E, E);
    if (!O.isLValue())
      return invalid("the address of a temporary");
    return typed(make<hir::AddrOf>(O.E, Ctx.getPointerType(O.type()), Loc), E);
  case UnaryOp::PreInc:
  case UnaryOp::PreDec:
  case UnaryOp::PostInc:
  case UnaryOp::PostDec:
    if (!O.isLValue() || O.type().isConst())
      return invalid("nothing that can be changed");
    if (!T->isArithmetic() &&
        !(T->isPointer() && !T->getPointee()->isVoid() &&
          !T->getPointee()->isFunction()))
      return invalid("no such operator");
    return typed(
        make<hir::Step>(O.E, Op == UnaryOp::PreInc || Op == UnaryOp::PostInc,
                        isPostfix(Op), T, Loc),
        E);
  }
  llvm_unreachable("unknown unary operator");
}

TypedChecker::Operand TypedChecker::binary(BinaryExpr *E) {
  BinaryOp Op = E->getOp();
  if (isAssignment(Op))
    return assignment(E);
  Operand L = check(E->getLHS()), R = check(E->getRHS());
  if (!L || !R)
    return {};
  bool IsShift = Op == BinaryOp::Shl || Op == BinaryOp::Shr;
  bool GivesOperandType =
      Op <= BinaryOp::Shr || (Op >= BinaryOp::BitAnd && Op <= BinaryOp::BitOr);
  bool LOpen = L.K == Operand::Number, ROpen = R.K == Operand::Number;

  if (S.usesOperatorFunction(Op, L.type(), R.type())) {
    // Only what is written with literals alone waits for the parameter.
    if (LOpen && !L.Plain)
      L = settle(L, IsShift ? QualType() : R.type());
    if (ROpen && !R.Plain)
      R = settle(R, IsShift ? QualType() : L.type());
    Operands Args{L, R};
    // "a < b" looks at what "a <=> b" answers, and "a != b" is "!(a == b)"
    // (spec §5.6).
    bool Ordered = Op > BinaryOp::Spaceship && Op <= BinaryOp::GreaterEqual;
    bool Not = Op == BinaryOp::NotEqual;
    Operand Call = callOperator(Ordered ? "<=>"
                                : Not   ? "=="
                                        : getSpelling(Op),
                                Args, E);
    if (!Call || !(Ordered || Not))
      return Call;
    hir::Expr *Answer = value(Call.E);
    return typed(Ordered ? static_cast<hir::Expr *>(make<hir::Order>(
                               Op, Answer, Ctx.getBoolType(), E->getLoc()))
                         : make<hir::Unary>(UnaryOp::LogicalNot, Answer,
                                            Answer->Ty, E->getLoc()),
                 E);
  }

  // "2 * 3" and "1 << n" have no type yet either.
  if (LOpen && GivesOperandType && (ROpen || IsShift)) {
    // What a literal is shifted by has the type of the literal; anything
    // else its own.
    bool Together = ROpen && (!IsShift || R.Plain);
    hir::Expr *Right = Together ? R.E : value(adapt(R, {}));
    if (!Right)
      return {};
    hir::Expr *Whole =
        make<hir::Binary>(Op, L.E, Right, QualType(), E->getLoc());
    llvm::SmallVector<hir::Expr *, 8> Open(L.Open.begin(), L.Open.end());
    if (Together)
      Open.append(R.Open.begin(), R.Open.end());
    Open.push_back(Whole);
    return Operand{Operand::Number, L.Plain && Together && R.Plain, Whole, E,
                   Out.list(Open)};
  }
  // Otherwise a literal takes the type of the operand next to it.
  bool AlongL = !IsShift || R.Plain;
  if (LOpen)
    L = settle(L, R.type());
  if (ROpen)
    R = settle(R, AlongL ? L.type() : QualType());
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr) {
    hir::Expr *A = toBool(L), *B = toBool(R);
    return A && B ? typed(make<hir::Binary>(Op, A, B, Ctx.getBoolType(),
                                            E->getLoc()),
                          E)
                  : Operand();
  }
  hir::Expr *A = value(adapt(L, {})), *B = value(adapt(R, {}));
  return A && B ? typed(arithmetic(Op, A, B, E), E) : Operand();
}

hir::Expr *TypedChecker::arithmetic(BinaryOp Op, hir::Expr *L, hir::Expr *R,
                                    BinaryExpr *E) {
  QualType A = L->Ty.withoutConst(), B = R->Ty.withoutConst();
  auto Is = [&](QualType T) -> hir::Expr * {
    return T ? make<hir::Binary>(Op, L, R, T, E->getLoc()) : nullptr;
  };
  auto Steps = [](QualType T) {
    return T->isPointer() && !T->getPointee()->isVoid() &&
           !T->getPointee()->isFunction();
  };
  bool Alike = A == B;
  switch (Op) {
  case BinaryOp::Add:
  case BinaryOp::Sub:
    if (Steps(A) && B->isInteger())
      return Is(A);
    if (Op == BinaryOp::Add && A->isInteger() && Steps(B))
      return Is(B);
    if (Op == BinaryOp::Sub && Steps(A) && Steps(B) &&
        A->getPointee().withoutConst() == B->getPointee().withoutConst())
      return Is(Ctx.getBuiltinType(BuiltinTypeKind::PtrDiff));
    [[fallthrough]];
  case BinaryOp::Mul:
  case BinaryOp::Div:
    return Alike && A->isArithmetic() ? Is(A) : fail("no such operator");
  case BinaryOp::Rem:
  case BinaryOp::BitAnd:
  case BinaryOp::BitXor:
  case BinaryOp::BitOr:
    return Alike && A->isInteger() ? Is(A) : fail("no such operator");
  case BinaryOp::Shl:
  case BinaryOp::Shr:
    return A->isInteger() && B->isInteger() ? Is(A) : fail("no such operator");
  default:
    break;
  }
  // A comparison.
  bool Equality = Op == BinaryOp::Equal || Op == BinaryOp::NotEqual;
  auto Answer = [&] {
    return Op == BinaryOp::Spaceship
               ? S.orderingType(E->getOpLoc(), A->isFloating())
               : Ctx.getBoolType();
  };
  if (Alike && (A->isArithmetic() || A->isChar() || A->isEnum() ||
                (Equality && (A->isBool() || A->isNullPtr()))))
    return Is(Answer());
  auto Pointer = [&](QualType T) {
    return T->isPointer() || (Equality && T->isNullPtr());
  };
  if (Pointer(A) && Pointer(B))
    if (QualType Common = S.compositePointerType(A, B)) {
      L = convertValue(L, Common);
      R = convertValue(R, Common);
      return Is(Answer());
    }
  return fail("no such operator");
}

TypedChecker::Operand TypedChecker::assignClass(BinaryExpr *E, Operand To) {
  QualType T = To.type().withoutConst();
  const RecordDecl *R = T->getRecordDecl();
  Operand From = check(E->getRHS());
  if (!From)
    return {};
  bool Plain = E->getOp() == BinaryOp::Assign;
  llvm::SmallVector<FunctionDecl *, 4> Declared, Implicit;
  if (Plain) {
    Sema::collectMethods(R, "operator=", Declared);
    for (FunctionDecl *F : {R->getCopyAssignment(), R->getMoveAssignment()})
      if (F && F->isImplicit())
        Implicit.push_back(F);
    if (Declared.empty() && Implicit.empty()) {
      S.reportNotAssignable(R, E->getOpLoc(), E->getLHS()->getRange());
      return invalid("no assignment");
    }
    // A class that is copied bit by bit is stored like a number.
    if (Declared.empty() && R->hasTrivialCopy()) {
      Operand O = settle(From, T);
      if (!O)
        return {};
      Conversion C = convert(O, T);
      hir::Expr *V = C && O.isPlace() && !C.Through ? O.E
                                                    : place(apply(
                                                          O, C,
                                                          ConversionSite::
                                                              Assignment));
      return V ? typed(make<hir::Assign>(std::nullopt, place(To.E), V, T,
                                         E->getLoc()),
                       E)
               : Operand();
    }
  }
  if (From.K == Operand::Number && !From.Plain)
    From = settle(From);
  Operands Args{To, From};
  const FunctionDecl *F = nullptr;
  llvm::SmallVector<hir::Expr *, 2> Converted;
  Operand Result = callOperator(getSpelling(E->getOp()), Args, E, 0, Implicit,
                                &F, &Converted);
  if (!Result)
    return {};
  // "shape = circle" through the copy assignment of Shape.
  if (F->getParent() == R && F->getParams().size() == 1 &&
      F->getParams()[0]->getType()->isReference() &&
      F->getParams()[0]->getType()->getReferent().getType() == T.getType() &&
      S.isSlicing(Args[1].type(), T)) {
    std::string To = "'" + toString(T) + "'";
    S.error(Args[1].Syntax->getLoc(),
            "assigning a '" + toString(Args[1].type().withoutConst()) +
                "' to a " + To + " would copy only the " + To +
                " part of it; write '" + toString(T) +
                "{...}' if that is what is meant",
            Args[1].Syntax->getRange());
    return invalid("slicing");
  }
  if (F->isDefaulted())
    return typed(make<hir::AssignClass>(
                     place(To.E), Converted.back(),
                     F == F->getParent()->getMoveAssignment(), Result.E->Ty,
                     E->getLoc()),
                 E);
  cast<hir::Call>(Result.E)->ArgsFirst = true;
  return Result;
}

TypedChecker::Operand TypedChecker::assignment(BinaryExpr *E) {
  Operand To = settle(check(E->getLHS()));
  if (!To)
    return To;
  if (To.isRecord())
    return assignClass(E, To);
  QualType T = To.type().withoutConst();
  bool Plain = E->getOp() == BinaryOp::Assign;
  Operand From = check(E->getRHS());
  if (!From)
    return From;
  if (!Plain && (T->isEnum() || From.isRecord() ||
                 (From.type() && From.type()->isEnum()))) {
    if (From.K == Operand::Number && !From.Plain)
      From = settle(From);
    Operands Args{To, From};
    Operand Result = callOperator(getSpelling(E->getOp()), Args, E);
    if (Result)
      cast<hir::Call>(Result.E)->ArgsFirst = true;
    return Result;
  }
  if (!To.isLValue() || To.type().isConst())
    return invalid("nothing that can be assigned to");
  From = settle(From, T);
  if (!From)
    return From;
  std::optional<BinaryOp> Op;
  hir::Expr *V;
  if (Plain) {
    V = initialize(From, T, ConversionSite::Assignment);
  } else {
    Op = operationOf(E->getOp());
    bool IsShift = *Op == BinaryOp::Shl || *Op == BinaryOp::Shr;
    V = !IsShift && T->isArithmetic() && From.type()->isArithmetic()
            ? initialize(From, T, ConversionSite::Assignment)
            : value(From.E);
    // "a + b" has to be valid, and give a's type back (spec §4.2).
    hir::Expr *Sum = V ? arithmetic(*Op, value(To.E), V, E) : nullptr;
    if (Sum && Sum->Ty != T)
      return invalid("a result of another type");
    if (!Sum)
      return {};
  }
  return V ? typed(make<hir::Assign>(Op, To.E, V, T, E->getLoc()), E)
           : Operand();
}

TypedChecker::Operand TypedChecker::conditional(ConditionalExpr *E) {
  llvm::SMLoc Loc = E->getLoc();
  hir::Expr *If = condition(E->getCond());
  Operand Then = check(E->getThen()), Else = check(E->getElse());
  if (!If || !Then || !Else)
    return {};
  if (Then.K == Operand::Number && Else.K == Operand::Number) {
    hir::Expr *Whole = make<hir::Cond>(If, Then.E, Else.E, QualType(),
                                       Category::Value, Loc);
    llvm::SmallVector<hir::Expr *, 8> Open(Then.Open.begin(), Then.Open.end());
    Open.append(Else.Open.begin(), Else.Open.end());
    Open.push_back(Whole);
    return Operand{Operand::Number, false, Whole, E, Out.list(Open)};
  }
  Then = settle(Then, Else.type());
  Else = settle(Else, Then.type());
  if (!Then || !Else)
    return {};
  QualType T = Then.type(), F = Else.type();
  auto Is = [&](hir::Expr *A, hir::Expr *B, QualType Ty, Category C) {
    return A && B ? typed(make<hir::Cond>(If, A, B, Ty, C, Loc), E) : Operand();
  };
  auto Makes = [&](hir::Expr *A, hir::Expr *B, QualType Ty) {
    return Is(newValue(A, Then, ConversionSite::Initialization),
              newValue(B, Else, ConversionSite::Initialization), Ty,
              Category::Value);
  };
  auto Mismatch = [&](const char *Why = "") {
    S.error(Loc,
            "the two branches of '?:' have different types, '" +
                toString(T.withoutConst()) + "' and '" +
                toString(F.withoutConst()) + "'" + Why,
            {E->getThen()->getRange(), E->getElse()->getRange()});
    return invalid("two types");
  };

  if (T.getType() == F.getType()) {
    // Two objects: the result is the one that was chosen.
    QualType Either = T.isConst() ? T : F;
    if (Then.isPlace() && Else.isPlace() && Then.E->Cat == Else.E->Cat)
      return Is(Then.E, Else.E, Either, Then.E->Cat);
    return Makes(Then.E, Else.E, T->isRecord() ? Either : T.withoutConst());
  }
  auto IsPointer = [](QualType Ty) {
    return Ty->isPointer() || Ty->isNullPtr();
  };
  if (IsPointer(T) && IsPointer(F)) {
    QualType Common = S.compositePointerType(T, F);
    return Common ? Makes(convertValue(value(Then.E), Common),
                          convertValue(value(Else.E), Common), Common)
                  : Mismatch();
  }
  if (T->isVoid() || F->isVoid() || (!T->isRecord() && !F->isRecord()))
    return Mismatch();

  // One becomes what the other is ([expr.cond]/4): best a reference to it.
  auto Become = [&](const Operand &From, const Operand &To) {
    Conversion C;
    if (To.isPlace()) {
      C = convert(From, Ctx.getReferenceType(To.type(), !To.isLValue()),
                  NoFunctions);
      if (C.K == Conversion::Bind)
        return C;
    }
    return S.isSlicing(From.type(), To.type())
               ? Conversion()
               : convert(From, To.type().withoutConst());
  };
  Conversion ThenAs = Become(Then, Else), ElseAs = Become(Else, Then);
  if (ThenAs && ElseAs) {
    if (isa<StringLiteral>(withoutParens(E->getElse())))
      ThenAs = {};
    else if (isa<StringLiteral>(withoutParens(E->getThen())))
      ElseAs = {};
  }
  if (ThenAs && ElseAs)
    return Mismatch("; each converts to the other, so write the one that is "
                    "meant");
  if (!ThenAs && !ElseAs)
    return S.isSlicing(T, F) || S.isSlicing(F, T)
               ? Mismatch("; the result would be a copy of only the base class "
                          "part of one of them")
               : Mismatch();
  const Conversion &C = ThenAs ? ThenAs : ElseAs;
  hir::Expr *A = ThenAs ? apply(Then, C) : Then.E;
  hir::Expr *B = ThenAs ? Else.E : apply(Else, C);
  if (C.To->isReference())
    return Is(A, B, C.To->getReferent(), ThenAs ? Else.E->Cat : Then.E->Cat);
  return Makes(A, B, ThenAs ? F : T);
}

TypedChecker::Operand TypedChecker::subscript(SubscriptExpr *E) {
  Operands Args{settle(check(E->getBase()))};
  arguments(E, E->getArgs(), Args);
  if (!Args[0])
    return {};
  if (Args[0].isRecord()) {
    Operand Result = callOperator("[]", Args, E);
    if (Result)
      cast<hir::Call>(Result.E)->Site = E->getLBracketLoc();
    return Result;
  }
  hir::Expr *At = Args.size() == 2 ? value(adapt(Args[1], {})) : nullptr;
  if (!At || !At->Ty->isInteger() || !Args[0].type()->isPointer())
    return invalid("nothing that can be indexed");
  return typed(make<hir::Index>(value(Args[0].E), At, E->getLoc()), E);
}

hir::Expr *TypedChecker::objectOf(MemberExpr *E) {
  hir::Expr *X = adapt(check(E->getBase()), {});
  if (!X || !X->Ty)
    return nullptr;
  if (!E->isArrow())
    return X->Ty->isRecord() ? place(X) : fail("no object");
  // The operator-> of an object gives a pointer, or another object with
  // one.
  llvm::SmallPtrSet<const RecordDecl *, 4> Seen;
  while (X->Ty->isRecord()) {
    if (!Seen.insert(X->Ty->getRecordDecl()).second)
      return fail("an operator-> that leads back to itself");
    bool Const = X->Ty.isConst();
    const FunctionDecl *Arrow = nullptr;
    for (const FunctionDecl *F : X->Ty->getRecordDecl()->getMethods())
      if (F->getOperatorSpelling() == "->" && F->getReturnType() &&
          F->acceptsObject(Const, X->Cat != Category::Place) &&
          (!Arrow || (!Const && Arrow->takesConstObject())))
        Arrow = F;
    if (!Arrow)
      return fail("no operator->");
    if (!S.checkMemberAccess(X->Ty->getRecordDecl(), Arrow, Arrow->getAccess(),
                             E->getNameLoc()) ||
        S.rejectDeleted(Arrow, E->getNameLoc(), E->getBase()->getRange()) ||
        !(X = callOn(Arrow, X, E->getBase())))
      return nullptr;
  }
  if (!X->Ty->isPointer() || !X->Ty->getPointee()->isRecord())
    return fail("no pointer to an object");
  return make<hir::Deref>(value(X), E->getLoc());
}

TypedChecker::Operand TypedChecker::member(MemberExpr *E) {
  hir::Expr *Object = objectOf(E);
  if (!Object)
    return {};
  const RecordDecl *R = S.qualifiedMemberScope(E, Object->Ty->getRecordDecl());
  if (!R)
    return invalid("no such member");
  const FieldDecl *F = R->findField(E->getName());
  if (const PackDecl *Pack = F ? nullptr : R->findFieldPack(E->getName()))
    F = llvm::cast_if_present<FieldDecl>(S.currentElement(Pack));
  if (!F) {
    // "o.N", "o.f": a static member. The object is evaluated all the same.
    Operand Member;
    if (const VarDecl *V = R->findStaticVar(E->getName()))
      Member = typed(make<hir::Global>(V, V->getType().getNonReferenceType(),
                                       E->getLoc()),
                     E);
    else if (auto Static = S.staticMethods(R, E->getName()); !Static.empty())
      Member = names(Static, E);
    if (Member.K != Operand::Typed)
      return invalid("no such member");
    return typed(make<hir::Sequence>(Out.list({Object, Member.E}),
                                     Member.type(), Member.E->Cat, E->getLoc()),
                 E);
  }
  if (!E->getQualifier().empty())
    Object = toBase(Object, S.Body->get(E).NamingClass);
  return typed(field(Object, F, E->getLoc()), E);
}

TypedChecker::Operand TypedChecker::move(MoveExpr *E) {
  Operand O = check(E->getOperand());
  Category Cat = Category::Given;
  QualType As;
  if (const TypeRepr *Repr = E->getForwardType()) {
    // std::forward<T>(x): x as a "T&&", still in use if T is "X&".
    As = S.resolveType(Repr);
    if (!As)
      return {};
    if (categoryOf(As) == Category::Place)
      Cat = Category::Place;
    std::string Name =
        "'std::forward<" + toString(As) + ">' hands on an object ";
    As = As.getNonReferenceType();
    O = settle(O, As);
    if (!O)
      return O;
    std::string Why;
    if (O.type().getType() != As.getType() ||
        (O.type().isConst() && !As.isConst()))
      Why = "of type '" + toString(As) + "', but this one is of type '" +
            toString(O.type()) + "'";
    else if (Cat == Category::Place && !O.isLValue())
      Why = "that is still in use, but this is a value that was given up or a "
            "temporary";
    if (!Why.empty()) {
      S.error(E->getLoc(), Name + Why, E->getOperand()->getRange());
      return invalid("forwarding something else");
    }
  }
  // The same object; what changed is what may be done with it. A value
  // has nothing to give up.
  if (O.isPlace()) {
    O.E->Cat = Cat;
    if (As)
      O.E->Ty = As;
  }
  if (O && O.K != Operand::List)
    O.Syntax = E;
  return O;
}
