#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/Sequence.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using hir::Category;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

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

/// "X op Y", which fits; none for a division by zero.
std::optional<llvm::APInt> compute(BinaryOp Op, const llvm::APSInt &X,
                                   const llvm::APSInt &Y) {
  switch (Op) {
  case BinaryOp::Mul: return X * Y;
  case BinaryOp::Add: return X + Y;
  case BinaryOp::Sub: return X - Y;
  case BinaryOp::Shl: return X.shl(Y);
  case BinaryOp::Shr: return X.isSigned() ? X.ashr(Y) : X.lshr(Y);
  case BinaryOp::BitAnd: return X & Y;
  case BinaryOp::BitXor: return X ^ Y;
  case BinaryOp::BitOr: return X | Y;
  case BinaryOp::Div:
  case BinaryOp::Rem:
    if (Y.isZero() || (X.isSigned() && X.isMinSignedValue() && Y.isAllOnes()))
      return std::nullopt;
    return Op == BinaryOp::Div ? X / Y : X % Y;
  default: return std::nullopt;
  }
}

} // namespace

InitListExpr *kern::untypedList(Expr *E) {
  auto *L = llvm::dyn_cast_or_null<InitListExpr>(E);
  return L && L->isBracedList() ? L : nullptr;
}

Expr *kern::withoutParens(Expr *E) {
  while (auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  return E;
}

//===----------------------------------------------------------------------===//
// Full expressions
//===----------------------------------------------------------------------===//

hir::Expr *TypedChecker::discarded(Expr *E) { return discarded(check(E)); }

hir::Expr *TypedChecker::discarded(const Operand &O) {
  hir::Expr *H = adapt(O, {});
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
  if (isCondition(O))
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
  hir::Expr *H = create(T, E);
  if (H && !H->Written)
    H->Written = E;
  return H;
}

hir::Expr *TypedChecker::finish(hir::Expr *H) {
  if (H) {
    S.findUses(H);
    if (S.Diags.hasErrors() && !S.Held && !S.isSound(H))
      S.markBroken();
    return H;
  }
  if (S.Trap || S.Unevaluated)
    return nullptr;
  if (!S.Diags.hasErrors() && !S.Held)
    S.error(Parts.empty() ? S.UseLoc : Parts.back()->Loc,
            "this is a bug of the compiler: " + (Why.empty() ? "?" : Why));
  Out.Broken = true;
  for (hir::Expr *Part : Parts)
    S.findUses(Part);
  return nullptr;
}

hir::Expr *TypedChecker::returned(Expr *E, QualType T) {
  return returned(check(E), T);
}

/// "return local;" gives the object up: the variable is about to be
/// destroyed, and what a "T&&" refers to was given to the function
/// ([expr.prim.id.unqual]/4). The declared type of the variable, or null if
/// O is something else.
QualType TypedChecker::giveUpLocal(const Operand &O) {
  if (O.K != Operand::Typed || !isa<DeclRefExpr>(withoutParens(O.Syntax)))
    return {};
  auto *L = dyn_cast<hir::Local>(O.E);
  if (!L)
    return {};
  QualType Declared;
  if (const auto *P = dyn_cast<ParamDecl>(L->D))
    Declared = P->getType();
  else if (const auto *V = dyn_cast<VarDecl>(L->D);
           V && !V->isStaticLocal() && !V->getBoundTo())
    Declared = S.varType(V);
  if (!Declared || (Declared->isReference() && !Declared->isRValueReference()))
    return {};
  L->Cat = Category::Given;
  return Declared;
}

hir::Expr *TypedChecker::returned(Operand O, QualType T) {
  Expr *E = O.Syntax;
  if (T->isVoid()) {
    // "return g();" with g returning void, as in C++: generic code can pass
    // on whatever it calls gives.
    O = settle(O);
    if (!O || O.type()->isVoid())
      return O.E;
    const FunctionDecl *F = S.CurFunction;
    S.error(E->getLoc(),
            (F->isConstructor() ? "a constructor"
             : F->isDestructor()
                 ? "a destructor"
                 : "'" + F->getName().str() + "' returns 'void' and") +
                " cannot return a value of type '" + toString(O.type()) + "'",
            E->getRange());
    return fail("a value where none is returned");
  }
  QualType Declared = giveUpLocal(O);
  if (Declared && T->isReference() && !T->isRValueReference() &&
      !T.getNonReferenceType().isConst()) {
    if (!Declared->isReference()) {
      checkReturned(O.E, E, T);
      return fail("a reference to a local variable");
    }
    std::string Name = cast<hir::Local>(O.E)->D->getName().str();
    S.error(E->getLoc(),
            "'" + Name + "' is a '" + toString(Declared) +
                "', which can refer to a temporary value, and is returned as "
                "a '" +
                toString(T) +
                "', which says that the object lives "
                "on; return a '" +
                toString(Declared) + "'",
            E->getRange());
    return fail("an rvalue reference returned as an lvalue");
  }
  hir::Expr *H = initialize(O, T, ConversionSite::Return);
  if (H)
    checkReturned(H, E, T);
  return H;
}

//===----------------------------------------------------------------------===//
// Operands
//===----------------------------------------------------------------------===//

Operand TypedChecker::settle(const Operand &O, QualType Want) {
  Operand Settled = typed(adapt(O, Want), O.Syntax);
  Settled.Plain = O.Plain;
  return Settled;
}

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
    if (hir::Expr *Made =
            fromList(Want.withoutConst(), cast<InitListExpr>(O.Syntax),
                     /*Nested=*/false)) {
      if (!Made->Written)
        Made->Written = O.Syntax;
      return Made;
    }
    return nullptr;
  case Operand::Functions: {
    bool Ambiguous = false;
    if (FunctionDecl *F = chooseFunction(O, Want, &Ambiguous))
      return functionValue(F, O.Syntax);
    explainFunctions(O, Want, Ambiguous);
    return fail("the name of several functions");
  }
  case Operand::Number:
    break;
  }
  QualType T = S.literalHint(Want);
  T = T && T->isInteger() ? T.withoutConst() : Ctx.getInt32Type();
  return close(O, T, Want && S.literalHint(Want)->isInteger()) ? O.E : nullptr;
}

