#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

/// Looks through parentheses.
Expr *ignoreParens(Expr *E) {
  while (auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  return E;
}

/// Whether E is an integer literal, possibly signed and parenthesized:
/// 1, -1, (1), -(1). Such an expression takes its type from context.
bool isIntegerLiteralForm(Expr *E) {
  while (true) {
    E = ignoreParens(E);
    auto *U = dyn_cast<UnaryExpr>(E);
    if (!U || (U->getOp() != UnaryOp::Plus && U->getOp() != UnaryOp::Minus))
      break;
    E = U->getOperand();
  }
  return isa<IntegerLiteral>(E);
}

/// "a += b" is checked as "a + b".
BinaryOp getUnderlyingOp(BinaryOp Op) {
  switch (Op) {
  case BinaryOp::MulAssign:
    return BinaryOp::Mul;
  case BinaryOp::DivAssign:
    return BinaryOp::Div;
  case BinaryOp::RemAssign:
    return BinaryOp::Rem;
  case BinaryOp::AddAssign:
    return BinaryOp::Add;
  case BinaryOp::SubAssign:
    return BinaryOp::Sub;
  case BinaryOp::ShlAssign:
    return BinaryOp::Shl;
  case BinaryOp::ShrAssign:
    return BinaryOp::Shr;
  case BinaryOp::AndAssign:
    return BinaryOp::BitAnd;
  case BinaryOp::XorAssign:
    return BinaryOp::BitXor;
  case BinaryOp::OrAssign:
    return BinaryOp::BitOr;
  default:
    llvm_unreachable("not a compound assignment");
  }
}

/// bool and char are stored as integers but are not integer types. An
/// explicit cast may still convert between all of them.
bool isNumericLike(QualType T) {
  return T->isArithmetic() || T->isBool() || T->isChar();
}

} // namespace

//===----------------------------------------------------------------------===//
// Conversions
//===----------------------------------------------------------------------===//

bool Sema::isImplicitlyConvertible(QualType From, QualType To) const {
  const Type *F = From.getType();
  const Type *T = To.getType();
  if (F == T)
    return true;

  // Integers: only when every value of From is also a value of To.
  if (F->isInteger() && T->isInteger()) {
    unsigned FW = F->getIntegerWidth();
    unsigned TW = T->getIntegerWidth();
    if (F->isSignedInteger() == T->isSignedInteger())
      return TW >= FW;
    // unsigned -> signed needs one more bit; signed -> unsigned never works.
    return !F->isSignedInteger() && TW > FW;
  }

  if (F->isBuiltin(BuiltinTypeKind::Float) &&
      T->isBuiltin(BuiltinTypeKind::Double))
    return true;

  if (T->isPointer()) {
    if (F->isNullPtr())
      return true;
    if (!F->isPointer())
      return false;
    // T* -> const T*, and any object pointer -> void*. Constness of the
    // pointee may be added but never dropped.
    QualType FP = F->getPointee();
    QualType TP = T->getPointee();
    if (FP.isConst() && !TP.isConst())
      return false;
    return TP->isVoid() || FP.getType() == TP.getType();
  }
  return false;
}

Expr *Sema::implicitCast(Expr *E, QualType To) {
  To = To.withoutConst();
  if (E->getType().getType() == To.getType())
    return E;
  return Ctx.create<ImplicitCastExpr>(E, To);
}

Expr *Sema::convertTo(Expr *E, QualType To, ConversionSite Site) {
  QualType From = E->getType();
  if (!From || !To)
    return nullptr; // an error was already reported
  if (To->isReference())
    return bindReference(E, To, Site);
  if (isImplicitlyConvertible(From, To)) {
    // Initializing a class object from an existing one copies it.
    static const char *const Actions[] = {"copy", "copy", "pass a copy of",
                                          "return a copy of"};
    if (To->isRecord() && requiresCopy(E) &&
        !requireCopyable(To, E, Actions[static_cast<int>(Site)]))
      return nullptr;
    return implicitCast(E, To);
  }

  std::string F = "'" + toString(From.withoutConst()) + "'";
  std::string T = "'" + toString(To.withoutConst()) + "'";
  std::string Msg;
  switch (Site) {
  case ConversionSite::Initialization:
    Msg = "cannot initialize a variable of type " + T +
          " with a value of type " + F;
    break;
  case ConversionSite::Assignment:
    Msg = "cannot assign a value of type " + F + " to an object of type " + T;
    break;
  case ConversionSite::Argument:
    Msg = "cannot pass a value of type " + F + " to a parameter of type " + T;
    break;
  case ConversionSite::Return:
    Msg = "cannot return a value of type " + F + " from a function returning " +
          T;
    break;
  }
  // Say how to ask for the conversion when asking is all that is missing.
  if (isNumericLike(From) && isNumericLike(To))
    Msg += "; only conversions that keep every value happen implicitly, so "
           "write this one out: '" +
           toString(To.withoutConst()) + "(...)'";
  error(E->getLoc(), Msg, E->getRange());
  return nullptr;
}

bool Sema::requiresCopy(const Expr *E) {
  if (E->isLValue())
    return true;
  switch (E->getKind()) {
  case Expr::K_Paren:
    return requiresCopy(cast<ParenExpr>(E)->getInner());
  case Expr::K_Cast:
    return requiresCopy(cast<CastExpr>(E)->getOperand());
  case Expr::K_ImplicitCast:
    return requiresCopy(cast<ImplicitCastExpr>(E)->getOperand());
  case Expr::K_Conditional:
    return requiresCopy(cast<ConditionalExpr>(E)->getThen()) ||
           requiresCopy(cast<ConditionalExpr>(E)->getElse());
  case Expr::K_InitList: // T{...} builds the object where it is wanted
  case Expr::K_Call:     // and so does a function returning T
    return false;
  default:
    return true; // f().m and the like: part of another object
  }
}