/// Makes the literals of O, and what is computed from them, a T. Asked: that
/// is what is wanted, and not just what a literal is otherwise.
bool TypedChecker::close(const Operand &O, QualType T, bool Asked) {
  unsigned Width = T->getIntegerWidth();
  bool Signed = T->isSignedInteger();
  // What is known of the parts, the operands of what comes after them.
  llvm::SmallDenseMap<const hir::Expr *, llvm::APSInt> Known;
  auto Is = [&](const hir::Expr *E, const llvm::APInt &V) {
    Known.try_emplace(E, llvm::APSInt(V, !Signed));
  };
  for (size_t I = 0; I != O.Open.size(); ++I) {
    auto [N, Written] = O.Open[I];
    N->Ty = T;
    N->Written = Written;
    if (const auto *L = dyn_cast<hir::Int>(N)) {
      // "-128" fits where 128 does not.
      const auto *Next =
          I + 1 != O.Open.size() ? dyn_cast<hir::Unary>(O.Open[I + 1].E)
                                 : nullptr;
      bool Negated = Next && Next->Op == UnaryOp::Minus && Next->X == L;
      uint64_t Max = Signed ? (uint64_t(1) << (Width - 1)) - (Negated ? 0 : 1)
                     : Negated ? 0
                               : ~uint64_t(0) >> (64 - Width);
      if (L->Value > Max) {
        std::string Text = cast<IntegerLiteral>(Written)->getText().str();
        S.error(Written->getLoc(),
                "literal " + (Negated ? "-" + Text : Text) +
                    " does not fit in '" + toString(T) + "'" +
                    (Asked ? ""
                           : ", the type of an integer literal when nothing "
                             "else decides it; name the type, e.g. 'int64_t(" +
                                 Text + ")'"),
                Written->getRange());
        fail("a literal that does not fit");
        return false;
      }
      Is(N, llvm::APInt(Width, L->Value));
    } else if (const auto *U = dyn_cast<hir::Unary>(N)) {
      if (auto X = Known.find(U->X); X != Known.end())
        Is(N, U->Op == UnaryOp::Minus ? -X->second : ~X->second);
    } else if (const auto *B = dyn_cast<hir::Binary>(N)) {
      auto L = Known.find(B->L), R = Known.find(B->R);
      if (L == Known.end() || R == Known.end())
        continue;
      llvm::APSInt X = L->second, Y = R->second;
      if (!S.checkLiteralArithmetic(cast<BinaryExpr>(Written), T, X, Y)) {
        fail("a value that does not fit");
        return false;
      }
      if (std::optional<llvm::APInt> V = compute(B->Op, X, Y))
        Is(N, *V);
    }
  }
  return true;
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
  // A member of an anonymous union: first the union.
  if (const FieldDecl *Union = F->getParent()->getUnionMember())
    Object = field(Object, Union, Loc);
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

hir::Expr *TypedChecker::inUnions(const FieldDecl *F, hir::Expr *Value,
                                  const RecordDecl *Whole) {
  for (; F->getParent() != Whole && F->getParent()->getUnionMember();
       F = F->getParent()->getUnionMember()) {
    llvm::SmallVector<hir::Expr *, 4> Members(F->getIndex());
    Members.push_back(Value);
    Value =
        make<hir::Aggregate>(hir::Kind::Aggregate, Out.list(Members),
                             Value->Loc, F->getParent()->getType(), Value->Loc);
  }
  return Value;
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
    // One of an enclosing function, in a lambda or a local class.
    if (V->getBoundTo()) {
      const BindingInfo *B = S.findBindingAround(V);
      if (!B)
        B = S.Body->var(V).Binding;
      return B ? bound(*B, Loc) : fail("a name bound to nothing");
    }
    const StaticLocalRef *Found = S.findStaticAround(V);
    if (!Found)
      Found = Out.staticLocal(V);
    return make<hir::Static>(Found, T, Loc);
  }
  // "union { int32_t i; };": i is the member, as C++ has it.
  if (S.isUnionMemberName(V))
    return bound(*S.Body->var(V).Binding, Loc);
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
  const StaticLocalRef *Outer = S.findStaticAround(Object);
  QualType T = Outer ? Outer->Ty : S.Body->var(Object).Ty;
  hir::Expr *E = variable(Object, T.getNonReferenceType(), Loc);
  if (!E)
    return nullptr;
  E = field(B.Class->isAnonymous() ? E : toBase(E, B.Field->getParent()),
            B.Field, Loc);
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

bool TypedChecker::mayChange(const Operand &O, llvm::SMLoc Loc,
                             const char *Action) {
  return S.mayChange(O.Syntax, O.type(), O.isLValue(), namedBy(O), Loc, Action);
}

const Decl *TypedChecker::namedBy(const Operand &O) {
  Sema::Named N;
  if (auto *Ref = dyn_cast<DeclRefExpr>(withoutParens(O.Syntax));
      Ref && O.type().isConst())
    S.resolveName(Ref, N);
  return N.D;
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
  if ((!Ty && From.K != Operand::Functions) || !To)
    return C;
  C.OfPointer = Ty && Ty->isPointer();
  auto Is = [&](Conversion::Kind K, int Rank) {
    C.K = K;
    C.Rank = Rank;
  };
  auto Through = [&](QualType Target, Conversion::Kind K) {
    if (Use == NoFunctions)
      return;
    bool Ambiguous = false;
    C.Through = findFunction(From, Target, Use, Ambiguous,
                             K == Conversion::BindTemporary);
    if (Ambiguous)
      Is(Conversion::Ambiguous, 3);
    if (!C.Through)
      return;
    Is(K, 3);
    // A constructor makes the Target itself.
    if (QualType Gives = C.Through->getReturnType();
        C.Through->isConversion() &&
        Gives.getNonReferenceType().getType() != Target.getType()) {
      C.Second = 2;
      C.Up =
          std::max(Sema::baseDistance(Gives.getNonReferenceType(), Target), 0);
    }
  };

  // The name of several functions is the one of the type that is asked for
  // ([over.ics.user]/3, [over.over]).
  if (From.K == Operand::Functions) {
    if (To->isReference() && !To->isRValueReference() &&
        !To->getReferent().isConst())
      return C;
    Conversion::Kind K =
        To->isReference() ? Conversion::BindTemporary : Conversion::Value;
    QualType Target = To.getNonReferenceType().withoutConst();
    if (Target->isRecord())
      Through(Target, K);
    else if (Target->isFunctionPointer() && chooseFunction(From, Target))
      Is(K, 0);
    return C;
  }

  if (!To->isReference()) {
    if (Ty->isPointer() && To->isPointer()) {
      // A class pointer to void* is worse than to any of its bases.
      QualType Pointee = To->getPointee();
      C.Up = Pointee->isVoid() && Ty->getPointee()->isRecord()
                 ? 1 << 20
                 : std::max(Sema::baseDistance(Ty->getPointee(), Pointee), 0);
    }
    if (S.isImplicitlyConvertible(Ty, To))
      Is(Conversion::Value, S.isSameButForConst(Ty, To) ? 0 : 2);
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
    Is(Conversion::Bind, Same ? 0 : 2);
  } else if (To->isRValueReference() || Referent.isConst()) {
    if (S.isImplicitlyConvertible(Ty, Referent)) {
      Is(Conversion::BindTemporary, S.isSameButForConst(Ty, Referent) ? 0 : 2);
    } else {
      Through(Referent.withoutConst(), Conversion::BindTemporary);
      // "T&& r = o;" where o gives out a T that is still in use.
      if (C.Through && To->isRValueReference() && C.Through->isConversion())
        if (QualType Gives = C.Through->getReturnType();
            categoryOf(Gives) == Category::Place &&
            (Gives->getReferent().getType() == Referent.getType() || C.Up)) {
          C.Through = nullptr;
          Is(Conversion::None, -1);
          return C;
        }
    }
  } else if (Use != NoFunctions) {
    if ((C.Through = findReferenceFunction(From, Referent)))
      Is(Conversion::Bind, 3);
  }
  return C;
}

TypedChecker::Conversion TypedChecker::convertObject(const Operand &Object,
                                                     const FunctionDecl *F,
                                                     const RecordDecl *Scope) {
  Conversion C;
  C.K = Conversion::Bind;
  C.Rank = 0;
  // A static function has no use for it.
  if (F->isStatic())
    return C;
  QualType T = Scope->getType();
  C.Up = std::max(Sema::baseDistance(Object.type(), T), 0);
  C.Rank = C.Up ? 2 : 0;
  auto Qualifier = F->getRefQualifier();
  C.To = Ctx.getReferenceType(F->isConst() ? T.withConst() : T,
                              Qualifier == FunctionDecl::RefQualifier::RValue);
  C.AnyObject = Qualifier == FunctionDecl::RefQualifier::None;
  return C;
}

int TypedChecker::compare(const Conversion &A, const Conversion &B) const {
  if (A.Rank != B.Rank)
    return A.Rank - B.Rank;
  // What is made by two functions cannot be compared.
  if (A.Through != B.Through || A.K == Conversion::Ambiguous ||
      B.K == Conversion::Ambiguous || !A.To || !B.To)
    return 0;
  if (A.Second != B.Second)
    return A.Second - B.Second;
  if (A.Up && B.Up && A.Up != B.Up) // the nearer base
    return A.Up - B.Up;
  bool Refs = A.To->isReference() && B.To->isReference();
  QualType X = A.To.getNonReferenceType(), Y = B.To.getNonReferenceType();
  // A "T&&" is for what is not needed any more, as this is.
  if (Refs && !A.AnyObject && !B.AnyObject &&
      A.To->isRValueReference() != B.To->isRValueReference())
    return A.To->isRValueReference() ? -1 : 1;
  // "int32_t*" keeps more of what a pointer allows than "const int32_t*".
  if (A.OfPointer && X->isPointer() && Y->isPointer() &&
      X.getType() != Y.getType() && S.isSameButForConst(X, Y)) {
    bool XY = S.isImplicitlyConvertible(X, Y);
    return XY == S.isImplicitlyConvertible(Y, X) ? 0 : XY ? -1 : 1;
  }
  // And "T&" more than "const T&".
  return Refs && X.getType() == Y.getType() ? int(X.isConst()) - Y.isConst()
                                            : 0;
}

hir::Expr *TypedChecker::apply(const Operand &From, const Conversion &C,
                               ConversionSite Site) {
  if (!From)
    return nullptr;
  if (From.K == Operand::Functions) {
    Operand O = settle(From, C.Through ? C.Through->getParams()[0]->getType()
                             : C.K == Conversion::Ambiguous ? QualType()
                                                            : C.To);
    return O ? apply(O, convert(O, C.To), Site) : nullptr;
  }
  if (!C || C.K == Conversion::Ambiguous || slices(From, C.To)) {
    explain(From, C, Site);
    return fail("no conversion");
  }
  QualType Target = C.To.getNonReferenceType();
  hir::Expr *E =
      C.Through ? throughFunction(From, C.Through, Target) : From.E;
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
    auto *Made = make<hir::Copy>(E, Moves, Of.Syntax->getLoc());
    Made->Written = Of.Syntax;
    return Made;
  }
  return value(E);
}

hir::Expr *TypedChecker::initialize(const Operand &From, QualType To,
                                    ConversionSite Site) {
  // What a class is made from can depend on its constructors.
  if (From.K == Operand::Functions)
    return apply(From, convert(From, To), Site);
  Operand O = settle(From, To);
  return O ? apply(O, convert(O, To), Site) : nullptr;
}

const FunctionDecl *TypedChecker::findFunction(const Operand &From, QualType To,
                                               FunctionUse Use, bool &Ambiguous,
                                               bool ForRef) {
  QualType Ty = From.type();
  if (Ty && Ty.getType() == To.getType())
    return nullptr;
  // How well From fits what the function is called with, and then how well
  // what it gives fits To ([over.match.best.general]/2).
  struct Way {
    const FunctionDecl *F;
    Conversion Argument;
    int Result;
  };
  llvm::SmallVector<Way, 4> Found;
  auto Consider = [&](const FunctionDecl *F, Conversion Argument, int Result) {
    if (Argument && F->getReturnType() && S.checkMemberConstraint(F, nullptr))
      Found.push_back({F, Argument, Result});
  };
  if (To->isRecord()) {
    const RecordDecl *R = To->getRecordDecl();
    S.completeClass(R);
    // One conversion through a function at a time (spec §5.2).
    auto Constructor = [&](const FunctionDecl *F) {
      Consider(F, convert(From, F->getParams()[0]->getType(), NoFunctions), 0);
    };
    for (const FunctionDecl *F : R->getUsableConstructors())
      if (F->isConverting() && !S.isLeftToBase(F, R, 1))
        Constructor(F);
    for (const TemplateDecl *T : R->getUsableConstructorTemplates())
      if (cast<FunctionDecl>(T->getPattern())->isConverting()) {
        if (const FunctionDecl *F = S.deduceConversion(T, From);
            F && !S.isLeftToBase(F, R, 1))
          Constructor(F);
      }
  }
  if (Ty && Ty->isRecord())
    for (const FunctionDecl *F : conversionsOf(From, To, Use)) {
      if (!F->getReturnType() ||
          !F->acceptsObject(Ty.isConst(), !From.isLValue()))
        continue;
      Conversion Object =
          F->isExplicitObject()
              ? convert(From, F->getParams()[0]->getType(), NoFunctions)
              : convertObject(From, F, Ty->getRecordDecl());
      QualType Gives = F->getReturnType().getNonReferenceType();
      if (Gives.getType() == To.getType())
        Consider(F, Object, 0);
      else if (To->isRecord() ? ForRef && Sema::baseDistance(Gives, To) > 0
                              : S.isImplicitlyConvertible(Gives, To))
        Consider(F, Object, 2);
    }
  auto Beats = [&](const Way &A, const Way &B) {
    if (int Order = compare(A.Argument, B.Argument))
      return Order < 0;
    if (A.Result != B.Result)
      return A.Result < B.Result;
    return S.winsTie(A.F, B.F) ||
           (!S.winsTie(B.F, A.F) && S.isNearerConstructor(A.F, B.F, 1));
  };
  for (const Way &C : Found)
    if (llvm::all_of(Found, [&](const Way &Other) {
          return &Other == &C || Beats(C, Other);
        }))
      return C.F;
  Ambiguous = !Found.empty();
  return nullptr;
}

llvm::SmallVector<const FunctionDecl *, 4>
TypedChecker::conversionsOf(const Operand &From, QualType To, FunctionUse Use) {
  llvm::SmallVector<FunctionDecl *, 4> Functions;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  Sema::collectConversions(From.type()->getRecordDecl(), Functions, &Templates);
  auto Counts = [&](const FunctionDecl *F) {
    return F->isConverting() || Use == AnyFunctions;
  };
  llvm::SmallVector<const FunctionDecl *, 4> Out;
  llvm::copy_if(Functions, std::back_inserter(Out), Counts);
  for (const TemplateDecl *T : Templates)
    if (Counts(cast<FunctionDecl>(T->getPattern())))
      if (const FunctionDecl *F = S.deduceConversionTo(T, To, From.loc()))
        Out.push_back(F);
  return Out;
}

const FunctionDecl *
TypedChecker::findReferenceFunction(const Operand &From, QualType To) {
  const FunctionDecl *Best = nullptr;
  std::pair<bool, int> BestFit;
  if (!From.isRecord())
    return Best;
  bool Const = From.type().isConst();
  for (const FunctionDecl *F : conversionsOf(From, To, ImplicitFunctions)) {
    if (!F->getReturnType() ||
        categoryOf(F->getReturnType()) != Category::Place ||
        !F->acceptsObject(Const, !From.isLValue()))
      continue;
    QualType Gives = F->getReturnType()->getReferent();
    int Up =
        Gives.getType() == To.getType() ? 0 : Sema::baseDistance(Gives, To);
    if (Up < 0 || (Up == 0 && Gives.getType() != To.getType()) ||
        (Gives.isConst() && !To.isConst()) ||
        !S.checkMemberConstraint(F, nullptr))
      continue;
    std::pair<bool, int> Fit(F->takesConstObject(), Up);
    if (!Best || Fit < BestFit) {
      Best = F;
      BestFit = Fit;
    }
  }
  return Best;
}