bool Sema::requireCopyable(QualType T, const Expr *E, const char *Action) {
  const RecordDecl *R = T->getRecordDecl();
  if (R->isCopyable())
    return true;
  // Name the member that stands in the way, if it is not the class itself.
  std::string Why;
  if (R->getDestructor()) {
    Why = "'" + R->getName().str() + "' declares a destructor";
  } else {
    for (const FieldDecl *F : R->getFields())
      if (F->getType() && F->getType()->isRecord() &&
          !F->getType()->getRecordDecl()->isCopyable()) {
        Why = "its member '" + F->getName().str() + "' cannot be copied";
        break;
      }
  }
  error(E->getLoc(),
        llvm::Twine("cannot ") + Action + " an object of type '" +
            toString(T.withoutConst()) + "' because " + Why +
            "; such a class can only be copied or moved once it declares "
            "how, and that is not implemented yet",
        E->getRange());
  return false;
}

int Sema::conversionRank(const Expr *E, QualType To) const {
  QualType From = E->getType();
  if (To->isReference()) {
    QualType Referent = To->getReferent();
    bool SameType = From.getType() == Referent.getType();
    if (E->isLValue() && SameType && (Referent.isConst() || !From.isConst()))
      return 0;
    if (Referent.isConst() && isImplicitlyConvertible(From, Referent))
      return SameType ? 0 : 1;
    return -1;
  }
  if (!isImplicitlyConvertible(From, To))
    return -1;
  return From.getType() == To.getType() ? 0 : 1;
}

Expr *Sema::bindReference(Expr *E, QualType RefTy, ConversionSite Site) {
  QualType Referent = RefTy->getReferent();
  QualType From = E->getType();
  bool SameType = From.getType() == Referent.getType();

  // The normal case: the reference becomes another name for the object E
  // names. The reference may promise more constness than the object has,
  // never less.
  if (E->isLValue() && SameType && (Referent.isConst() || !From.isConst()))
    return E;

  // "const T&" also accepts a value that is not an object yet: a temporary,
  // or something that first has to be converted to T. The value is put in
  // a temporary object and the reference refers to that. The result of
  // this function is then an rvalue, which is how code generation knows.
  if (Referent.isConst()) {
    if (isImplicitlyConvertible(From, Referent))
      return implicitCast(E, Referent);
    // Fall back to the message for an ordinary conversion to T.
    return convertTo(E, Referent.withoutConst(), Site);
  }

  std::string Ref = "'" + toString(RefTy) + "'";
  if (!E->isLValue())
    error(E->getLoc(),
          "cannot bind a reference of type " + Ref +
              " to a temporary value; it needs an object to refer to. Use '" +
              toString(Ctx.getReferenceType(Referent.withConst())) +
              "' to accept temporaries",
          E->getRange());
  else if (SameType)
    error(E->getLoc(),
          "cannot bind a reference of type " + Ref +
              " to a const object; that would allow modifying it",
          E->getRange());
  else
    error(E->getLoc(),
          "cannot bind a reference of type " + Ref +
              " to an object of type '" + toString(From.withoutConst()) +
              "'; the types must be the same",
          E->getRange());
  return nullptr;
}

bool Sema::requireModifiableLValue(const Expr *E, llvm::SMLoc OpLoc,
                                   const char *Action) {
  if (!E->isLValue()) {
    error(OpLoc,
          llvm::Twine("cannot ") + Action +
              " a temporary value; the operand must name an object: a "
              "variable, '*p', 'p[i]' or a member of one",
          E->getRange());
    return false;
  }
  if (E->getType().isConst()) {
    error(OpLoc, llvm::Twine("cannot ") + Action + " a const object",
          E->getRange());
    return false;
  }
  return true;
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

QualType Sema::checkExpr(Expr *E, QualType Hint) {
  // A destination of type "T&" asks for a T.
  Hint = Hint.getNonReferenceType();

  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return checkIntegerLiteral(cast<IntegerLiteral>(E), Hint,
                               /*Negated=*/false);

  case Expr::K_FloatLiteral: {
    // 1.5 is a double and 1.5f is a float (spec §1).
    bool IsFloat = cast<FloatLiteral>(E)->getText().ends_with_insensitive("f");
    E->setType(Ctx.getBuiltinType(IsFloat ? BuiltinTypeKind::Float
                                          : BuiltinTypeKind::Double));
    return E->getType();
  }

  case Expr::K_BoolLiteral:
    E->setType(Ctx.getBoolType());
    return E->getType();

  case Expr::K_CharLiteral: {
    auto *C = cast<CharLiteral>(E);
    llvm::StringRef Body = C->getText().drop_front().drop_back();
    std::string Bytes;
    if (!decodeLiteralBody(Body, llvm::SMLoc::getFromPointer(Body.data()),
                           Bytes) ||
        Bytes.size() != 1)
      return {}; // the lexer reported what was wrong
    C->setValue(static_cast<uint8_t>(Bytes[0]));
    E->setType(Ctx.getCharType());
    return E->getType();
  }

  case Expr::K_StringLiteral: {
    auto *S = cast<StringLiteral>(E);
    if (!S->isCString()) {
      error(E->getLoc(),
            "a string literal has type 'std::string_view', which is not "
            "implemented yet; write c\"...\" for a 'const char*'",
            E->getRange());
      return {};
    }
    llvm::StringRef Body = S->getText().drop_front(2).drop_back(); // c" ... "
    std::string Bytes;
    if (!decodeLiteralBody(Body, llvm::SMLoc::getFromPointer(Body.data()),
                           Bytes))
      return {};
    S->setBytes(Ctx.copyString(Bytes));
    E->setType(Ctx.getPointerType(Ctx.getCharType().withConst()));
    return E->getType();
  }

  case Expr::K_NullptrLiteral:
    E->setType(Ctx.getBuiltinType(BuiltinTypeKind::NullPtr));
    return E->getType();

  case Expr::K_DeclRef:
    return checkDeclRef(cast<DeclRefExpr>(E));

  case Expr::K_Paren: {
    // Parentheses change nothing: same type, same value category.
    Expr *Inner = cast<ParenExpr>(E)->getInner();
    if (!checkExpr(Inner, Hint))
      return {};
    E->setType(Inner->getType(), Inner->isLValue());
    return E->getType();
  }

  case Expr::K_Unary:
    return checkUnary(cast<UnaryExpr>(E), Hint);
  case Expr::K_Binary:
    return checkBinary(cast<BinaryExpr>(E), Hint);
  case Expr::K_Conditional:
    return checkConditional(cast<ConditionalExpr>(E), Hint);
  case Expr::K_Call:
    return checkCall(cast<CallExpr>(E));
  case Expr::K_Subscript:
    return checkSubscript(cast<SubscriptExpr>(E));
  case Expr::K_Cast:
    return checkCast(cast<CastExpr>(E));
  case Expr::K_Member:
    return checkMember(cast<MemberExpr>(E));
  case Expr::K_InitList:
    return checkInitList(cast<InitListExpr>(E));
  case Expr::K_This:
    return checkThis(cast<ThisExpr>(E));
  case Expr::K_ImplicitCast:
    llvm_unreachable("implicit casts are only created by Sema");
  }
  llvm_unreachable("unknown expression kind");
}

QualType Sema::checkDeclRef(DeclRefExpr *E) {
  Decl *D = lookup(E->getName());
  if (!D) {
    error(E->getLoc(), "use of undeclared name '" + E->getName() + "'",
          E->getRange());
    return {};
  }
  E->setDecl(D);

  QualType Ty;
  if (const auto *V = dyn_cast<VarDecl>(D)) {
    Ty = V->getType();
  } else if (const auto *P = dyn_cast<ParamDecl>(D)) {
    Ty = P->getType();
  } else if (const auto *F = dyn_cast<FieldDecl>(D)) {
    // A member named on its own inside a member function means
    // "this->member". In a const member function *this is const, and so
    // are its members.
    Ty = F->getType();
    if (Ty && CurFunction->isConst())
      Ty = Ty.withConst();
  } else {
    // checkCall handles a function name in callee position itself.
    error(E->getLoc(),
          "'" + E->getName() +
              "' is a function; function pointers are not implemented yet, "
              "so a function can only be called",
          E->getRange());
    return {};
  }
  if (!Ty)
    return {}; // the declaration itself was ill-formed
  // Naming a "T&" variable gives the T it refers to.
  Ty = Ty.getNonReferenceType();
  E->setType(Ty, /*IsLValue=*/true);
  return Ty;
}

QualType Sema::checkThis(ThisExpr *E) {
  const RecordDecl *R = currentClass();
  if (!R) {
    error(E->getLoc(), "'this' can only be used inside a member function");
    return {};
  }
  QualType Object = R->getType();
  if (CurFunction->isConst())
    Object = Object.withConst();
  E->setType(Ctx.getPointerType(Object));
  return E->getType();
}

QualType Sema::checkUnary(UnaryExpr *E, QualType Hint) {
  Expr *Operand = E->getOperand();
  UnaryOp Op = E->getOp();

  // -128 is checked as a whole: 128 alone would not fit in int8_t.
  if (Op == UnaryOp::Minus) {
    if (auto *L = dyn_cast<IntegerLiteral>(ignoreParens(Operand))) {
      QualType Ty = checkIntegerLiteral(L, Hint, /*Negated=*/true);
      if (!Ty)
        return {};
      for (Expr *P = Operand; P != L; P = cast<ParenExpr>(P)->getInner())
        P->setType(Ty);
      E->setType(Ty);
      return Ty;
    }
  }

  bool PassHint = Op == UnaryOp::Plus || Op == UnaryOp::Minus ||
                  Op == UnaryOp::BitNot;
  QualType Full = checkExpr(Operand, PassHint ? Hint : QualType());
  if (!Full)
    return {};
  QualType Ty = Full.withoutConst();
  const char *Spelling = getSpelling(Op);

  auto Invalid = [&](const char *Wanted) {
    error(E->getOpLoc(),
          llvm::Twine("operator '") + Spelling + "' needs " + Wanted +
              ", but the operand has type '" + toString(Ty) + "'",
          Operand->getRange());
    return QualType();
  };

  switch (Op) {
  case UnaryOp::Plus:
  case UnaryOp::Minus:
    if (!Ty->isArithmetic())
      return Invalid("a number");
    E->setType(Ty);
    return Ty;

  case UnaryOp::LogicalNot:
    // No conversion to bool, so !p and !n are not allowed (spec §7.1).
    if (!Ty->isBool())
      return Invalid("a 'bool'");
    E->setType(Ty);
    return Ty;

  case UnaryOp::BitNot:
    if (!Ty->isInteger())
      return Invalid("an integer");
    E->setType(Ty);
    return Ty;

  case UnaryOp::Deref: {
    if (!Ty->isPointer())
      return Invalid("a pointer");
    QualType Pointee = Ty->getPointee();
    if (Pointee->isVoid()) {
      error(E->getOpLoc(), "cannot dereference a 'void*'; cast it to the "
                           "pointer type it really is first",
            Operand->getRange());
      return {};
    }
    E->setType(Pointee, /*IsLValue=*/true);
    return Pointee;
  }

  case UnaryOp::AddrOf: {
    if (!Operand->isLValue()) {
      error(E->getOpLoc(), "cannot take the address of a temporary value",
            Operand->getRange());
      return {};
    }
    // The pointee keeps the object's constness: &c is "const T*".
    QualType Result = Ctx.getPointerType(Full);
    E->setType(Result);
    return Result;
  }

  case UnaryOp::PreInc:
  case UnaryOp::PreDec:
  case UnaryOp::PostInc:
  case UnaryOp::PostDec: {
    bool IsInc = Op == UnaryOp::PreInc || Op == UnaryOp::PostInc;
    if (!requireModifiableLValue(Operand, E->getOpLoc(),
                                 IsInc ? "increment" : "decrement"))
      return {};
    bool Steppable =
        Ty->isArithmetic() || (Ty->isPointer() && !Ty->getPointee()->isVoid());
    if (!Steppable)
      return Invalid("a number or an object pointer");
    // ++x is the variable itself; x++ is a copy of its old value.
    E->setType(Ty, /*IsLValue=*/!isPostfix(Op));
    return Ty;
  }
  }
  llvm_unreachable("unknown unary operator");
}