hir::Expr *TypedChecker::throughFunction(const Operand &From,
                                         const FunctionDecl *F, QualType To) {
  if (!From)
    return nullptr;
  llvm::SMLoc Loc = From.loc();
  // An object that is made for this is destroyed as well.
  QualType Result = F->isConstructor() ? To : F->getReturnType();
  // A conversion operator is called on the object it converts.
  const RecordDecl *Of =
      F->isConstructor() ? To->getRecordDecl()
      : From.type() && From.type().getNonReferenceType()->isRecord()
          ? From.type().getNonReferenceType()->getRecordDecl()
          : nullptr;
  if (!S.checkMemberAccess(F->getParent(), F, F->getAccess(), Loc, Of, Of) ||
      S.rejectDeleted(F, Loc, From.range()) ||
      (F->isConstructor() && !S.checkInherited(Of, F, Loc, From.range())) ||
      (Result && !Result->isReference() &&
       !S.checkDestroy(Result, Loc, From.range())))
    return nullptr;
  if (F->isConstructor()) {
    hir::Expr *Arg =
        apply(From, convert(From, F->getParams()[0]->getType(), NoFunctions),
              ConversionSite::Argument);
    // "implicit T(int32_t v, int32_t base = 10)": the rest are defaults.
    if (!Arg || !S.checkDefaultArgs(F, 1, Loc))
      return nullptr;
    auto *Made = make<hir::Construct>(S.constructorFor(Of, F), Out.list(Arg),
                                      To.withoutConst(), Loc);
    Made->Written = From.Syntax;
    Made->Implied = true;
    return Made;
  }
  // The operator may be one of a base the object has twice.
  hir::Call *Made =
      F->isInClosure() ||
              onlyOneBase(From.type(), F->getParent()->getType(), Loc)
          ? callOn(F, From.E, From.Syntax)
          : nullptr;
  if (!Made)
    return nullptr;
  Made->Implied = true;
  if (Made->Ty.getType() == To.getType())
    return Made;
  return To->isRecord() ? toBase(place(Made), To->getRecordDecl())
                        : convertValue(value(Made), To);
}

const FunctionDecl *TypedChecker::boolOperator(const Operand &O) {
  bool Ambiguous = false;
  const FunctionDecl *F =
      O.isRecord() ? findFunction(O, Ctx.getBoolType(), AnyFunctions, Ambiguous)
                   : nullptr;
  // Only "operator bool": what converts to a number is no condition.
  return F && F->getReturnType().getNonReferenceType()->isBool() ? F : nullptr;
}

bool TypedChecker::isCondition(const Operand &O) {
  return O && (O.type()->isBool() || boolOperator(O));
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

/// Whether the last of these arguments would be passed for the place the
/// call is at, "source_location at = source_location::current()", and is
/// not one: a call with one argument too many.
static bool passesPlace(const TemplateDecl *T, llvm::ArrayRef<Operand> Args) {
  llvm::ArrayRef<ParamDecl *> Params =
      cast<FunctionDecl>(T->getPattern())->getParams();
  if (Args.empty() || Args.size() != Params.size() ||
      !Params.back()->getDefaultArg())
    return false;
  // The parameters of a template have no types yet, only what is written.
  const auto *Written = dyn_cast<NamedTypeRepr>(Params.back()->getTypeRepr());
  if (!Written || Written->getName() != "source_location" ||
      !(Written->getQualifier() == "std" ||
        (Written->getQualifier().empty() &&
         T->getModule()->getNamespace() == "std")))
    return false;
  QualType Type = Args.back().type();
  return !Type || !Type.getNonReferenceType()->isRecord() ||
         Type.getNonReferenceType()->getRecordDecl()->getQualifiedName() !=
             "std::source_location";
}

bool TypedChecker::instantiate(Candidates &C, Operands &Args) {
  if (C.Templates.empty() && C.ReversedTemplates.empty())
    return true;
  // "max<int64_t>(a, 1)" has nothing to work out: the arguments wait for
  // the parameters.
  bool Only = C.Templates.size() == 1 && C.Functions.empty() &&
              C.As != Candidates::Operator;
  llvm::ArrayRef<TemplateParam> Params;
  if (Only)
    Params = C.Templates[0].first->getParams();
  bool Complete =
      !C.Written.empty() && C.Written.size() == Params.size() &&
      llvm::none_of(Params, [](const TemplateParam &P) { return P.IsPack; }) &&
      !isa<PackExpansionTypeRepr>(C.Written.back());
  if (!Complete)
    for (Operand &O : Args)
      if (O.K == Operand::Number && !O.Plain && !(O = settle(O)))
        return false;

  Places At = placesOf(C);
  auto TakesObject = [](const TemplateDecl *T, bool Member) {
    return Member && !cast<FunctionDecl>(T->getPattern())->isExplicitObject();
  };
  for (auto [T, Member] : C.Templates) {
    bool OnObject = C.HasObject && TakesObject(T, Member);
    Sema::TemplateCall Call;
    Call.Written = C.Written;
    Call.Loc = At.Loc;
    Call.Range = At.Range;
    Call.NameLoc = At.Name;
    Call.NameRange = At.NameRange;
    Call.Args = llvm::ArrayRef<Operand>(Args).drop_front(OnObject);
    Call.MarkerParams = C.Markers;
    if (!Only && passesPlace(T, Call.Args)) {
      size_t Given = Call.Args.size();
      C.Refused.push_back({T, "'" + T->getName().str() + "' takes " +
                                  std::to_string(Given - 1) +
                                  (Given == 2 ? " argument" : " arguments") +
                                  ", but " + std::to_string(Given) +
                                  (Given == 1 ? " was" : " were") + " given"});
      continue;
    }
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
        noteWholeRange(C, T, Args);
        return false;
      }
      if (Failure.Reached != Sema::DeductionFailure::Count) {
        ++C.NumMeant;
        if (Failure.Reached > C.Closest) {
          C.Closest = Failure.Reached;
          C.NumClosest = 0;
        }
        if (Failure.Reached == C.Closest) {
          ++C.NumClosest;
          C.LastClosest = C.Refused.size();
        }
      }
      C.Refused.push_back({T, std::move(Failure.Message)});
      continue;
    }
    FunctionDecl *F = S.instantiateFunction(T, Deduced, At.Name);
    if (!F)
      return false;
    // An object of the class itself is copied or moved by what is there for
    // that, never by a template.
    const RecordDecl *Own = C.Name == "operator=" ? C.Naming : C.Made;
    if (!Own || (!takesOwnClass(F, Own) &&
                 !S.isLeftToBase(F, Own, C.Made ? Args.size() : 0)))
      C.Functions.push_back(F);
  }
  if (C.ReversedTemplates.empty())
    return true;
  Operands Swapped{Args[1], Args[0]};
  for (auto [T, Member] : C.ReversedTemplates) {
    Sema::TemplateCall Call;
    Call.Loc = At.Loc;
    Call.Range = At.Range;
    Call.NameLoc = At.Name;
    Call.NameRange = At.NameRange;
    Call.Args =
        llvm::ArrayRef<Operand>(Swapped).drop_front(TakesObject(T, Member));
    llvm::SmallVector<TemplateArg, 2> Deduced;
    Sema::DeductionFailure Failure;
    if (S.findCallTemplateArgs(T, Call, /*Quiet=*/true, Deduced, Failure)) {
      FunctionDecl *F = S.instantiateFunction(T, Deduced, At.Name);
      if (!F)
        return false;
      C.Reversed.push_back(F);
    } else if (Failure.Reported) {
      return false;
    }
  }
  return true;
}

TypedChecker::Stage TypedChecker::judge(const Candidate &Of,
                                        const Candidates &C,
                                        const Operands &Args) {
  const FunctionDecl *F = Of.F;
  if (!F->getReturnType())
    return Stage::Broken;
  bool LacksObject = C.lacksObject(F);
  size_t Params = F->getParams().size() - LacksObject;
  size_t Given = Args.size() - C.objectArgs(Of);
  size_t Most = Params - std::min<size_t>(Params, C.Markers);
  if (Params < C.Markers ||
      Given < std::min<size_t>(F->getMinArgs() - LacksObject, Most) ||
      (Given > Most && !F->isVariadic()))
    return Stage::Count;
  // The constraint of a function that takes something else is not asked: it
  // can lead back here. "vector(initializer_list<T>) requires
  // copy_constructible<T>" is not what copies a vector, and a T can hold
  // vectors of T that are copied with it.
  if (F->getRequiresClause())
    for (size_t I = 0; I != Args.size(); ++I)
      if (QualType P = C.paramOf(Of, I);
          P && Args[I].K == Operand::Typed && !convert(Args[I], P))
        return Stage::Unasked;
  if (!S.checkMemberConstraint(F, nullptr))
    return Stage::Constraint;

  if (C.StaticOnly && (F->isMethod() || LacksObject))
    return Stage::NeedsObject;
  if (C.objectArgs(Of) && F->isMethod()) {
    const Operand &Object = Args[Of.Reversed];
    if (Object.type().isConst() && !F->isConst())
      return Stage::ConstObject;
    if (!F->acceptsObject(false, !Object.isLValue()))
      return Stage::Qualifier;
  }
  return Stage::Arguments;
}