void Sema::checkOperandPair(Expr *LHS, Expr *RHS, QualType Hint) {
  if (isIntegerLiteralForm(LHS) && !isIntegerLiteralForm(RHS)) {
    QualType R = checkExpr(RHS, Hint);
    checkExpr(LHS, R ? R : Hint);
  } else {
    QualType L = checkExpr(LHS, Hint);
    checkExpr(RHS, isIntegerLiteralForm(RHS) && L ? L : Hint);
  }
}

QualType Sema::checkBinary(BinaryExpr *E, QualType Hint) {
  BinaryOp Op = E->getOp();
  if (isAssignment(Op))
    return checkAssignment(E);

  // The context's wish only reaches the operands of operators whose result
  // has the operands' type: in "int64_t x = a < 1" the hint says nothing
  // about the 1.
  bool ResultIsOperandType = Op <= BinaryOp::Shr ||
                             (Op >= BinaryOp::BitAnd && Op <= BinaryOp::BitOr);
  checkOperandPair(E->getLHS(), E->getRHS(),
                   ResultIsOperandType ? Hint : QualType());
  if (!E->getLHS()->getType() || !E->getRHS()->getType())
    return {};

  QualType Result = checkBinaryOperands(Op, E);
  if (Result)
    E->setType(Result);
  return Result;
}

QualType Sema::checkBinaryOperands(BinaryOp Op, BinaryExpr *E) {
  QualType L = E->getLHS()->getType().withoutConst();
  QualType R = E->getRHS()->getType().withoutConst();
  const char *Spelling = getSpelling(E->getOp());

  auto Invalid = [&]() {
    error(E->getOpLoc(),
          llvm::Twine("operator '") + Spelling +
              "' cannot be applied to '" + toString(L) + "' and '" +
              toString(R) + "'",
          {E->getLHS()->getRange(), E->getRHS()->getRange()});
    return QualType();
  };
  // Both operands are numbers of different types. C++ would convert one of
  // them silently; Kern asks the programmer to choose (spec §4.2).
  auto Mismatch = [&]() {
    error(E->getOpLoc(),
          llvm::Twine("the operands of '") + Spelling +
              "' have different types, '" + toString(L) + "' and '" +
              toString(R) +
              "'; there are no implicit conversions between operands, so "
              "convert one of them explicitly",
          {E->getLHS()->getRange(), E->getRHS()->getRange()});
    return QualType();
  };
  auto IsObjectPointer = [](QualType T) {
    return T->isPointer() && !T->getPointee()->isVoid();
  };

  switch (Op) {
  case BinaryOp::Add:
  case BinaryOp::Sub:
    // Pointer arithmetic, unchecked as in C++ (spec §4.3).
    if (IsObjectPointer(L) && R->isInteger())
      return L;
    if (Op == BinaryOp::Add && L->isInteger() && IsObjectPointer(R))
      return R;
    if (Op == BinaryOp::Sub && IsObjectPointer(L) && L == R)
      return Ctx.getBuiltinType(BuiltinTypeKind::PtrDiff);
    [[fallthrough]];
  case BinaryOp::Mul:
  case BinaryOp::Div:
    if (!L->isArithmetic() || !R->isArithmetic())
      return Invalid();
    if (L != R)
      return Mismatch();
    return L;

  case BinaryOp::Rem:
  case BinaryOp::BitAnd:
  case BinaryOp::BitXor:
  case BinaryOp::BitOr:
    if (!L->isInteger() || !R->isInteger())
      return Invalid();
    if (L != R)
      return Mismatch();
    return L;

  case BinaryOp::Shl:
  case BinaryOp::Shr:
    // The shift amount does not have to match the type being shifted.
    if (!L->isInteger() || !R->isInteger())
      return Invalid();
    return L;

  case BinaryOp::Less:
  case BinaryOp::Greater:
  case BinaryOp::LessEqual:
  case BinaryOp::GreaterEqual:
  case BinaryOp::Equal:
  case BinaryOp::NotEqual: {
    bool IsEquality = Op == BinaryOp::Equal || Op == BinaryOp::NotEqual;
    if (L->isArithmetic() && R->isArithmetic()) {
      if (L != R)
        return Mismatch();
      return Ctx.getBoolType();
    }
    if (L == R && (L->isChar() || L->isPointer() ||
                   (IsEquality && (L->isBool() || L->isNullPtr()))))
      return Ctx.getBoolType();
    // p == nullptr, and "T*" against "const T*": bring one side to the
    // other's type.
    if ((L->isPointer() || L->isNullPtr()) &&
        (R->isPointer() || R->isNullPtr())) {
      if (isImplicitlyConvertible(R, L)) {
        E->setRHS(implicitCast(E->getRHS(), L));
        return Ctx.getBoolType();
      }
      if (isImplicitlyConvertible(L, R)) {
        E->setLHS(implicitCast(E->getLHS(), R));
        return Ctx.getBoolType();
      }
    }
    return Invalid();
  }

  case BinaryOp::Spaceship:
    error(E->getOpLoc(), "operator '<=>' is not implemented yet");
    return {};

  case BinaryOp::LogicalAnd:
  case BinaryOp::LogicalOr:
    if (!L->isBool() || !R->isBool())
      return Invalid();
    return Ctx.getBoolType();

  default:
    llvm_unreachable("assignment handled elsewhere");
  }
}

QualType Sema::checkAssignment(BinaryExpr *E) {
  QualType Full = checkExpr(E->getLHS());
  // The right side is checked even if the left side is broken, to report
  // its errors too.
  QualType L = Full.withoutConst();
  QualType R = checkExpr(E->getRHS(), L);
  if (!Full || !R)
    return {};
  if (!requireModifiableLValue(E->getLHS(), E->getOpLoc(), "assign to"))
    return {};
  // Assignment replaces an object that already exists, so it is a copy
  // even when the right side is a temporary.
  if (L->isRecord() && !requireCopyable(L, E->getLHS(), "assign to"))
    return {};
  // Assigning a class object assigns every member, const ones included.
  if (L->isRecord())
    if (const FieldDecl *F = findConstField(L->getRecordDecl())) {
      error(E->getOpLoc(), "cannot assign to an object of type '" +
                               toString(L) + "' because its member '" +
                               F->getName() + "' is const");
      return {};
    }

  if (E->getOp() == BinaryOp::Assign) {
    Expr *RHS = convertTo(E->getRHS(), L, ConversionSite::Assignment);
    if (!RHS)
      return {};
    E->setRHS(RHS);
  } else {
    // "a += b" is an assignment to a, so b is first converted to a's type
    // under the rules of assignment, and then "a + b" must be valid and
    // give a's type back (spec §4.2). Shifts and pointer arithmetic never
    // required matching operand types, so they are left alone.
    BinaryOp Op = getUnderlyingOp(E->getOp());
    bool IsShift = Op == BinaryOp::Shl || Op == BinaryOp::Shr;
    if (!IsShift && L->isArithmetic() && R->isArithmetic()) {
      Expr *RHS = convertTo(E->getRHS(), L, ConversionSite::Assignment);
      if (!RHS)
        return {};
      E->setRHS(RHS);
    }
    QualType Result = checkBinaryOperands(Op, E);
    if (!Result)
      return {};
    if (Result != L) {
      error(E->getOpLoc(),
            llvm::Twine("the result of '") + getSpelling(E->getOp()) +
                "' has type '" + toString(Result) +
                "' and cannot be stored back into '" + toString(L) + "'");
      return {};
    }
  }

  // As in C++, an assignment is an lvalue naming its left operand.
  E->setType(L, /*IsLValue=*/true);
  return L;
}

QualType Sema::checkConditional(ConditionalExpr *E, QualType Hint) {
  E->setCond(checkCondition(E->getCond()));
  checkOperandPair(E->getThen(), E->getElse(), Hint);
  QualType T = E->getThen()->getType().withoutConst();
  QualType F = E->getElse()->getType().withoutConst();
  if (!T || !F || !E->getCond()->getType())
    return {};

  // Two numbers of different types are a mismatch, exactly as for a binary
  // operator. Only pointers are brought to a common type: "c ? p : nullptr".
  bool BothPointerLike = (T->isPointer() || T->isNullPtr()) &&
                         (F->isPointer() || F->isNullPtr());
  QualType Result;
  if (T == F) {
    Result = T;
  } else if (!BothPointerLike) {
    // falls through to the error below
  } else if (isImplicitlyConvertible(F, T)) {
    E->setElse(implicitCast(E->getElse(), T));
    Result = T;
  } else if (isImplicitlyConvertible(T, F)) {
    E->setThen(implicitCast(E->getThen(), F));
    Result = F;
  }
  if (!Result) {
    error(E->getLoc(),
          "the two branches of '?:' have different types, '" + toString(T) +
              "' and '" + toString(F) + "'",
          {E->getThen()->getRange(), E->getElse()->getRange()});
    return {};
  }
  if (Result->isVoid() || Result->isNullPtr()) {
    error(E->getLoc(), "the branches of '?:' must produce a value");
    return {};
  }
  // Always a temporary. C++ makes it an lvalue when both branches are
  // lvalues of the same type; Kern does not need "(c ? a : b) = 1".
  E->setType(Result);
  return Result;
}