void TypedChecker::compare(const Candidates &C, Operands &Args,
                           Choice &Result) {
  // Which of them could be meant.
  llvm::SmallVector<Candidate *, 8> Left;
  for (const FunctionDecl *F : C.Functions)
    Result.All.push_back({F});
  for (const FunctionDecl *F : C.Reversed)
    Result.All.push_back({F, /*Reversed=*/true});
  for (Candidate &F : Result.All)
    F.Reached = judge(F, C, Args);
  auto Keep = [&](Stage At) {
    Left.clear();
    for (Candidate &F : Result.All) {
      Result.Reached = std::max(Result.Reached, F.Reached);
      if (F.Reached == At)
        Left.push_back(&F);
    }
  };
  Keep(Stage::Arguments);
  // Nothing got further, so what is wrong is the arguments.
  if (Result.Reached == Stage::Unasked) {
    for (Candidate &F : Result.All)
      if (F.Reached == Stage::Unasked)
        F.Reached = Stage::Arguments;
    Keep(Stage::Arguments);
  }
  // "A::f(x)": those that need an object take part all the same, and one
  // of them can be the best, which is an error ([over.call.func]/3).
  if (C.StaticOnly && !Left.empty()) {
    for (Candidate &F : Result.All)
      if (F.Reached == Stage::NeedsObject)
        F.Reached = Stage::Arguments;
    Keep(Stage::Arguments);
  }

  // A literal has no type to rank, but it is only ever a number, which
  // mostly leaves one candidate: "Buf{5}" is not Buf(const Buf&).
  if (Left.size() > 1) {
    auto Takes = [&](const Candidate &F, size_t I) {
      if (Args[I].K != Operand::Number || !Args[I].Plain)
        return true;
      if (C.isObject(F, I))
        return false;
      QualType P = C.paramOf(F, I);
      if (!P)
        return true;
      if (P->isReference() && !P->isRValueReference() &&
          !P->getReferent().isConst())
        return false;
      P = P.getNonReferenceType();
      if (F.F->isConstructor() && P->isRecord() &&
          P->getRecordDecl() == F.F->getParent())
        return false; // to copy one made from the number
      return (P->isRecord() ? S.literalHint(P) : P)->isInteger();
    };
    auto TakesAll = [&](const Candidate *F) {
      return llvm::all_of(llvm::seq<size_t>(0, Args.size()),
                          [&](size_t I) { return Takes(*F, I); });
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

  // Nor does it have to do with those the other arguments do not fit:
  // "v.insert(p, 3, x)" is not insert(p, value, source_location), and the 3
  // is the size_t of the one that is left.
  auto IsLiteral = [](const Operand &O) {
    return O.K == Operand::Number && O.Plain;
  };
  // Those left out here are still asked below how each argument fits: an
  // error lists them too.
  llvm::SmallVector<Candidate *, 4> Asked(Left.begin(), Left.end());
  if (Left.size() > 1 && llvm::any_of(Args, IsLiteral)) {
    llvm::SmallVector<Candidate *, 4> Fitting;
    llvm::copy_if(Left, std::back_inserter(Fitting), [&](const Candidate *F) {
      return llvm::all_of(llvm::seq<size_t>(0, Args.size()), [&](size_t I) {
        if (Args[I].K == Operand::Number || Args[I].K == Operand::Functions ||
            C.isObject(*F, I))
          return true;
        QualType P = C.paramOf(*F, I);
        return !P || bool(convert(Args[I], P));
      });
    });
    if (!Fitting.empty())
      Left.assign(Fitting.begin(), Fitting.end());
  }

  // An argument without a type gets that of its parameter, if there is only
  // one it can be.
  bool Only = Left.size() == 1;
  for (size_t I = 0; I != Args.size(); ++I) {
    QualType Common;
    bool Agree = true;
    for (const Candidate *F : Left) {
      QualType P = C.paramOf(*F, I);
      if (P && !Only)
        P = P.getNonReferenceType().withoutConst();
      Agree &= P && (!Common || Common == P);
      Common = P;
    }
    // So does the name of several functions, unless the function it turns
    // out to be is what decides among the candidates.
    if (Args[I].K == Operand::Functions &&
        (!Agree || !Common.getNonReferenceType()->isFunctionPointer()) &&
        (llvm::any_of(Left,
                      [&](const Candidate *F) {
                        QualType P = C.paramOf(*F, I);
                        return P &&
                               P.getNonReferenceType()->isFunctionPointer();
                      }) ||
         !chooseFunction(Args[I], {})))
      continue;
    Args[I] = settle(Args[I], Agree ? Common : QualType());
  }
  if (!Only && llvm::any_of(Args, [](const Operand &O) { return !O; })) {
    Result.Reached = Stage::Broken; // nothing to add to that
    return;
  }

  // How well each argument fits each candidate.
  for (Candidate *F : Asked) {
    for (size_t I = 0; I != Args.size(); ++I)
      if (C.isObject(*F, I))
        F->Fit.push_back(convertObject(
            Args[I], F->F, F->Reversed ? C.ReversedScope : C.Scope));
      else if (QualType P = C.paramOf(*F, I))
        F->Fit.push_back(convert(Args[I], P));
    if (llvm::all_of(F->Fit, [](const Conversion &C) { return bool(C); }))
      F->Reached = Stage::Fits;
  }
  // With one there is nothing to choose, and what is wrong with it can be
  // said for each argument (apply).
  auto Choose = [&](const Candidate &F) {
    Result.K = Choice::Found;
    Result.F = F.F;
    Result.Reversed = F.Reversed;
  };
  // But not one that only copies or moves the class, where the constraint of
  // another constructor is what is in the way.
  auto KeptOut = [](const Candidate &F) {
    return F.Reached == Stage::Constraint;
  };
  // Nor where what is wrong is the braces, and not the arguments. And of a
  // function it is only said if no template was left out, which may be the
  // one that was meant: "erase_if(v, 3)" is not about the one for strings.
  // An operator that neither operand fits is about something else.
  bool Alone = !C.Made && C.NumMeant == 0 &&
               (C.As != Candidates::Operator ||
                llvm::any_of(Left[0]->Fit,
                             [](const Conversion &Fit) { return bool(Fit); }));
  if (Only && (Left[0]->Reached == Stage::Fits || Alone ||
               (C.Made &&
                (!Left[0]->F->isSpecialMember() ||
                 llvm::none_of(Result.All, KeptOut)) &&
                !areElements(C, Args))))
    return Choose(*Left[0]);

  // The best is worse than no other on any argument, and better on one.
  Keep(Stage::Fits);
  auto Beats = [&](const Candidate &A, const Candidate &B) {
    bool Better = false;
    for (auto [Mine, Other] : llvm::zip(A.Fit, B.Fit)) {
      int Order = compare(Mine, Other);
      if (Order > 0)
        return false;
      Better |= Order < 0;
    }
    if (Better)
      return true;
    // Their parameters do not stand for the same operands.
    if (A.Reversed != B.Reversed)
      return !A.F->getTemplate() == !B.F->getTemplate() ? B.Reversed
                                                        : !A.F->getTemplate();
    return S.winsTie(A.F, B.F, Args.size() - C.objectArgs(A),
                     Args.size() - C.objectArgs(B)) ||
           (C.Made && !S.winsTie(B.F, A.F) &&
            S.isNearerConstructor(A.F, B.F, Args.size()));
  };
  auto Best = [&]() -> const Candidate * {
    for (const Candidate *F : Left)
      if (llvm::all_of(Left, [&](const Candidate *Other) {
            return F == Other || Beats(*F, *Other);
          }))
        return F;
    return nullptr;
  };
  const Candidate *F = Best();
  // Turning the operands round is there to find a function, not to put one
  // in doubt that is found without (spec §5.6).
  if (!F && !C.Reversed.empty()) {
    llvm::erase_if(Left, [](const Candidate *F) { return F->Reversed; });
    F = Best();
    if (Left.empty())
      Keep(Stage::Fits);
  }
  if (F)
    Choose(*F);
  else if (!Left.empty())
    Result.K = Choice::Ambiguous;
}

bool TypedChecker::mayUse(const Candidates &C, const FunctionDecl *F) {
  Places At = placesOf(C);
  if (S.rejectDeleted(F, At.Loc, At.Range))
    return false;
  if (C.Made) {
    // One from "using B::B;" has the access it has in B.
    const RecordDecl *Of = F->getParent();
    if (S.isAccessibleHere(Of, F->getAccess(), C.Made, C.Made) ||
        (F->getAccess() == AccessSpecifier::Protected && C.Site == S.BaseInit))
      return S.checkInherited(C.Made, F, At.Loc, At.Range);
    S.error(At.Loc,
            "this constructor of '" + Of->getName() + "' is " +
                getSpelling(F->getAccess()),
            At.Range);
    S.note(F->getNameLoc(), "it is declared here");
    return false;
  }
  if (!F->getParent() || F->isInClosure() || F->isFriend())
    return true;
  // Through "using Base::f;" the name has the access of that declaration.
  Sema::MemberAccess Named = Sema::accessViaUsing(C.Naming, F, F->getParent());
  return S.checkMemberAccess(Named.Class, F, Named.Access, At.Name, C.Naming,
                             C.ObjectClass, Named.Via);
}

/// What was written in Range, on one line and without the comments: what
/// '#' makes of a macro's argument ([cpp.stringize]/2).
static std::string textOf(llvm::SMRange Range) {
  llvm::StringRef Rest(Range.Start.getPointer(),
                       Range.End.getPointer() - Range.Start.getPointer());
  std::string Text;
  bool Space = false;
  while (!Rest.empty()) {
    size_t Length = 1;
    if (Rest.starts_with("//") || Rest.starts_with("/*")) {
      bool Line = Rest[1] == '/';
      if (Line)
        Rest = Rest.substr(Rest.find('\n'));
      // The other kind nests.
      for (size_t Depth = 0; !Line && !Rest.empty();) {
        bool Opens = Rest.starts_with("/*"), Closes = Rest.starts_with("*/");
        Depth += size_t(Opens) - size_t(Closes);
        Rest = Rest.drop_front(Opens || Closes ? 2 : 1);
        if (Depth == 0)
          break;
      }
      Space = true;
      continue;
    }
    if (llvm::isSpace(Rest[0])) {
      Rest = Rest.drop_front();
      Space = true;
      continue;
    }
    bool Block = Rest.starts_with("\"\"\"");
    if (Block) {
      // Its lines would not fit in the message.
      Length = 3;
      while (Length < Rest.size() && !Rest.substr(Length).starts_with("\"\"\""))
        Length += Rest[Length] == '\\' ? 2 : 1;
      Length += 3;
    } else if (Rest[0] == '"' ||
        (Rest[0] == '\'' && !llvm::isAlnum(Text.empty() ? ' ' : Text.back()))) {
      while (Length < Rest.size() && Rest[Length] != Rest[0])
        Length += Rest[Length] == '\\' ? 2 : 1;
      ++Length;
    }
    if (Space && !Text.empty())
      Text += ' ';
    Space = false;
    Text += Block ? "\"\"\"...\"\"\"" : Rest.take_front(Length);
    Rest = Rest.drop_front(std::min(Length, Rest.size()));
  }
  return Text;
}

size_t TypedChecker::passArgumentTexts(Choice &Chosen, size_t Given) {
  const FunctionDecl *F = Chosen.F;
  size_t Added = 0;
  for (size_t I = Given; I < F->getParams().size(); ++I, ++Added) {
    auto *Default = llvm::dyn_cast_if_present<BuiltinCallExpr>(
        F->getDefaultParam(I)->getDefaultArg());
    if (!Default || Default->getFn() != BuiltinFn::ArgumentText ||
        Default->getArgs().size() != 1)
      break;
    auto *Of = dyn_cast<DeclRefExpr>(Default->getArgs()[0]);
    const hir::Expr *Arg = nullptr;
    for (size_t J = 0; Of && J != std::min(Given, Chosen.Args.size()); ++J)
      if (F->getDefaultParam(J)->getName() == Of->getName())
        Arg = Chosen.Args[J];
    if (!Arg || !Arg->Written)
      break;
    Chosen.Args.push_back(make<hir::String>(
        hir::Kind::String, Out.text(textOf(Arg->Written->getRange())),
        F->getParams()[I]->getType(), Default->getLoc()));
  }
  return Added;
}

TypedChecker::Choice TypedChecker::resolve(Candidates &C, Operands &Args) {
  Choice Result;
  if (C.SeveralBases)
    return Result;
  bool Broken = llvm::any_of(Args, [](const Operand &O) { return !O; });
  if ((!C.Templates.empty() || !C.ReversedTemplates.empty()) &&
      (Broken || !instantiate(C, Args)))
    return Result;
  compare(C, Args, Result);
  if (!Result) {
    if (!Broken || Result.Reached != Stage::Broken)
      explain(C, Result, Args);
    return Result;
  }
  Candidate &Best = *llvm::find_if(Result.All, [&](const Candidate &F) {
    return F.F == Result.F && F.Reversed == Result.Reversed;
  });
  if (C.StaticOnly && (Best.F->isMethod() || C.lacksObject(Best.F))) {
    Result.K = Choice::NoMatch;
    Best.Reached = Result.Reached = Stage::NeedsObject;
    explain(C, Result, Args);
    return Result;
  }
  size_t First = C.objectArgs(Best);
  for (size_t At = First; At != Best.Fit.size(); ++At) {
    size_t I = C.placeOf(Best, At);
    Result.Args.push_back(
        apply(Args[I], Best.Fit[I], ConversionSite::Argument));
  }
  if (Best.Reversed && First)
    C.Naming = C.ObjectClass = Args[1].type()->getRecordDecl();
  // The parameters after the arguments take their defaults.
  size_t Given =
      std::min(Args.size() - First + C.Markers, Result.F->getParams().size());
  Given += passArgumentTexts(Result, Given);
  if (Broken || llvm::is_contained(Result.Args, nullptr) ||
      !mayUse(C, Result.F) ||
      !S.checkDefaultArgs(Result.F, Given, placesOf(C).Loc))
    Result.K = Choice::NoMatch;
  return Result;
}

void TypedChecker::checkNoEffect(hir::Expr *E) {
  auto Changes = [&] {
    switch (E->K) {
    case hir::Kind::Assign:
    case hir::Kind::AssignClass:
    case hir::Kind::Step:
    case hir::Kind::Try:
      return true;
    case hir::Kind::Call: {
      // A class's own: "+=", but not "==" and "<=".
      llvm::StringRef Op = cast<hir::Call>(E)->F->getOperatorSpelling();
      return Op == "++" || Op == "--" ||
             (Op.ends_with("=") &&
              !llvm::is_contained({"==", "!=", "<=", ">="}, Op));
    }
    default:
      return false;
    }
  };
  if (E->Written && Changes()) {
    S.error(E->loc(),
            E->K == hir::Kind::Try
                ? "the condition of 'std::debug_assert' cannot return from "
                  "the function"
                : "the condition of 'std::debug_assert' cannot change "
                  "anything",
            E->range());
    S.note(E->loc(), "it is not computed when kernc is given "
                     "-fno-debug-assert; do this before the call, or use "
                     "'std::assert', which always computes it");
    return;
  }
  hir::forEachPart(E, [&](hir::Expr *&Part) { checkNoEffect(Part); });
}

hir::Call *TypedChecker::makeCall(const Choice &Chosen, hir::Expr *Object,
                                  Expr *E, const RecordDecl *Naming) {
  const FunctionDecl *F = Chosen.F;
  // "auto f()": what the call gives is known once the body is checked.
  if (!S.requireReturnType(const_cast<FunctionDecl *>(F), E->getLoc(),
                           E->getRange()))
    return fail("a function whose return type is not known");
  if (F->isMethod())
    Object = toBase(toBase(Object, Naming), F->getParent());
  QualType Ret = F->getReturnType();
  auto *Call = make<hir::Call>(F, Object, Out.list(Chosen.Args),
                               Ret->isReference() ? Ret->getReferent()
                                                  : Ret.withoutConst(),
                               categoryOf(Ret), E->getLoc());
  Call->Written = E;
  return Call;
}

hir::Call *TypedChecker::callOn(const FunctionDecl *F, hir::Expr *Object,
                                Expr *E) {
  Choice Only;
  Only.K = Choice::Found;
  Only.F = F;
  if (F->isMethod()) {
    hir::Call *Call = makeCall(Only, place(Object), E);
    if (Call)
      Call->Virtual = true;
    return Call;
  }
  // "operator bool(this const T& self)"
  Only.Args.push_back(initialize(typed(Object, E),
                                 F->getParams()[0]->getType(),
                                 ConversionSite::Argument));
  return Only.Args[0] ? makeCall(Only, nullptr, E) : nullptr;
}

void TypedChecker::addMembers(Candidates &C, const RecordDecl *R,
                              llvm::StringRef Name) {
  C.SeveralBases = !S.checkUnambiguousMember(R, Name, placesOf(C).Name);
  C.Scope = R = S.memberScope(R, Name);
  if (!C.TemplatesOnly)
    Sema::collectMethods(R, Name, C.Functions);
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  Sema::memberOverloads(R, Name, nullptr, &Templates);
  for (const TemplateDecl *T : Templates)
    C.Templates.push_back({T, true});
  if (Name == "operator=" && !C.TemplatesOnly)
    for (FunctionDecl *F : {R->getCopyAssignment(), R->getMoveAssignment()})
      if (F && F->isImplicit())
        C.Functions.push_back(F);
}

void TypedChecker::addModule(Candidates &C, const ModuleDecl *M,
                             llvm::StringRef Name, bool InTemplates) {
  bool All = M == S.CurModule || (InTemplates && S.InInstantiation);
  // The use set may outlive the text of the name.
  if (S.Deps)
    Name = S.Deps->save(Name);
  Sema::FunctionSet Fns;
  S.findFunctions(M, Name, All, Fns);
  addFunctions(C, Fns);
}

void TypedChecker::addFunctions(Candidates &C, const Sema::FunctionSet &Fns) {
  if (!C.TemplatesOnly)
    llvm::append_range(C.Functions, Fns.Functions);
  for (TemplateDecl *T : Fns.Templates)
    C.Templates.push_back({T, false});
  if (!C.Hidden)
    C.Hidden = Fns.Hidden;
}

void TypedChecker::addFriends(Candidates &C, llvm::StringRef Name,
                              Operands &Args) {
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  S.collectHiddenFriends(Name, Args, C.Functions, &Templates, C.TemplatesOnly);
  for (const TemplateDecl *T : Templates)
    C.Templates.push_back({T, false});
}

Operand TypedChecker::callOperator(llvm::StringRef Spelling, Operands &Args,
                                   Expr *E, unsigned Markers, Choice *Made) {
  std::string Name = ("operator" + Spelling).str();
  Candidates C;
  C.As = Candidates::Operator;
  C.Name = Name;
  C.Site = E;
  C.Markers = Markers;
  if (Args[0].isRecord()) {
    C.HasObject = true;
    C.Naming = C.ObjectClass = Args[0].type()->getRecordDecl();
    addMembers(C, C.Naming, Name);
  }
  size_t Free = C.Functions.size(), FreeTemplates = C.Templates.size();
  // The others are in the modules of the types of the operands, so that
  // "a + b" means the same wherever it is written.
  llvm::SmallVector<const ModuleDecl *, 4> Modules;
  for (const Operand &O : Args)
    forEachUserTypeIn(O.type(), [&](const ModuleDecl *Home, llvm::StringRef) {
      if (!llvm::is_contained(Modules, Home))
        Modules.push_back(Home);
      return false;
    });
  // The code of a template sees also those that are not exported: a type
  // works with the templates of other modules without telling everybody of
  // its operators. Any module may be the one that makes the instance, so
  // that cannot depend on which one asked.
  for (const ModuleDecl *M : Modules)
    addModule(C, M, Name, /*InTemplates=*/true);
  addFriends(C, Name, Args);
  if (Spelling == "==" || Spelling == "<=>")
    addReversed(C, Args, Free, FreeTemplates);

  Choice Found = resolve(C, Args);
  if (Made)
    *Made = Found;
  if (!Found)
    return invalid("no operator function fits");
  if (Markers)
    Found.Args.push_back(make<hir::Int>(0, Ctx.getInt32Type(), E->getLoc()));
  bool OnObject = isMember(Found.F) && (C.HasObject || Found.Reversed);
  hir::Call *Call =
      makeCall(Found, OnObject ? place(Args[Found.Reversed].E) : nullptr, E);
  if (Call) {
    Call->Virtual = Found.F->isMethod();
    Call->RightToLeft = Found.Reversed; // which is left to right as written
  }
  return typed(Call, E);
}

void TypedChecker::addReversed(Candidates &C, const Operands &Args, size_t Free,
                               size_t FreeTemplates) {
  const Operand &L = Args[0], &R = Args[1];
  // With two operands alike it would be the same again.
  if (L.K == Operand::Typed && R.K == Operand::Typed && L.type() == R.type() &&
      L.E->Cat == R.E->Cat)
    return;
  C.Reversed.append(C.Functions.begin() + Free, C.Functions.end());
  C.ReversedTemplates.append(C.Templates.begin() + FreeTemplates,
                             C.Templates.end());
  if (!R.isRecord())
    return;
  Candidates Members;
  Members.As = Candidates::Operator;
  Members.Site = C.Site;
  const RecordDecl *Class = R.type()->getRecordDecl();
  if (C.Functions.empty() && C.Templates.empty()) {
    addMembers(Members, Class, C.Name);
    C.SeveralBases |= Members.SeveralBases;
  } else {
    // What is written may do without them.
    Sema::DiagTrap Quiet;
    llvm::SaveAndRestore<Sema::DiagTrap *> Trapped(S.Trap, &Quiet);
    addMembers(Members, Class, C.Name);
    if (Members.SeveralBases)
      return;
  }
  C.ReversedScope = Members.Scope;
  llvm::append_range(C.Reversed, Members.Functions);
  llvm::append_range(C.ReversedTemplates, Members.Templates);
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

bool TypedChecker::arguments(llvm::ArrayRef<Expr *> Written, Operands &Out) {
  // "f(xs...)" is written out as "f(xs[0], xs[1])".
  if (!expand(Written))
    return false;
  for (Expr *E : Written)
    Out.push_back(check(E));
  return true;
}

bool TypedChecker::expand(llvm::ArrayRef<Expr *> &Args) {
  if (S.expandArgs(Args))
    return true;
  standalone(Args);
  fail("an expansion with an error");
  return false;
}

Operand TypedChecker::callPointer(CallExpr *E, hir::Expr *Callee,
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
Operand TypedChecker::callValue(CallExpr *E, Operand Callee, Operands &Args) {
  // "(&f)(a)", with several f.
  if (Callee.K == Operand::Functions) {
    Candidates C;
    C.Site = E;
    const FunctionNames &Names = *Callee.Names;
    if (!Names.Functions.empty()) {
      C.Name = Names.Functions[0]->getName();
      C.StaticOnly = Names.Functions[0]->getParent();
    } else {
      C.Name = Names.Templates[0]->getName();
      C.StaticOnly = Names.Templates[0]->getOuterClass();
    }
    C.Naming = C.StaticOnly;
    C.Functions.append(Names.Functions.begin(), Names.Functions.end());
    for (const TemplateDecl *T : Names.Templates)
      C.Templates.push_back({T, false});
    C.Written = Names.Written;
    Choice Found = resolve(C, Args);
    return Found ? typed(makeCall(Found, nullptr, E), E)
                 : invalid("no function fits");
  }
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
  C.Naming = C.ObjectClass = X->Ty->getRecordDecl();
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

Expr *TypedChecker::stdBuiltin(CallExpr *E, DeclRefExpr *Ref, bool &Failed) {
  llvm::StringRef Name = Ref->getName();
  const Decl *D = S.lookup(Name);
  auto Fail = [&](const llvm::Twine &Msg) {
    S.error(Ref->getLoc(), Msg, E->getRange());
    Failed = true;
    return nullptr;
  };
  if (D && !isa<UsingDecl>(D)) {
    // A variable, or a member of the class. Beside a function at namespace
    // scope "using namespace std;" makes two of it.
    const auto *F = dyn_cast<FunctionDecl>(D);
    const auto *T = dyn_cast<TemplateDecl>(D);
    if ((!F && !T) || (F && F->getParent()) || (T && T->getOuterClass()))
      return nullptr;
    return Fail("'" + Name +
                "' could be a function of the program or, "
                "because of 'using namespace', 'std::" +
                Name + "'; write the module in front of it");
  }
  llvm::ArrayRef<TypeRepr *> Types = Ref->getTemplateArgs();
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  std::optional<BuiltinFn> Fn = findBuiltinFn(Name);
  bool TakesType = Name == "forward" || Fn == BuiltinFn::Allocate ||
                   Fn == BuiltinFn::BitCast;
  if (Types.size() != TakesType)
    return Fail("'std::" + Name + "' takes " +
                (TakesType ? "one template argument, the type"
                           : "no template arguments"));
  TypeRepr *Type = TakesType ? Types[0] : nullptr;
  if (Fn)
    return S.Ctx.create<BuiltinCallExpr>(*Fn, Type, Args, E->getRange());
  if (Args.size() != 1)
    return Fail("'std::" + Name + "' takes one argument");
  return S.Ctx.create<MoveExpr>(Args[0], E->getRange(), Type);
}

Operand TypedChecker::call(CallExpr *E) {
  Expr *Callee = withoutParens(E->getCallee());
  if (auto *Ref = dyn_cast<DeclRefExpr>(Callee);
      Ref && Ref->canBeStdBuiltin()) {
    bool Failed = false;
    if (Expr *Std = stdBuiltin(E, Ref, Failed))
      return checkKind(Std);
    if (Failed)
      return invalid("a name of several modules");
  }
  Operands Args;
  if (!arguments(E->getArgs(), Args))
    return {};
  Candidates C;
  C.Site = E;
  // The object, for a member function, and the base it is named through.
  Operand Object;
  const RecordDecl *Naming = nullptr;
  bool Virtual = false;
  auto OnThis = [&] {
    Object = typed(thisObject(E), nullptr);
    C.OnThis = true;
    C.Naming = C.ObjectClass = S.implicitObjectClass();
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
    C.TemplatesOnly = Ref->hasTemplateArgs();
    C.Name = Ref->getName();
    addModule(C, M, C.Name);
    if (C.Functions.empty() && C.Templates.empty()) {
      S.lookupModuleFunctions(M, C.Name, Ref->getRange(), C.Functions);
      return invalid("no such function");
    }
  } else if (Ref) {
    Virtual = true;
    C.Written = Ref->getTemplateArgs();
    C.TemplatesOnly = Ref->hasTemplateArgs();
    llvm::StringRef Name = C.Name = Ref->getName();
    if (S.isOwnInitializerUse(Name, Ref->getRange()))
      return invalid("a variable in its own initializer");
    Decl *D = S.lookup(Name);
    if (D && !S.isMemberNameUnambiguous(D, Name, Ref->getLoc()))
      return invalid("a member of several bases");
    if (!S.isUsedNameUnambiguous(D, Name, Ref->getRange()))
      return invalid("a name of several modules");
    auto *F = llvm::dyn_cast_if_present<FunctionDecl>(D);
    auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
    if (Sema::isVariableTemplate(D) ||
        llvm::isa_and_present<VarDecl, ParamDecl, FieldDecl, ConstantDecl>(D))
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
      if (!NoObject &&
          !S.requireCapturedThis(Ref->getLoc(), Ref->getRange(),
                                 "'" + Name +
                                     "' is a member function, called on "
                                     "'this'"))
        return invalid("no 'this'");
      if (NoObject)
        C.StaticOnly = Owner;
      else
        OnThis();
      addMembers(C, NoObject ? Owner : Here, Name);
    } else {
      if (D) {
        Sema::FunctionSet Fns;
        S.findFunctionsHere(Name, Fns);
        addFunctions(C, Fns);
      }
      if (llvm::all_of(Args, [](const Operand &O) { return bool(O); }))
        addFriends(C, Name, Args);
      if (!D && C.Functions.empty() && C.Templates.empty()) {
        S.reportUndeclared(Name, Ref->getRange());
        return invalid("no such function");
      }
    }
  } else if (auto *M = dyn_cast<MemberExpr>(Callee)) {
    hir::Expr *Of = objectOf(M);
    if (!Of)
      return {};
    C.Name = M->getName();
    C.Naming = C.ObjectClass = Of->Ty->getRecordDecl();
    const RecordDecl *R = S.qualifiedMemberScope(M, C.ObjectClass, Naming);
    if (!R)
      return invalid("no such member");
    if (Naming)
      C.Naming = Naming;
    if (!Sema::hasMemberFunction(R, C.Name)) {
      if (R->findField(C.Name) && !M->hasTemplateArgs())
        return callValue(E, check(M), Args);
      S.error(M->getNameLoc(), "'" + R->getName() +
                                   "' has no member function '" + C.Name + "'" +
                                   S.insteadOfMember(R, C.Name));
      // "o.n < 3 && k > (2)", with a member template n in another class.
      if (M->hasTemplateArgs() && R->findField(C.Name))
        S.note(M->getNameLoc(),
               "'" + C.Name +
                   "' is a data member here, and the name of a "
                   "member template of some class, so the '<' was "
                   "read as the beginning of template arguments; "
                   "to compare, put the member in parentheses");
      S.note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return invalid("no such member function");
    }
    Virtual = M->getQualifier().empty();
    C.Written = M->getTemplateArgs();
    C.TemplatesOnly = M->hasTemplateArgs();
    Object = typed(Of, M->isArrow() ? nullptr : M->getBase());
    addMembers(C, R, M->getName());
  } else if (auto *Q = dyn_cast<EnumeratorExpr>(Callee);
             Q && S.namesMemberFunction(Q)) {
    const RecordDecl *R = S.resolveType(Q->getTypeRepr())->getRecordDecl();
    C.Written = Q->getTemplateArgs();
    C.TemplatesOnly = Q->hasTemplateArgs();
    C.Name = Q->getName();
    if (S.hasThisOf(R)) {
      OnThis();
      Naming = R;
    } else {
      C.StaticOnly = R;
    }
    C.Naming = R;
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
  // "Base::operator=(o)", which the compiler may have written.
  bool Assigns = Object && C.Name == "operator=";
  if (Assigns && !S.checkSettled(C.Scope, E->getLoc(), E->getRange()))
    return {};
  if (Assigns && C.Functions.empty() && C.Templates.empty()) {
    S.reportNotAssignable(C.Scope, E->getLoc(), E->getRange());
    return invalid("no assignment");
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
  // "A::f()" in a member function: on the A that *this is.
  if (Naming && C.OnThis && Found.F->isMethod() &&
      !S.checkUnambiguousBase(S.implicitObjectClass(), Naming, E->getLoc()))
    return {};
  hir::Call *Call = makeCall(Found, Object && Evaluated ? Object.E : nullptr,
                             E, Naming);
  if (!Call)
    return {};
  if (Assigns && Found.F->isDefaulted()) {
    const RecordDecl *R = Found.F->getParent();
    return typed(make<hir::AssignClass>(
                     toBase(toBase(place(Object.E), Naming), R),
                     Found.Args.back(), Found.F == R->getMoveAssignment(),
                     Call->Ty, E->getLoc()),
                 E);
  }
  Call->Virtual = Virtual;
  if (!Virtual && Found.F->isPure())
    S.noteCalledPure(Found.F, E->getLoc());
  Call->Site = E->getSiteLoc(/*CallsObject=*/false);
  if (Found.F->isDebugAssert())
    checkNoEffect(Call->Args[0]);
  return typed(Call, E);
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

Operand TypedChecker::check(Expr *E) {
  llvm::SaveAndRestore<llvm::SMLoc> At(S.UseLoc, E->getLoc());
  size_t Before = Parts.size();
  Operand O = checkKind(E);
  if (O.K != Operand::Typed)
    return O;
  if (!O.E->Written)
    O.E->Written = E;
  // A class is complete before anything uses an object of it, and an object
  // that is made here is destroyed in the end, wherever it ends up. Only
  // the call that is all of a decltype makes no object
  // ([dcl.type.decltype]).
  if (!S.requireComplete(O.type(), E) ||
      (O.isRecord() && !O.isPlace() && !S.isDecltypeCall(E) &&
       !S.checkDestroy(O.type(), E->getLoc(), E->getRange())))
    return invalid("an object that cannot be made");
  if (!S.Trap) {
    Parts.resize(Before);
    Parts.push_back(O.E);
  }
  return O;
}

Operand TypedChecker::checkKind(Expr *E) {
  llvm::SMLoc Loc = E->getLoc();
  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return integer(cast<IntegerLiteral>(E));
  case Expr::K_FloatLiteral: {
    auto *L = cast<FloatLiteral>(E);
    if (!S.checkFloatLiteral(L))
      return invalid("a literal that does not fit");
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
    std::optional<char> V = S.valueOf(cast<CharLiteral>(E));
    return V ? typed(make<hir::Int>(uint8_t(*V), Ctx.getCharType(), Loc), E)
             : invalid("a broken literal");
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
    // A list and a name are asked for as such, without the parentheses.
    if (O.K != Operand::List && O.K != Operand::Functions)
      O.Syntax = E;
    return O;
  }
  case Expr::K_DeclRef:
    return name(cast<DeclRefExpr>(E));
  case Expr::K_Enumerator:
    return qualifiedName(cast<EnumeratorExpr>(E));
  case Expr::K_This:
    return S.requireThis(E) ? typed(thisPointer(E), E) : invalid("no 'this'");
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
    return createWritten(L);
  }
  case Expr::K_PackElement: {
    // The pattern, where the names of the packs are one element of each.
    auto *P = cast<PackElementExpr>(E);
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
    const PackDecl *P = S.sizedPack(cast<SizeofPackExpr>(E));
    if (!P)
      return invalid("no such pack");
    return typed(make<hir::Int>(P->getElements().size(),
                                Ctx.getBuiltinType(BuiltinTypeKind::Size), Loc),
                 E);
  }
  case Expr::K_Fold:
    return fold(cast<FoldExpr>(E));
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
  }
  llvm_unreachable("not an expression of its own");
}

/// The nodes of an expression of literals: those of its operands, and the
/// one it is.
llvm::ArrayRef<Operand::OpenNode>
TypedChecker::opened(llvm::ArrayRef<OpenNode> L, llvm::ArrayRef<OpenNode> R,
                     hir::Expr *Whole, Expr *Written) {
  llvm::SmallVector<OpenNode, 8> All(L.begin(), L.end());
  All.append(R.begin(), R.end());
  All.push_back({Whole, Written});
  return Ctx.copyArray<OpenNode>(All);
}

Operand TypedChecker::integer(IntegerLiteral *E) {
  std::optional<uint64_t> Value = S.valueOf(E);
  if (!Value)
    return invalid("a broken literal");
  hir::Expr *L = make<hir::Int>(*Value, QualType(), E->getLoc());
  return Operand{Operand::Number, /*Plain=*/true, L, E, opened({}, {}, L, E)};
}

Operand TypedChecker::text(StringLiteral *E) {
  std::optional<std::string> Bytes = S.valueOf(E);
  if (!Bytes)
    return invalid("a broken literal");
  if (E->isCString())
    return typed(make<hir::String>(hir::Kind::String, Out.text(*Bytes),
                                   Ctx.getPointerType(
                                       Ctx.getCharType().withConst()),
                                   E->getLoc()),
                 E);
  const RecordDecl *View = S.stringViewClass(E);
  return View ? typed(make<hir::String>(hir::Kind::StringView, Out.text(*Bytes),
                                        View->getType(), E->getLoc()),
                      E)
              : Operand();
}

FunctionDecl *TypedChecker::chooseFunction(const Operand &O, QualType Want,
                                           bool *Ambiguous) {
  const FunctionType *Wanted = nullptr;
  if (Want && Want.getNonReferenceType()->isFunctionPointer())
    Wanted =
        cast<FunctionType>(Want.getNonReferenceType()->getPointee().getType());
  return S.chooseFunction(*O.Names, Wanted, O.loc(), O.range(), Ambiguous);
}

hir::Expr *TypedChecker::functionValue(FunctionDecl *F, Expr *E) {
  auto *Ref = dyn_cast<DeclRefExpr>(E);
  std::string Name;
  if (Ref && Ref->getQualifier().empty())
    Name = Ref->getName();
  else if (Ref)
    Name = (Ref->getQualifier() + "::" + Ref->getName()).str();
  else
    Name = F->getParent()->getQualifiedName() + "::" + F->getName().str();
  QualType T = S.pointedToType(F, E, Name);
  if (auto *Q = dyn_cast<EnumeratorExpr>(E); T && Q) {
    const RecordDecl *Naming = S.quietClassOf(Q);
    Sema::MemberAccess Named = Sema::accessViaUsing(Naming, F, F->getParent());
    if (!S.checkMemberAccess(Named.Class, F, Named.Access, Q->getNameLoc(),
                             Naming, /*Object=*/nullptr, Named.Via))
      return nullptr;
  }
  return T ? make<hir::Function>(F, Ctx.getPointerType(T), E->getLoc())
           : nullptr;
}

/// What a name stands for: a constant, an object, or functions.
Operand TypedChecker::named(const Sema::Named &N, Expr *E) {
  llvm::SMLoc Loc = E->getLoc();
  if (!N.D && N.Functions.size() == 1 && N.Templates.empty())
    return typed(functionValue(N.Functions[0], E), E);
  if (!N.D) {
    Operand O{Operand::Functions, false, nullptr, E};
    O.Names = Ctx.create<FunctionNames>(FunctionNames{
        Ctx.copyArray<FunctionDecl *>(N.Functions),
        Ctx.copyArray<const TemplateDecl *>(N.Templates), N.Written});
    return O;
  }
  S.warnDeprecated(N.D, Loc);
  // A template parameter that is a value of a class is a const object that
  // lives as long as the program; any other is the value.
  if (const auto *D = dyn_cast<ConstantDecl>(N.D); D && D->getArg().Other) {
    const TemplateValue *V = D->getArg().Other;
    if (N.Ty->isRecord())
      return typed(make<hir::Const>(V->Object, N.Ty.withConst(),
                                    hir::Category::Place, Loc),
                   E);
    return typed(make<hir::Const>(V->Value, N.Ty, hir::Category::Value, Loc),
                 E);
  }
  if (N.isConstant()) {
    uint64_t Value = N.Holds ? *N.Holds
                     : isa<ConstantDecl>(N.D)
                         ? cast<ConstantDecl>(N.D)->getValue()
                         : cast<EnumeratorDecl>(N.D)->getValue();
    return typed(make<hir::Int>(Value, N.Ty, Loc), E);
  }
  if (const auto *V = dyn_cast<VarDecl>(N.D); V && V->isGlobal())
    return typed(make<hir::Global>(V, N.Ty, Loc), E);
  // What a lambda captured is a variable to the code in it.
  const auto *F = dyn_cast<FieldDecl>(N.D);
  const RecordDecl *Class = S.currentClass();
  if (!F || (Class && Class->getClosure() &&
             llvm::is_contained(Class->getFields(), F)))
    return typed(variable(N.D, N.Ty, Loc), E);
  hir::Expr *This = thisObject(E);
  // "sizeof(S::m)": where nothing is evaluated a member can be named without
  // an object ([expr.prim.id.general]/3). This one is there for its type.
  if (!This && S.Unevaluated)
    This = make<hir::Deref>(
        make<hir::This>(E, Ctx.getPointerType(F->getOwner()->getType()), Loc),
        Loc);
  return This ? typed(field(toBase(This, N.Through), F, Loc), E) : Operand();
}

Operand TypedChecker::name(DeclRefExpr *E) {
  Sema::Named N;
  return S.resolveName(E, N) ? named(N, E) : invalid("a name");
}

Operand TypedChecker::qualifiedName(EnumeratorExpr *E) {
  Sema::Named N;
  return S.resolveName(E, N) ? named(N, E) : invalid("a name");
}

Operand TypedChecker::unary(UnaryExpr *E) {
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
      O.Open = opened(O.Open, {}, O.E, E);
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
    // C++'s "+[](int32_t x) { ... }", for the pointer the lambda converts
    // to: '+' is for numbers here.
    if (Op == UnaryOp::Plus && R && R->isClosure() &&
        llvm::any_of(R->getMethods(), [](const FunctionDecl *F) {
          return F->isClosureConversion();
        })) {
      S.error(E->getOpLoc(),
              "operator '+' needs a number, but the operand is a lambda; to "
              "get a function pointer, name its type: 'using Fn = "
              "R(*)(Args...);', then 'Fn f = [](...) { ... };' or "
              "'Fn{[](...) { ... }}'",
              E->getOperand()->getRange());
      return invalid("no such operator");
    }
    Operands Args{O};
    return callOperator(getSpelling(Op), Args, E, isPostfix(Op) ? 1 : 0);
  }

  auto Needs = [&](const char *Wanted) {
    S.error(E->getOpLoc(),
            std::string("operator '") + getSpelling(Op) + "' needs " + Wanted +
                ", but the operand has type '" + toString(T) + "'",
            E->getOperand()->getRange());
    return invalid("no such operator");
  };
  switch (Op) {
  case UnaryOp::Plus:
  case UnaryOp::Minus:
  case UnaryOp::BitNot:
  case UnaryOp::LogicalNot:
    if (!(Op == UnaryOp::LogicalNot ? T->isBool()
          : Op == UnaryOp::BitNot   ? T->isInteger()
                                    : T->isArithmetic()))
      return Needs(Op == UnaryOp::LogicalNot ? "a 'bool'"
                   : Op == UnaryOp::BitNot   ? "an integer"
                                             : "a number");
    if (Op == UnaryOp::Plus)
      return typed(value(O.E), E);
    return typed(make<hir::Unary>(Op, value(O.E), T, Loc), E);
  case UnaryOp::Deref:
    if (!T->isPointer())
      return Needs("a pointer");
    // "*fp" is the function, whose value is the pointer again.
    if (T->isFunctionPointer())
      return typed(value(O.E), E);
    if (T->getPointee()->isVoid()) {
      S.error(E->getOpLoc(), "cannot dereference a 'void*'; cast it to the "
                             "pointer type it really is first",
              E->getOperand()->getRange());
      return invalid("a pointer to nothing in particular");
    }
    return typed(make<hir::Deref>(value(O.E), Loc), E);
  case UnaryOp::AddrOf:
    if (!O.isPlace() && T->isFunctionPointer())
      return typed(O.E, E);
    if (!O.isLValue()) {
      S.error(E->getOpLoc(), "cannot take the address of a temporary value",
              E->getOperand()->getRange());
      return invalid("the address of a temporary");
    }
    return typed(make<hir::AddrOf>(O.E, Ctx.getPointerType(O.type()), Loc), E);
  case UnaryOp::PreInc:
  case UnaryOp::PreDec:
  case UnaryOp::PostInc:
  case UnaryOp::PostDec:
    if (!mayChange(O, E->getOpLoc(),
                   Op == UnaryOp::PreInc || Op == UnaryOp::PostInc
                       ? "increment"
                       : "decrement"))
      return {};
    if (!T->isArithmetic() &&
        !(T->isPointer() && !T->getPointee()->isVoid() &&
          !T->getPointee()->isFunction()))
      return Needs("a number or an object pointer");
    return typed(
        make<hir::Step>(O.E, Op == UnaryOp::PreInc || Op == UnaryOp::PostInc,
                        isPostfix(Op), T, Loc),
        E);
  }
  llvm_unreachable("unknown unary operator");
}

Operand TypedChecker::binary(BinaryExpr *E) {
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
    Choice Made;
    Operand Call = callOperator(Ordered ? "<=>"
                                : Not   ? "=="
                                        : getSpelling(Op),
                                Args, E, 0, &Made);
    // What "b <=> a" answers is turned round again.
    bool Turned = Made.Reversed && Op == BinaryOp::Spaceship;
    if (!Call || !(Ordered || Not || Turned))
      return Call;
    hir::Expr *Answer = value(Call.E);
    if (Not)
      return typed(make<hir::Unary>(UnaryOp::LogicalNot, Answer, Answer->Ty,
                                    E->getLoc()),
                   E);
    return typed(make<hir::Order>(Made.Reversed ? mirrored(Op) : Op, Answer,
                                  Turned ? Answer->Ty : Ctx.getBoolType(),
                                  E->getLoc()),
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
    return Operand{Operand::Number, L.Plain && Together && R.Plain, Whole, E,
                   opened(L.Open, Together ? R.Open : llvm::ArrayRef<OpenNode>(),
                          Whole, E)};
  }
  // Otherwise a literal takes the type of the operand next to it.
  bool AlongL = !IsShift || R.Plain;
  if (LOpen)
    L = settle(L, R.type());
  if (ROpen)
    R = settle(R, AlongL ? L.type() : QualType());
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr) {
    bool AIsBool = isCondition(L), BIsBool = isCondition(R);
    if (L && R && !(AIsBool && BIsBool))
      S.reportOperands(E, Op, L.type(), R.type());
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
  auto Wrong = [&]() -> hir::Expr * {
    S.reportOperands(E, Op, A, B);
    return fail("no such operator");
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
    return Alike && A->isArithmetic() ? Is(A) : Wrong();
  case BinaryOp::Rem:
  case BinaryOp::BitAnd:
  case BinaryOp::BitXor:
  case BinaryOp::BitOr:
    return Alike && A->isInteger() ? Is(A) : Wrong();
  case BinaryOp::Shl:
  case BinaryOp::Shr:
    return A->isInteger() && B->isInteger() ? Is(A) : Wrong();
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
                ((Equality || Op == BinaryOp::Spaceship) && A->isBool()) ||
                (Equality && A->isNullPtr())))
    return Is(Answer());
  auto Pointer = [&](QualType T) {
    return T->isPointer() || (Equality && T->isNullPtr());
  };
  // Functions are not in any order: only == and != compare them.
  if (Pointer(A) && Pointer(B) &&
      (Equality || !(A->isFunctionPointer() || B->isFunctionPointer())))
    if (QualType Common = S.compositePointerType(A, B)) {
      L = convertValue(L, Common);
      R = convertValue(R, Common);
      return Is(Answer());
    }
  return Wrong();
}

Operand TypedChecker::assignClass(BinaryExpr *E, Operand To) {
  QualType T = To.type().withoutConst();
  const RecordDecl *R = T->getRecordDecl();
  bool Plain = E->getOp() == BinaryOp::Assign;
  // Not to a const object, unless there is an operator= for const objects:
  // of a class that stands for another object, which is what is assigned
  // to.
  llvm::SmallVector<FunctionDecl *, 4> Declared;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  if (Plain)
    Sema::memberOverloads(R, "operator=", &Declared, &Templates);
  // Nor to a temporary one (spec §5.6): the value would be lost. Unless
  // the operator= says that it is for those too, as one for const objects
  // does: "std::tie(a, b) = f();", "at(v, i) = x;".
  bool Temporary = Plain && !To.isLValue();
  auto RejectTemporary = [&] {
    S.error(E->getOpLoc(),
            "cannot assign to a temporary object: the value would be lost "
            "with it; a class that stands for another object declares its "
            "'operator=' const, and can be assigned to here",
            E->getLHS()->getRange());
    return invalid("assignment to a temporary");
  };
  auto TakesTemporary = [](const FunctionDecl *F) {
    return F->takesConstObject() || F->isForRValues();
  };
  if (Temporary && llvm::none_of(Declared, TakesTemporary) &&
      llvm::none_of(Templates, [&](const TemplateDecl *T) {
        return TakesTemporary(cast<FunctionDecl>(T->getPattern()));
      })) {
    check(E->getRHS());
    return RejectTemporary();
  }
  bool Changes =
      !Plain || Temporary ||
      llvm::any_of(Declared, [](auto *F) { return F->takesConstObject(); }) ||
      llvm::any_of(
          Templates,
          [](auto *T) {
            return cast<FunctionDecl>(T->getPattern())->takesConstObject();
          }) ||
      S.mayChange(To.Syntax, To.type(), /*IsLValue=*/true, namedBy(To),
                  E->getOpLoc(), "assign to");
  Operand From = check(E->getRHS());
  if (!Changes || (Plain && !S.checkSettled(R, E->getOpLoc(), E->getRange())))
    return {};
  if (Plain) {
    // The templates have no say in assigning an object of the class itself.
    if (From && From.isRecord() && From.type()->getRecordDecl() == R)
      Templates.clear();
    if (Declared.empty() && Templates.empty() && !R->getCopyAssignment() &&
        !R->getMoveAssignment()) {
      S.reportNotAssignable(R, E->getOpLoc(), E->getLHS()->getRange());
      return invalid("no assignment");
    }
    if (!From)
      return From;
    // Another "operator=" is not what was meant, if the class would have
    // had one for this but for its requires clause.
    if (From.isRecord() && From.type()->getRecordDecl() == R &&
        !R->getCopyAssignment() &&
        (From.isLValue() || !R->getMoveAssignment()) &&
        !S.whyDropped(R, /*Assignment=*/true, !From.isLValue()).empty()) {
      S.reportNotAssignable(R, E->getOpLoc(), E->getLHS()->getRange());
      return invalid("no assignment");
    }
    if (Temporary && Declared.empty() && Templates.empty())
      return RejectTemporary();
    // A class that is copied bit by bit is stored like a number.
    if (Declared.empty() && Templates.empty() && R->hasTrivialCopy()) {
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
  if (!From)
    return From;
  if (From.K == Operand::Number && !From.Plain)
    From = settle(From);
  Operands Args{To, From};
  Choice Made;
  Operand Result = callOperator(getSpelling(E->getOp()), Args, E, 0, &Made);
  if (!Result)
    return {};
  const FunctionDecl *F = Made.F;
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
    return typed(
        make<hir::AssignClass>(place(To.E), Made.Args.back(),
                               F == F->getParent()->getMoveAssignment(),
                               Result.E->Ty, E->getLoc()),
        E);
  cast<hir::Call>(Result.E)->RightToLeft = true;
  return Result;
}

Operand TypedChecker::assignment(BinaryExpr *E) {
  Operand To = settle(check(E->getLHS()));
  if (!To) { // the other side can have errors of its own
    standalone(E->getRHS());
    return To;
  }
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
      cast<hir::Call>(Result.E)->RightToLeft = true;
    return Result;
  }
  From = settle(From, T);
  if (!From || !mayChange(To, E->getOpLoc(), "assign to"))
    return {};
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
    if (Sum && Sum->Ty != T) {
      S.error(E->getOpLoc(),
              std::string("the result of '") + getSpelling(E->getOp()) +
                  "' has type '" + toString(Sum->Ty) +
                  "' and cannot be stored back into '" + toString(T) + "'");
      return invalid("a result of another type");
    }
    if (!Sum)
      return {};
  }
  return V ? typed(make<hir::Assign>(Op, To.E, V, T, E->getLoc()), E)
           : Operand();
}

Operand TypedChecker::conditional(ConditionalExpr *E) {
  llvm::SMLoc Loc = E->getLoc();
  hir::Expr *If = condition(E->getCond());
  Operand Then = check(E->getThen()), Else = check(E->getElse());
  if (!If || !Then || !Else)
    return {};
  if (Then.K == Operand::Number && Else.K == Operand::Number) {
    hir::Expr *Whole = make<hir::Cond>(If, Then.E, Else.E, QualType(),
                                       Category::Value, Loc);
    return Operand{Operand::Number, false, Whole, E,
                   opened(Then.Open, Else.Open, Whole, E)};
  }
  Then = settle(Then, Else.type());
  Else = settle(Else, Then.type());
  if (!Then || !Else)
    return {};
  QualType T = Then.type(), F = Else.type();
  auto Is = [&](hir::Expr *A, hir::Expr *B, QualType Ty, Category C) {
    return A && B ? typed(make<hir::Cond>(If, A, B, Ty, C, Loc), E) : Operand();
  };
  // A new object, which like the result of a call is not const.
  auto Makes = [&](hir::Expr *A, hir::Expr *B, QualType Ty) {
    return Is(newValue(A, Then, ConversionSite::Initialization),
              newValue(B, Else, ConversionSite::Initialization),
              Ty.withoutConst(), Category::Value);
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
    return Makes(Then.E, Else.E, T);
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

Operand TypedChecker::subscript(SubscriptExpr *E) {
  Operands Args{settle(check(E->getBase()))};
  if (!arguments(E->getArgs(), Args) || !Args[0])
    return {};
  if (Args[0].isRecord()) {
    Operand Result = callOperator("[]", Args, E);
    if (Result)
      cast<hir::Call>(Result.E)->Site = E->getLBracketLoc();
    return Result;
  }
  for (Operand &O : llvm::drop_begin(Args))
    O = settle(O);
  if (llvm::any_of(Args, [](const Operand &O) { return !O; }))
    return {};
  // Only pointers can be indexed, and that is unchecked (spec §4.3).
  auto Wrong = [&](llvm::SMLoc Loc, llvm::SMRange Range, const llvm::Twine &W) {
    S.error(Loc, W, Range);
    return invalid("nothing that can be indexed");
  };
  Expr *Base = E->getBase();
  QualType T = Args[0].type().withoutConst();
  if (!T->isPointer() || T->getPointee()->isVoid() ||
      T->getPointee()->isFunction())
    return Wrong(Base->getLoc(), Base->getRange(),
                 "cannot index a value of type '" + toString(T) + "'");
  if (Args.size() != 2)
    return Wrong(E->getLBracketLoc(), E->getRange(),
                 "a pointer takes one index, but " +
                     llvm::Twine(Args.size() - 1) +
                     " were given; only a class with such an 'operator[]' "
                     "takes another number");
  hir::Expr *At = value(Args[1].E);
  if (!At->Ty->isInteger())
    return Wrong(Args[1].Syntax->getLoc(), Args[1].Syntax->getRange(),
                 "an index must be an integer, not '" +
                     toString(At->Ty.withoutConst()) + "'");
  return typed(make<hir::Index>(value(Args[0].E), At, E->getLoc()), E);
}

hir::Expr *TypedChecker::objectOf(MemberExpr *E) {
  hir::Expr *X = adapt(check(E->getBase()), {});
  if (!X || !X->Ty)
    return nullptr;
  auto Wrong = [&](const std::string &What) {
    S.error(E->getNameLoc(), What, E->getBase()->getRange());
    return fail("no object");
  };
  auto Quoted = [](QualType T) {
    return "'" + toString(T.withoutConst()) + "'";
  };
  auto NoMembers = [&](QualType T) {
    return Wrong("type " + Quoted(T) + " has no members");
  };
  if (!E->isArrow()) {
    if (X->Ty->isPointer() && X->Ty->getPointee()->isRecord())
      return Wrong("the operand is a pointer of type " + Quoted(X->Ty) +
                   "; use '->'");
    return X->Ty->isRecord() ? place(X) : NoMembers(X->Ty);
  }
  // The operator-> of an object gives a pointer, or another object with
  // one.
  llvm::SmallPtrSet<const FunctionDecl *, 4> Asked;
  while (X->Ty->isRecord()) {
    const RecordDecl *R = X->Ty->getRecordDecl();
    bool Const = X->Ty.isConst(), Any = false;
    const FunctionDecl *Arrow = nullptr;
    for (const FunctionDecl *F : R->getMethods()) {
      if (F->getOperatorSpelling() != "->")
        continue;
      Any = true;
      if (F->getReturnType() &&
          F->acceptsObject(Const, X->Cat != Category::Place) &&
          (!Arrow || (!Const && Arrow->takesConstObject())))
        Arrow = F;
    }
    if (!Arrow && Any)
      return Wrong("cannot use '->' on a const object of type " +
                   Quoted(X->Ty) +
                   " because its 'operator->' is not a const member function");
    if (!Arrow && !Asked.empty())
      return Wrong("'operator->' gives an object of type " + Quoted(X->Ty) +
                   ", which has no 'operator->' of its own");
    if (!Arrow)
      break;
    if (!Asked.insert(Arrow).second)
      return Wrong("'->' never gets to a pointer: the 'operator->' of " +
                   Quoted(X->Ty) + " leads back to it");
    if (!S.checkMemberAccess(R, Arrow, Arrow->getAccess(), E->getNameLoc(),
                             X->Ty->getRecordDecl(), X->Ty->getRecordDecl()) ||
        S.rejectDeleted(Arrow, E->getNameLoc(), E->getBase()->getRange()) ||
        !(X = callOn(Arrow, X, E->getBase())))
      return nullptr;
  }
  if (!X->Ty->isPointer())
    return Wrong(!Asked.empty()
                     ? "'operator->' gives an object of type " +
                           Quoted(X->Ty) +
                           ", which has no 'operator->' of its own"
                     : "'->' needs a pointer or an object with 'operator->', "
                       "but the operand has type " +
                           Quoted(X->Ty) + "; use '.'");
  if (!X->Ty->getPointee()->isRecord())
    return NoMembers(X->Ty->getPointee());
  // Not before now: a pointer to it does not need what is in the class.
  if (!X->Ty->getPointee()->getRecordDecl()->isMade() &&
      !S.requireComplete(X->Ty->getPointee(), E))
    return nullptr;
  return make<hir::Deref>(value(X), E->getLoc());
}

Operand TypedChecker::member(MemberExpr *E) {
  hir::Expr *Object = objectOf(E);
  if (!Object)
    return {};
  const RecordDecl *Through = nullptr;
  const RecordDecl *R =
      S.qualifiedMemberScope(E, Object->Ty->getRecordDecl(), Through);
  if (!R)
    return invalid("no such member");
  Sema::Named N;
  const RecordDecl *Of = Object->Ty->getRecordDecl();
  if (!S.resolveMember(E, R, Through ? Through : Of, Of, N))
    return invalid("no such member");
  const auto *F = llvm::dyn_cast_or_null<FieldDecl>(N.D);
  if (!F) {
    // "o.N", "o.f": a static member. The object is evaluated all the same.
    Operand Member = named(N, E);
    const FunctionDecl *Fn = N.D ? nullptr : N.Functions[0];
    if (!Member ||
        (Fn && !S.checkMemberAccess(R, Fn, Fn->getAccess(), E->getNameLoc(),
                                    Through ? Through : Of)))
      return {};
    return typed(make<hir::Sequence>(Out.list({Object, Member.E}),
                                     Member.type(), Member.E->Cat, E->getLoc()),
                 E);
  }
  S.warnDeprecated(F, E->getNameLoc());
  return typed(field(toBase(Object, Through), F, E->getLoc()), E);
}

Operand TypedChecker::move(MoveExpr *E) {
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