QualType Sema::checkCall(CallExpr *E) {
  // The callee is a name, "f(x)", or a member access, "o.f(x)" / "p->f(x)".
  Expr *CalleeExpr = ignoreParens(E->getCallee());
  FunctionDecl *F = nullptr;

  if (auto *Callee = dyn_cast<DeclRefExpr>(CalleeExpr)) {
    Decl *D = lookup(Callee->getName());
    if (!D) {
      error(Callee->getLoc(),
            "use of undeclared name '" + Callee->getName() + "'",
            Callee->getRange());
    } else if (!(F = dyn_cast<FunctionDecl>(D))) {
      error(Callee->getLoc(), "'" + Callee->getName() + "' is not a function",
            Callee->getRange());
    } else {
      Callee->setDecl(F);
      // A member function called by its bare name is called on *this,
      // which a const member function only has as a const object.
      if (F->isMethod() && CurFunction->isConst() && !F->isConst()) {
        error(Callee->getLoc(),
              "cannot call '" + F->getName() + "' from the const member "
              "function '" + CurFunction->getName() + "' because '" +
              F->getName() + "' is not const",
              Callee->getRange());
        note(F->getNameLoc(), "'" + F->getName() + "' is declared here");
        F = nullptr;
      }
    }
  } else if (auto *Callee = dyn_cast<MemberExpr>(CalleeExpr)) {
    QualType Object;
    bool ObjectIsLValue;
    if (const RecordDecl *R =
            checkMemberObject(Callee, Object, ObjectIsLValue)) {
      FunctionDecl *Method = R->findMethod(Callee->getName());
      if (!Method) {
        if (R->findField(Callee->getName()))
          error(Callee->getNameLoc(), "'" + Callee->getName() +
                                          "' is a data member, not a function");
        else
          error(Callee->getNameLoc(),
                "'" + R->getName() + "' has no member function '" +
                    Callee->getName() + "'");
        note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      } else if (checkMemberAccess(R, Method, Method->getAccess(),
                                   Callee->getNameLoc())) {
        Callee->setMember(Method);
        if (Object.isConst() && !Method->isConst()) {
          error(Callee->getNameLoc(),
                "cannot call '" + Method->getName() +
                    "' on a const object because it is not a const member "
                    "function",
                Callee->getBase()->getRange());
          note(Method->getNameLoc(),
               "'" + Method->getName() + "' is declared here");
        } else {
          F = Method;
        }
      }
    }
  } else {
    error(E->getCallee()->getLoc(),
          "only a function named directly can be called for now",
          E->getCallee()->getRange());
  }

  // Without a usable callee the arguments are still checked on their own.
  if (!F || !F->getReturnType()) {
    for (Expr *Arg : E->getArgs())
      checkExpr(Arg);
    return {};
  }

  llvm::ArrayRef<ParamDecl *> Params = F->getParams();
  size_t NumArgs = E->getArgs().size();
  if (NumArgs < Params.size() || (NumArgs > Params.size() && !F->isVariadic())) {
    error(E->getLoc(),
          "'" + F->getName() + "' takes " +
              (F->isVariadic() ? "at least " : "") +
              llvm::Twine(Params.size()) +
              (Params.size() == 1 ? " argument" : " arguments") + ", but " +
              llvm::Twine(NumArgs) + (NumArgs == 1 ? " was" : " were") +
              " given",
          E->getRange());
    note(F->getNameLoc(), "'" + F->getName() + "' is declared here");
    for (Expr *Arg : E->getArgs())
      checkExpr(Arg);
    return {};
  }

  bool Valid = true;
  for (size_t I = 0; I != NumArgs; ++I) {
    Expr *Arg = E->getArgs()[I];
    Expr *Converted = nullptr;

    if (I < Params.size()) {
      QualType ParamTy = Params[I]->getType();
      if (checkExpr(Arg, ParamTy))
        Converted = convertTo(Arg, ParamTy, ConversionSite::Argument);
    } else if (QualType Ty = checkExpr(Arg).withoutConst()) {
      // An argument matching the "..." of a C function. The C calling
      // convention passes small integers as int and float as double; both
      // are lossless, so they fit Kern's rules for implicit conversions.
      if (Ty->isVoid()) {
        error(Arg->getLoc(), "a 'void' value cannot be passed as an argument",
              Arg->getRange());
      } else if (Ty->isRecord()) {
        error(Arg->getLoc(),
              "a class object cannot be passed to a C variadic function",
              Arg->getRange());
      } else if (Ty->isBuiltin(BuiltinTypeKind::Float)) {
        Converted = implicitCast(Arg, Ctx.getDoubleType());
      } else if (Ty->isBool() || Ty->isChar() ||
                 (Ty->isInteger() && Ty->getIntegerWidth() < 32)) {
        Converted = implicitCast(Arg, Ctx.getInt32Type());
      } else {
        Converted = Arg;
      }
    }

    if (Converted)
      E->setArg(I, Converted);
    else
      Valid = false;
  }
  if (!Valid)
    return {};

  E->setCalleeDecl(F);
  // A call to a function returning "T&" names the object referred to.
  QualType Ret = F->getReturnType();
  if (Ret->isReference())
    E->setType(Ret->getReferent(), /*IsLValue=*/true);
  else
    E->setType(Ret.withoutConst());
  return E->getType();
}

QualType Sema::checkSubscript(SubscriptExpr *E) {
  QualType Base = checkExpr(E->getBase()).withoutConst();
  QualType Index = checkExpr(E->getIndex()).withoutConst();
  if (!Base || !Index)
    return {};

  // Only pointers can be indexed so far, and that is unchecked (spec §4.3).
  if (!Base->isPointer() || Base->getPointee()->isVoid()) {
    error(E->getBase()->getLoc(),
          "cannot index a value of type '" + toString(Base) + "'",
          E->getBase()->getRange());
    return {};
  }
  if (!Index->isInteger()) {
    error(E->getIndex()->getLoc(),
          "an index must be an integer, not '" + toString(Index) + "'",
          E->getIndex()->getRange());
    return {};
  }
  E->setType(Base->getPointee(), /*IsLValue=*/true);
  return E->getType();
}

QualType Sema::checkCast(CastExpr *E) {
  QualType To = resolveType(E->getTypeRepr()).withoutConst();
  if (To && To->isReference()) {
    error(E->getLoc(), "casts to a reference type are not implemented yet");
    To = {};
  }
  // A literal operand takes the target type directly, so uint8_t(300) is
  // reported as a literal that does not fit.
  QualType From = checkExpr(E->getOperand(), To).withoutConst();
  if (!To || !From)
    return {};

  bool BothPointers = From->isPointer() && To->isPointer();
  bool DropsConst = BothPointers && From->getPointee().isConst() &&
                    !To->getPointee().isConst();
  bool Ok = false;

  switch (E->getCastKind()) {
  case CastKind::Functional:
  case CastKind::Static:
    // Everything implicit, every conversion between numbers, and void*
    // back to an object pointer.
    Ok = isImplicitlyConvertible(From, To) ||
         (isNumericLike(From) && isNumericLike(To)) ||
         (BothPointers && From->getPointee()->isVoid() && !DropsConst);
    break;
  case CastKind::Reinterpret: {
    auto IsAddressSized = [](QualType T) {
      return T->isInteger() && T->getIntegerWidth() == 64;
    };
    Ok = (BothPointers && !DropsConst) ||
         (From->isPointer() && IsAddressSized(To)) ||
         (IsAddressSized(From) && To->isPointer());
    break;
  }
  case CastKind::Const:
    Ok = BothPointers &&
         From->getPointee().getType() == To->getPointee().getType();
    break;
  }

  if (!Ok) {
    std::string Msg = (llvm::Twine("cannot convert '") + toString(From) +
                       "' to '" + toString(To) + "' with ")
                          .str();
    Msg += E->getCastKind() == CastKind::Functional
               ? "a function-style cast"
               : getCastKindName(E->getCastKind());
    if (DropsConst && E->getCastKind() != CastKind::Const)
      Msg += "; removing 'const' takes a const_cast";
    error(E->getLoc(), Msg, E->getOperand()->getRange());
    return {};
  }

  E->setType(To);
  return To;
}

const RecordDecl *Sema::checkMemberObject(MemberExpr *E, QualType &Object,
                                          bool &ObjectIsLValue) {
  QualType Base = checkExpr(E->getBase());
  if (!Base)
    return nullptr;

  // The object whose member is named: the operand itself for '.', what the
  // operand points to for '->'.
  if (E->isArrow()) {
    if (!Base->isPointer()) {
      error(E->getNameLoc(),
            "'->' needs a pointer, but the operand has type '" +
                toString(Base.withoutConst()) + "'; use '.'",
            E->getBase()->getRange());
      return nullptr;
    }
    Object = Base->getPointee();
    ObjectIsLValue = true; // *p always names an object
  } else {
    if (Base->isPointer() && Base->getPointee()->isRecord()) {
      error(E->getNameLoc(),
            "the operand is a pointer of type '" +
                toString(Base.withoutConst()) + "'; use '->'",
            E->getBase()->getRange());
      return nullptr;
    }
    Object = Base;
    ObjectIsLValue = E->getBase()->isLValue();
  }

  if (!Object->isRecord()) {
    error(E->getNameLoc(),
          "type '" + toString(Object.withoutConst()) + "' has no members",
          E->getBase()->getRange());
    return nullptr;
  }
  return Object->getRecordDecl();
}

bool Sema::checkMemberAccess(const RecordDecl *R, const Decl *Member,
                             AccessSpecifier Access, llvm::SMLoc UseLoc) {
  // Private and protected members are for the class's own member
  // functions. (Protected will also admit derived classes once inheritance
  // exists.)
  if (Access == AccessSpecifier::Public || currentClass() == R)
    return true;
  error(UseLoc, "'" + Member->getName() + "' is a " +
                    (Access == AccessSpecifier::Private ? "private"
                                                        : "protected") +
                    " member of '" + R->getName() + "'");
  note(Member->getNameLoc(), "'" + Member->getName() + "' is declared here");
  return false;
}

QualType Sema::checkMember(MemberExpr *E) {
  QualType Object;
  bool ObjectIsLValue;
  const RecordDecl *R = checkMemberObject(E, Object, ObjectIsLValue);
  if (!R)
    return {};

  const FieldDecl *F = R->findField(E->getName());
  if (!F) {
    // checkCall handles "o.f(x)" itself, so a member function that gets
    // here is being used as a value.
    if (R->findMethod(E->getName()))
      error(E->getNameLoc(), "'" + E->getName() +
                                 "' is a member function; it can only be "
                                 "called");
    else
      error(E->getNameLoc(), "'" + R->getName() + "' has no member named '" +
                                 E->getName() + "'");
    note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
    return {};
  }
  if (!checkMemberAccess(R, F, F->getAccess(), E->getNameLoc()))
    return {};
  E->setMember(F);
  if (!F->getType())
    return {};

  // A member of a const object is const, and a member of a temporary is a
  // temporary.
  QualType Ty = Object.isConst() ? F->getType().withConst() : F->getType();
  E->setType(Ty, ObjectIsLValue);
  return Ty;
}

QualType Sema::checkInitList(InitListExpr *E) {
  // A list that Sema built for "T x{...}" already carries its type.
  QualType Ty = E->getTypeRepr() ? resolveType(E->getTypeRepr()) : E->getType();
  Ty = Ty.withoutConst();
  if (!Ty) {
    for (Expr *Arg : E->getArgs())
      checkExpr(Arg);
    return {};
  }
  E->setType({}); // stays null unless everything below succeeds

  llvm::ArrayRef<Expr *> Args = E->getArgs();
  bool Valid = true;

  if (!Ty->isRecord()) {
    // int32_t{} is zero and int32_t{x} is x converted as by initialization.
    if (Ty->isVoid()) {
      error(E->getLoc(), "cannot create a value of type 'void'");
      Valid = false;
    } else if (Args.size() > 1) {
      error(Args[1]->getLoc(), "a value of type '" + toString(Ty) +
                                   "' is initialized from a single value");
      Valid = false;
    }
    for (unsigned I = 0; I != Args.size(); ++I) {
      Expr *Converted = nullptr;
      if (checkExpr(Args[I], Ty) && Valid)
        Converted = convertTo(Args[I], Ty, ConversionSite::Initialization);
      if (Converted)
        E->setArg(I, Converted);
      else
        Valid = false;
    }
  } else {
    // Aggregate initialization: the values initialize the members in
    // declaration order. Members without a value get their default member
    // initializer, or zero if they have none, as in C++.
    const RecordDecl *R = Ty->getRecordDecl();
    llvm::ArrayRef<FieldDecl *> Fields = R->getFields();

    // A class with constructors is only ever created through one of them.
    if (!R->getConstructors().empty()) {
      if (!checkConstructorCall(E, R) || !R->isValid())
        return {};
      E->setType(Ty);
      return Ty;
    }

    for (const FieldDecl *F : Fields)
      if (F->getAccess() != AccessSpecifier::Public) {
        error(E->getLoc(),
              "'" + R->getName() + "' cannot be initialized from a list "
              "because its member '" + F->getName() + "' is not public; give '" + R->getName() + "' a constructor");
        Valid = false;
        break;
      }
    if (Valid && Args.size() > Fields.size()) {
      error(Args[Fields.size()]->getLoc(),
            "too many values for '" + R->getName() + "', which has " +
                llvm::Twine(Fields.size()) +
                (Fields.size() == 1 ? " member" : " members"));
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      Valid = false;
    }
    for (unsigned I = 0; I != Args.size(); ++I) {
      QualType FieldTy =
          Valid && I < Fields.size() ? Fields[I]->getType() : QualType();
      Expr *Converted = nullptr;
      if (checkExpr(Args[I], FieldTy) && FieldTy)
        Converted = convertTo(Args[I], FieldTy, ConversionSite::Initialization);
      if (Converted)
        E->setArg(I, Converted);
      else
        Valid = false;
    }
    // The members without a value are created from their defaults.
    for (size_t I = Args.size(); Valid && I < Fields.size(); ++I) {
      const FieldDecl *F = Fields[I];
      if (F->getDefaultInit() || !F->getType() || !F->getType()->isRecord())
        continue;
      const RecordDecl *Member = F->getType()->getRecordDecl();
      if (!Member->getConstructors().empty() &&
          !Member->getDefaultConstructor()) {
        error(E->getLoc(), "no value is given for member '" + F->getName() +
                               "', and '" + Member->getName() +
                               "' has no default constructor");
        note(F->getNameLoc(), "member '" + F->getName() + "' is declared here");
        Valid = false;
      }
    }
    Valid &= R->isValid();
  }

  if (!Valid)
    return {};
  E->setType(Ty);
  return Ty;
}

namespace {

/// "Buf(int32_t, const char*)", for listing candidates.
std::string describeConstructor(const FunctionDecl *C) {
  std::string S = C->getName().str() + "(";
  for (size_t I = 0; I != C->getParams().size(); ++I) {
    if (I)
      S += ", ";
    S += toString(C->getParams()[I]->getType());
  }
  return S + ")";
}

} // namespace

bool Sema::checkConstructorCall(InitListExpr *E, const RecordDecl *R) {
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  auto CheckArgsOnly = [&] {
    for (Expr *Arg : Args)
      checkExpr(Arg);
    return false;
  };
  auto NoteCandidates = [&] {
    for (const FunctionDecl *C : R->getConstructors())
      if (C->getReturnType())
        note(C->getNameLoc(), "candidate: '" + describeConstructor(C) + "'");
  };

  // Only constructors with the right number of parameters are candidates.
  llvm::SmallVector<FunctionDecl *, 4> Candidates;
  bool AnyBroken = false;
  for (FunctionDecl *C : R->getConstructors()) {
    if (!C->getReturnType())
      AnyBroken = true;
    else if (C->getParams().size() == Args.size())
      Candidates.push_back(C);
  }
  if (Candidates.empty()) {
    if (!AnyBroken) { // otherwise the missing one was already reported
      error(E->getLoc(),
            Args.empty()
                ? "'" + R->getName() + "' has no default constructor; it "
                  "must be created with arguments"
                : "'" + R->getName() + "' has no constructor taking " +
                      llvm::Twine(Args.size()) +
                      (Args.size() == 1 ? " argument" : " arguments"),
            E->getRange());
      NoteCandidates();
    }
    return CheckArgsOnly();
  }

  FunctionDecl *Best = nullptr;
  if (Candidates.size() == 1) {
    // No choice to make: check the arguments against its parameters, so
    // that literals take the parameter types and mismatches are reported
    // as for any call.
    Best = Candidates[0];
    bool Valid = true;
    for (size_t I = 0; I != Args.size(); ++I) {
      QualType ParamTy = Best->getParams()[I]->getType();
      Expr *Converted = nullptr;
      if (checkExpr(Args[I], ParamTy))
        Converted = convertTo(Args[I], ParamTy, ConversionSite::Argument);
      if (Converted)
        E->setArg(I, Converted);
      else
        Valid = false;
    }
    if (!Valid)
      return false;
  } else {
    // Overload resolution (spec §6). The arguments are typed on their own
    // first; each candidate is then ranked by how well they fit.
    bool Valid = true;
    for (Expr *Arg : Args)
      Valid &= !checkExpr(Arg).isNull();
    if (!Valid)
      return false;

    llvm::SmallVector<FunctionDecl *, 4> Viable;
    llvm::SmallVector<llvm::SmallVector<int, 4>, 4> Ranks;
    for (FunctionDecl *C : Candidates) {
      llvm::SmallVector<int, 4> R;
      bool Ok = true;
      for (size_t I = 0; I != Args.size() && Ok; ++I) {
        R.push_back(conversionRank(Args[I], C->getParams()[I]->getType()));
        Ok = R.back() >= 0;
      }
      if (Ok) {
        Viable.push_back(C);
        Ranks.push_back(std::move(R));
      }
    }
    if (Viable.empty()) {
      error(E->getLoc(),
            "no constructor of '" + R->getName() +
                "' accepts these arguments",
            E->getRange());
      NoteCandidates();
      return false;
    }
    // The best candidate is at least as good as every other one on every
    // argument, and better on at least one.
    for (size_t I = 0; I != Viable.size() && !Best; ++I) {
      bool BeatsAll = true;
      for (size_t J = 0; J != Viable.size() && BeatsAll; ++J) {
        if (I == J)
          continue;
        bool NeverWorse = true, OnceBetter = false;
        for (size_t K = 0; K != Args.size(); ++K) {
          NeverWorse &= Ranks[I][K] <= Ranks[J][K];
          OnceBetter |= Ranks[I][K] < Ranks[J][K];
        }
        BeatsAll = NeverWorse && OnceBetter;
      }
      if (BeatsAll)
        Best = Viable[I];
    }
    if (!Best) {
      error(E->getLoc(),
            "this call to a constructor of '" + R->getName() +
                "' is ambiguous: more than one fits equally well",
            E->getRange());
      for (const FunctionDecl *C : Viable)
        note(C->getNameLoc(), "candidate: '" + describeConstructor(C) + "'");
      return false;
    }
    for (size_t I = 0; I != Args.size(); ++I) {
      Expr *Converted = convertTo(Args[I], Best->getParams()[I]->getType(),
                                  ConversionSite::Argument);
      if (!Converted)
        return false;
      E->setArg(I, Converted);
    }
  }

  if (Best->getAccess() != AccessSpecifier::Public && currentClass() != R) {
    error(E->getLoc(),
          llvm::Twine("this constructor of '") + R->getName() + "' is " +
              (Best->getAccess() == AccessSpecifier::Private ? "private"
                                                             : "protected"),
          E->getRange());
    note(Best->getNameLoc(), "it is declared here");
    return false;
  }
  E->setConstructor(Best);
  return true;
}
