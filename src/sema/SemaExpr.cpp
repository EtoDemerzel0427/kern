#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "lex/Lexer.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/Support/Error.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/SaveAndRestore.h"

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

/// Whether the types differ in nothing but the 'const' at each level of
/// pointers ([conv.qual]/2, "similar").
bool kern::isSimilar(QualType A, QualType B) {
  while (A->isPointer() && B->isPointer()) {
    A = A->getPointee();
    B = B->getPointee();
  }
  return A.getType() == B.getType();
}

/// Whether From has a 'const' below its first pointer that To does not
/// have there: only a const_cast may do that ([expr.const.cast]/7).
bool kern::castsAwayConst(QualType From, QualType To) {
  while (From->isPointer() && To->isPointer()) {
    From = From->getPointee();
    To = To->getPointee();
    if (From.isConst() && !To.isConst())
      return true;
  }
  return false;
}

bool kern::isIntegerLiteralForm(Expr *E) {
  E = ignoreParens(E);
  if (auto *U = dyn_cast<UnaryExpr>(E))
    return hasLiteralType(U) && isIntegerLiteralForm(U->getOperand());
  if (auto *B = dyn_cast<BinaryExpr>(E))
    return hasLiteralType(B) && isIntegerLiteralForm(B->getLHS()) &&
           isIntegerLiteralForm(B->getRHS());
  return isa<IntegerLiteral>(E);
}

/// Whether the type of E can depend on what it is used for: a literal
/// takes the type of the place it goes to. Anything else can be checked
/// on its own without changing what it means.
bool kern::dependsOnHint(const Expr *E) {
  while (const auto *P = dyn_cast<ParenExpr>(E))
    E = P->getInner();
  if (isa<IntegerLiteral>(E) || isa<BinaryExpr>(E))
    return true;
  if (const auto *U = dyn_cast<UnaryExpr>(E))
    return dependsOnHint(U->getOperand());
  if (const auto *C = dyn_cast<ConditionalExpr>(E))
    return dependsOnHint(C->getThen()) || dependsOnHint(C->getElse());
  return false;
}

/// Whether a cast, "T(x)" or static_cast, turns a From into a To when
/// nothing does it unasked. An enum goes to and from the integers only:
/// that is what it is stored as.
bool kern::isCastable(QualType From, QualType To) {
  return (isNumericLike(From) && isNumericLike(To)) ||
         (From->isEnum() && To->isInteger()) ||
         (From->isInteger() && To->isEnum()) ||
         // Whether it is not null, asked for ([conv.bool]).
         ((From->isPointer() || From->isNullPtr()) && To->isBool());
}

bool kern::hasLiteralType(Expr *E) {
  E = ignoreParens(E);
  if (isa<IntegerLiteral>(E))
    return true;
  if (auto *U = dyn_cast<UnaryExpr>(E))
    return (U->getOp() == UnaryOp::Plus || U->getOp() == UnaryOp::Minus ||
            U->getOp() == UnaryOp::BitNot) &&
           hasLiteralType(U->getOperand());
  if (auto *C = dyn_cast<ConditionalExpr>(E))
    return hasLiteralType(C->getThen()) && hasLiteralType(C->getElse());
  auto *B = dyn_cast<BinaryExpr>(E);
  if (!B)
    return false;
  switch (B->getOp()) {
  case BinaryOp::Shl:
  case BinaryOp::Shr:
    return hasLiteralType(B->getLHS());
  case BinaryOp::Mul:
  case BinaryOp::Div:
  case BinaryOp::Rem:
  case BinaryOp::Add:
  case BinaryOp::Sub:
  case BinaryOp::BitAnd:
  case BinaryOp::BitXor:
  case BinaryOp::BitOr:
    return hasLiteralType(B->getLHS()) && hasLiteralType(B->getRHS());
  default:
    return false;
  }
}

//===----------------------------------------------------------------------===//
// Conversions
//===----------------------------------------------------------------------===//

// [conv.qual]: below the pointer converted, constness may be added at a
// level only if every level above it, up to the pointee, is const in the
// result: "int32_t** -> const int32_t* const*", but not "-> const int32_t**",
// through which a const int32_t* could be stored into an int32_t*.
static bool isQualificationConversion(QualType From, QualType To) {
  bool ConstAbove = true;
  while (true) {
    if (From.isConst() && !To.isConst())
      return false;
    if (!From.isConst() && To.isConst() && !ConstAbove)
      return false;
    ConstAbove = ConstAbove && To.isConst();
    if (!From->isPointer() || !To->isPointer())
      return From.getType() == To.getType();
    From = From->getPointee();
    To = To->getPointee();
  }
}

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
    // A function pointer converts to nothing but its own type: not to
    // void*, which is for objects.
    if (FP->isFunction() || TP->isFunction())
      return FP.getType() == TP.getType();
    if (FP.isConst() && !TP.isConst())
      return false;
    if (FP->isPointer() && TP->isPointer())
      return isQualificationConversion(FP, TP);
    // Circle* -> Shape*: the Shape is at the start of every Circle.
    return TP->isVoid() || FP.getType() == TP.getType() ||
           baseDistance(FP, TP) > 0;
  }
  return false;
}

QualType Sema::compositePointerType(QualType A, QualType B) const {
  A = A.withoutConst();
  B = B.withoutConst();
  if (A == B || B->isNullPtr())
    return A;
  if (A->isNullPtr())
    return B;
  QualType PA = A->getPointee(), PB = B->getPointee();
  bool EitherConst = PA.isConst() || PB.isConst();
  auto PointerTo = [&](QualType T) {
    return Ctx.getPointerType(EitherConst ? T.withConst() : T.withoutConst());
  };
  if (PA->isFunction() || PB->isFunction())
    return {};
  if (PA->isVoid() || baseDistance(PB, PA) > 0)
    return PointerTo(PA);
  if (PB->isVoid() || baseDistance(PA, PB) > 0)
    return PointerTo(PB);
  // "T**" and "const T**": const where either has it, and then at every
  // level above, or a "const T*" could be stored where a "T*" is
  // ([conv.qual]/3).
  llvm::SmallVector<bool, 4> Const;
  bool AboveNeeded = false;
  unsigned Deepest = 0; // the deepest level where something was added
  while (true) {
    Const.push_back(PA.isConst() || PB.isConst());
    if (PA.isConst() != PB.isConst()) {
      AboveNeeded = true;
      Deepest = Const.size() - 1;
    }
    if (!PA->isPointer() || !PB->isPointer())
      break;
    PA = PA->getPointee();
    PB = PB->getPointee();
  }
  if (PA.getType() != PB.getType())
    return {};
  QualType T = PA;
  for (unsigned I = Const.size(); I-- > 0;) {
    bool IsConst = Const[I] || (AboveNeeded && I < Deepest);
    T = Ctx.getPointerType(IsConst ? T.withConst() : T.withoutConst());
  }
  return T;
}

bool Sema::checkUnambiguousBase(const RecordDecl *Derived,
                                const RecordDecl *Base, llvm::SMLoc Loc) {
  if (!Derived || !Base || Derived == Base ||
      !Derived->isAmbiguousBase(Base))
    return true;
  error(Loc, "'" + Derived->getName() + "' has more than one '" +
                 Base->getName() + "' in it: two of its bases each have "
                 "one, so converting to '" + Base->getName() +
                 "' does not say which; convert to the base in between "
                 "first, or make '" + Base->getName() +
                 "' a virtual base (spec §5.7)");
  note(Base->getNameLoc(), "'" + Base->getName() + "' is declared here");
  return false;
}

int Sema::baseDistance(QualType From, QualType To) {
  if (!From || !To || !From->isRecord() || !To->isRecord())
    return -1;
  llvm::SmallVector<const FieldDecl *, 4> Path;
  if (!From->getRecordDecl()->findBasePath(To->getRecordDecl(), Path))
    return -1;
  return Path.size();
}

bool Sema::isSlicing(QualType From, QualType To) const {
  return baseDistance(From, To) > 0;
}

Expr *Sema::implicitCast(Expr *E, QualType To) {
  To = To.withoutConst();
  if (typeOf(E).getType() == To.getType())
    return E;
  // "Circle* -> Shape*": only to one Shape.
  if (QualType From = typeOf(E); From && From->isPointer() && To->isPointer() &&
                                 From->getPointee()->isRecord() &&
                                 To->getPointee()->isRecord())
    checkUnambiguousBase(From->getPointee()->getRecordDecl(),
                         To->getPointee()->getRecordDecl(), E->getLoc());
  // Nothing is added to the tree: the conversion is noted for E.
  Body->get(E).Converted = To;
  return E;
}

Expr *Sema::convertTo(Expr *E, QualType To, ConversionSite Site) {
  QualType From = typeOf(E);
  if (!From || !To)
    return nullptr; // an error was already reported
  if (To->isReference())
    return bindReference(E, To, Site);
  if (isSlicing(From, To)) {
    error(E->getLoc(),
          "a '" + toString(From.withoutConst()) + "' is not converted to "
          "its base class '" + toString(To.withoutConst()) + "' implicitly: "
          "the copy would keep only the '" + toString(To.withoutConst()) +
              "' part of it; write '" + toString(To.withoutConst()) +
              "{...}' if that is what is meant, or use a reference",
          E->getRange());
    return nullptr;
  }
  ImplicitConversion C = findConversion(E, To);
  if (C.Kind == ImplicitConversion::Value) {
    // Initializing a class object from an existing one copies or moves it.
    if (To->isRecord() && Site != ConversionSite::Assignment &&
        !requireCopyOrMove(To, E, Site))
      return nullptr;
    return implicitCast(E, To);
  }
  // A constructor or conversion operator marked 'implicit' (spec §5.2).
  if (C.Kind == ImplicitConversion::User)
    return applyUserConversion(E, C.Fn, To, Site) ? E : nullptr;
  if (C.Kind == ImplicitConversion::Ambiguous) {
    error(E->getLoc(),
          "converting '" + toString(From.withoutConst()) + "' to '" +
              toString(To.withoutConst()) + "' is ambiguous: more than one "
              "'implicit' constructor or conversion operator does it "
              "equally well; write the conversion out",
          E->getRange());
    return nullptr;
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
  // Why an 'implicit' constructor template does not take the value:
  // "std::function<int32_t(int32_t)> f = two;" with two taking two
  // arguments fails its constraint.
  std::vector<std::pair<llvm::SMLoc, std::string>> Notes;
  if (To->isRecord() && From)
    for (const TemplateDecl *CT :
         To->getRecordDecl()->getConstructorTemplates()) {
      const auto *Ctor = cast<FunctionDecl>(CT->getPattern());
      if (!Ctor->isConverting() || !Ctor->takesOneArgument())
        continue;
      Expr *Arg[] = {E};
      TemplateCall Call;
      Call.NameLoc = Call.Loc = E->getLoc();
      Call.NameRange = Call.Range = E->getRange();
      Call.Args = Arg;
      llvm::SmallVector<TemplateArg, 2> Args;
      DeductionFailure Failure;
      if (!findCallTemplateArgs(CT, Call, /*Quiet=*/true, Args, Failure) &&
          !Failure.Reported && !Failure.Message.empty())
        Notes.push_back({CT->getNameLoc(),
                         "the constructor template is not a candidate: " +
                             llvm::StringRef(Failure.Message)
                                 .split(';')
                                 .first.str()});
    }
  // Say how to ask for the conversion when asking is all that is missing.
  if (To->isRecord()) {
    const RecordDecl *R = To->getRecordDecl();
    auto Takes = [&](const FunctionDecl *Ctor) {
      return Ctor && !Ctor->isConverting() && Ctor->takesOneArgument() &&
             Ctor->getReturnType() &&
             findConversion(E, Ctor->getParams()[0]->getType(),
                            /*User=*/false);
    };
    bool Found = llvm::any_of(R->getConstructors(), Takes);
    for (const TemplateDecl *T : R->getConstructorTemplates())
      if (!Found && !cast<FunctionDecl>(T->getPattern())->isConverting())
        Found = Takes(deduceConversion(T, E));
    if (Found)
      Msg += "; '" + toString(To.withoutConst()) + "' has a constructor "
             "that takes this value, but it is not marked 'implicit', so "
             "write '" + toString(To.withoutConst()) + "{...}'";
    // "std::span<int32_t> s = make_vector();": "span(R&& range)" requires
    // that R be "X&", an object with a name, and this is a temporary.
    for (const TemplateDecl *CT : R->getConstructorTemplates()) {
      const auto *Ctor = cast<FunctionDecl>(CT->getPattern());
      if (Found || isLValue(E) || !From->isRecord() || !Ctor->isConverting() ||
          CT->getParams().size() != 1 || !Ctor->takesOneArgument())
        continue;
      const auto *Ref = llvm::dyn_cast_or_null<ReferenceTypeRepr>(
          Ctor->getParams()[0]->getTypeRepr());
      const auto *Named = Ref && Ref->isRValue()
                              ? dyn_cast<NamedTypeRepr>(Ref->getReferent())
                              : nullptr;
      if (!Named || Named->isConst() || Named->hasTemplateArgs() ||
          Named->getName() != CT->getParams()[0].Name)
        continue;
      if (checkTemplateConstraint(CT, {TemplateArg(From)}, nullptr) ||
          !checkTemplateConstraint(
              CT, {TemplateArg(Ctx.getReferenceType(From, false))}, nullptr))
        continue;
      Found = true;
      Msg += "; '" + toString(To.withoutConst()) + "' is made from a '" +
             toString(From.withoutConst()) + "' only if it has a name, and "
             "this one is a temporary; store it in a variable first";
    }
  }
  // "Fn p = [x](int32_t v) { ... };"
  if (From->isRecord() && From->getRecordDecl()->isClosure() &&
      To->isFunctionPointer()) {
    const RecordDecl *R = From->getRecordDecl();
    const FunctionDecl *Conv = nullptr;
    for (const FunctionDecl *M : R->getMethods())
      if (M->isClosureConversion())
        Conv = M;
    if (!R->getFields().empty())
      Msg += "; only a lambda that captures nothing converts to a pointer "
             "to a function";
    else if (!R->getMemberTemplates().empty())
      Msg += "; a generic lambda does not convert to a pointer to a "
             "function yet";
    else if (Conv && Conv->getReturnType())
      Msg += "; the lambda converts to '" +
             toString(Conv->getReturnType()) + "'";
  }
  if (To->isEnum() && From->isInteger())
    Msg += "; a number becomes a value of an enum only when that is written "
           "out: " + T.substr(0, T.size() - 1) + "(...)'";
  if (From->isRecord() && !To->isRecord()) {
    bool Ambiguous = false;
    if (findUserConversion(E, To, Ambiguous, /*AllowExplicit=*/true))
      Msg += "; '" + toString(From.withoutConst()) + "' has a conversion "
             "operator for this, but it is not marked 'implicit', so write "
             "'" + toString(To.withoutConst()) + "(...)'";
  }
  // "puts("text")": the C string is c"text".
  if (const auto *Text = dyn_cast<StringLiteral>(E);
      Text && !Text->isCString() && To->isPointer() &&
      To->getPointee()->isChar())
    Msg += "; a string literal is a 'std::string_view', whose characters "
           "do not end with a '\\0'; write c\"...\" for a C string";
  // "double d = n;": an int32_t fits, but the rule is by kind (§4.2).
  if ((From->isInteger() && To->isFloating()) ||
      (From->isFloating() && To->isInteger()))
    Msg += std::string("; integers and floating-point numbers never "
                       "convert implicitly") +
           (From->isInteger() ? ", even where every value fits" : "") +
           ", so write this one out: '" + toString(To.withoutConst()) +
           "(...)'";
  else if (isNumericLike(From) && isNumericLike(To))
    Msg += "; only conversions that keep every value happen implicitly, so "
           "write this one out: '" +
           toString(To.withoutConst()) + "(...)'";
  error(E->getLoc(), Msg, E->getRange());
  for (const auto &[Loc, Text] : Notes)
    note(Loc, Text);
  return nullptr;
}

Sema::InitSource Sema::classifyInit(const Expr *E) {
  if (isLValue(E))
    return InitSource::Copy;
  // What a conversion function gives is a new object.
  if (Body->userConversionOf(E))
    return InitSource::InPlace;
  // A const object cannot be moved from: moving modifies its source.
  if (isXValue(E))
    return typeOf(E).isConst() ? InitSource::Copy : InitSource::Move;
  switch (E->getKind()) {
  case Expr::K_Paren:
    return classifyInit(cast<ParenExpr>(E)->getInner());
  case Expr::K_PackIndex:
    return classifyInit(cast<PackIndexExpr>(E)->getPack());
  case Expr::K_PackElement: {
    llvm::SaveAndRestore<BodyInfo *> In(Body,
                                        cast<PackElementExpr>(E)->getInfo());
    return classifyInit(cast<PackElementExpr>(E)->getPattern());
  }
  case Expr::K_Fold:
    if (Body->expansionOf(E).size() == 1 && cast<FoldExpr>(E)->getOp())
      return classifyInit(Body->expansionOf(E)[0]);
    return InitSource::InPlace;
  case Expr::K_Cast:
    return classifyInit(Body->operandOf(cast<CastExpr>(E)));
  case Expr::K_Move: // std::move of a temporary changes nothing
    return classifyInit(cast<MoveExpr>(E)->getOperand());
  case Expr::K_Conditional: {
    InitSource Then = classifyInit(cast<ConditionalExpr>(E)->getThen());
    InitSource Else = classifyInit(cast<ConditionalExpr>(E)->getElse());
    if (Then == InitSource::Copy || Else == InitSource::Copy)
      return InitSource::Copy;
    return Then == InitSource::Move ? Then : Else;
  }
  default:
    // T{...} builds the object where it is wanted, and so does a call to
    // a function returning T.
    return InitSource::InPlace;
  }
}

bool Sema::requireCopyOrMove(QualType T, const Expr *E, ConversionSite Site) {
  InitSource Source = classifyInit(E);
  if (!checkCopyOrMove(T, Source, Site, E->getLoc(), E->getRange()))
    return false;
  if (Source == InitSource::InPlace)
    return true;
  const RecordDecl *R = T->getRecordDecl();
  // By a consteval constructor: the copy is computed here, from E.
  llvm::SaveAndRestore<bool> Computed(CopyComputed);
  if (checkImmediateCopyOf(E, copyOrMoveConstructor(R, Source),
                           T.withoutConst()))
    CopyComputed = true;
  markCopyOrMoveUsed(R, Source == InitSource::Move);
  return true;
}

const FunctionDecl *Sema::copyOrMoveConstructor(const RecordDecl *R,
                                                InitSource Source) {
  // Moving falls back to copying for a class without a move constructor,
  // but not for one whose move constructor is deleted: as in C++, that
  // one is chosen, and choosing it is the error.
  if (Source == InitSource::Move)
    if (const FunctionDecl *Move = R->getMoveConstructor();
        Move || R->isDeleted(RecordDecl::SM_MoveCtor))
      return Move;
  return R->getCopyConstructor();
}

bool Sema::checkCopyOrMove(QualType T, InitSource Source, ConversionSite Site,
                           llvm::SMLoc Loc, llvm::SMRange Range) {
  if (Source == InitSource::InPlace)
    return true;
  const RecordDecl *R = T->getRecordDecl();
  if (!checkSettled(R, Loc, Range))
    return false;
  static const char *const CopyActions[] = {"copy", "copy", "pass a copy of",
                                            "return a copy of"};
  const char *Action = Source == InitSource::Move
                           ? "move"
                           : CopyActions[static_cast<int>(Site)];
  const char *Operation = Source == InitSource::Move ? "moved" : "copied";

  const FunctionDecl *Ctor = copyOrMoveConstructor(R, Source);
  bool Move = Source == InitSource::Move &&
              R->isDeleted(RecordDecl::SM_MoveCtor);
  if (!Ctor && (Move || R->isDeleted(RecordDecl::SM_CopyCtor))) {
    error(Loc,
          llvm::Twine("cannot ") + Action + " an object of type '" +
              toString(T.withoutConst()) + "' because its " +
              (Move ? "move" : "copy") + " constructor is deleted",
          Range);
    for (const FunctionDecl *C : R->getConstructors())
      if (C->isDeleted() && C->getParams().size() == 1 &&
          C->getParams()[0]->getType() &&
          C->getParams()[0]->getType()->isRValueReference() == Move &&
          C->getParams()[0]->getType().getNonReferenceType().getType() ==
              R->getType().getType())
        noteDeleted(C);
    return false;
  }
  if (!Ctor) {
    // Say what stands in the way: the class itself, or a member.
    std::string Why;
    if (R->hasUserSpecialMember()) {
      Why = "'" + R->getName().str() +
            "' declares a destructor or a copy or move operation, and then "
            "gets only the ones it declares (spec §5.4); it declares no " +
            (Source == InitSource::Move ? "move or copy" : "copy") +
            " constructor";
    } else if (R->isUnion()) {
      for (const FieldDecl *F : R->getFields())
        if (RecordDecl::classOf(F) &&
            !RecordDecl::classOf(F)->hasTrivialCopy()) {
          Why = "'" + R->getName().str() + "' is a union and its member '" +
                F->getName().str() + "' cannot be " + Operation +
                " as bytes; a union with such a member has only the "
                "operations it declares";
          break;
        }
    } else {
      for (const FieldDecl *F : R->getFields()) {
        if (F->getType() && F->getType()->isReference() &&
            F->getType()->isRValueReference() && Source == InitSource::Copy) {
          Why = "its " + describeField(F) + " is an rvalue reference: a copy "
                "would share an object that is there to be moved from";
          break;
        }
        if (!RecordDecl::classOf(F))
          continue;
        const RecordDecl *M = RecordDecl::classOf(F);
        if (Source == InitSource::Copy ? !M->getCopyConstructor()
                                       : !M->canMove()) {
          Why = "its " + describeField(F) + " cannot be " +
                Operation;
          break;
        }
        // It can be, though not by the functions of R.
        const FunctionDecl *Use =
            Source == InitSource::Copy ? nullptr : M->getMoveConstructor();
        if (!Use)
          Use = M->getCopyConstructor();
        if (!isAccessibleFromOwner(F, Use)) {
          Why = "the " +
                std::string(Use == M->getMoveConstructor() ? "move" : "copy") +
                " constructor of its " + describeField(F) + " is " +
                getSpelling(Use->getAccess());
          break;
        }
      }
    }
    error(Loc,
          llvm::Twine("cannot ") + Action + " an object of type '" +
              toString(T.withoutConst()) + "' because " + Why,
          Range);
    return false;
  }
  if (!isAccessibleHere(R, Ctor->getAccess(), R)) {
    error(Loc,
          llvm::Twine("cannot ") + Action + " an object of type '" +
              toString(T.withoutConst()) + "' because its " +
              (Ctor == R->getMoveConstructor() ? "move" : "copy") +
              " constructor is " +
              (Ctor->getAccess() == AccessSpecifier::Private ? "private"
                                                             : "protected"),
          Range);
    note(Ctor->getNameLoc(), "it is declared here");
    return false;
  }
  // What a variable or a member is made as is destroyed with that, which
  // is asked there.
  return Site == ConversionSite::Initialization ||
         checkDestroy(T, Loc, Range);
}

QualType Sema::checkMove(MoveExpr *E, QualType Hint) {
  Expr *Operand = E->getOperand();
  if (const TypeRepr *Repr = E->getForwardType()) {
    // std::forward<T>(x): x as "T&&". With T = "X&" that is "X&", the
    // object still in use; otherwise a value that was given up.
    QualType As = resolveType(Repr);
    if (!As)
      return {};
    QualType Target = As->isReference() ? As->getReferent() : As;
    bool AsLValue = As->isReference() && !As->isRValueReference();
    QualType Ty = checkExpr(Operand, Target);
    if (!Ty)
      return {};
    if (Ty.getType() != Target.getType() ||
        (Ty.isConst() && !Target.isConst())) {
      error(E->getLoc(),
            "'std::forward<" + toString(As) + ">' hands on an object of type '" +
                toString(Target) + "', but this one is of type '" +
                toString(Ty) + "'",
            Operand->getRange());
      return {};
    }
    if (AsLValue && !isLValue(Operand)) {
      error(E->getLoc(),
            "'std::forward<" + toString(As) + ">' hands on an object that is "
            "still in use, but this is a value that was given up or a "
            "temporary",
            Operand->getRange());
      return {};
    }
    setType(E, Target, AsLValue);
    if (!AsLValue && isGLValue(Operand))
      setXValue(E);
    return Target;
  }
  QualType Ty = checkExpr(Operand, Hint);
  if (!Ty)
    return {};
  // The type stays; only the value category changes. Moving a value that
  // is already a temporary changes nothing at all.
  setType(E, Ty);
  if (isGLValue(Operand))
    setXValue(E);
  return Ty;
}

llvm::StringRef Sema::stdTemplateName(QualType T) const {
  if (!T || !T->isRecord())
    return {};
  const TemplateDecl *Template = T->getRecordDecl()->getTemplate();
  if (!Template || !Template->getModule() ||
      Template->getModule()->getNamespace() != "std")
    return {};
  return Template->getName();
}

bool Sema::findTry(TryExpr *E, QualType Ty, bool InUse, TryInfo &Info) {
  const Expr *Operand = E->getOperand();
  llvm::StringRef Kind = stdTemplateName(Ty);
  bool IsExpected = Kind == "expected";
  if (!IsExpected && Kind != "optional") {
    error(E->getTryLoc(),
          "'try' takes a 'std::expected' or a 'std::optional', not a value "
          "of type '" + toString(Ty.withoutConst()) + "'",
          Operand->getRange());
    return false;
  }
  const RecordDecl *R = Ty->getRecordDecl();
  if (!R->isValid())
    return false;

  // The members of the library classes that 'try' is made of (see
  // TryInfo). Not finding one means the library is not the one this
  // compiler came with.
  bool Broken = false;
  auto Use = [&](const RecordDecl *Class, const FunctionDecl *F,
                 const char *What) -> const FunctionDecl * {
    if (!F || !F->getReturnType() || !checkMemberConstraint(F, nullptr)) {
      if (!Broken)
        error(E->getTryLoc(),
              llvm::Twine("'try' needs ") + What + " of '" +
                  toString(Class->getType()) + "', which this class does "
                  "not have");
      Broken = true;
      return nullptr;
    }
    if (!checkMemberAccess(Class, F, F->getAccess(), E->getTryLoc()))
      Broken = true;
    markUsed(F);
    return F;
  };
  auto Method = [&](llvm::StringRef Name, bool OnConst) {
    const FunctionDecl *Found = nullptr;
    for (const FunctionDecl *M : R->getMethods()) {
      if (M->getName() != Name || !M->getParams().empty() ||
          (OnConst && !M->isConst()))
        continue;
      if (!Found || (!OnConst && Found->isConst()))
        Found = M;
    }
    return Found;
  };
  // The one constructor of Class that takes a "Param&&", or else a
  // "const Param&".
  auto Constructor = [&](const RecordDecl *Class, QualType Param, bool Move) {
    const FunctionDecl *Found = nullptr;
    for (const FunctionDecl *Ctor : Class->getConstructors()) {
      if (Ctor->getParams().size() != 1 || !Ctor->getReturnType())
        continue;
      QualType P = Ctor->getParams()[0]->getType();
      if (!P || !P->isReference() ||
          P->getReferent().getType() != Param.getType())
        continue;
      bool TakesRValue = P->isRValueReference();
      if (TakesRValue ? !Move : !P->getReferent().isConst())
        continue;
      if (!Found || TakesRValue)
        Found = Ctor;
    }
    return Found;
  };

  bool OnConst = Ty.isConst();
  // What is in a temporary is taken out of it; what is in an object with
  // a name is copied, unless the operand is "std::move(x)".
  bool Move = !InUse && !OnConst;
  Info.HasValue = Use(R, Method("has_value", /*OnConst=*/true), "'has_value()'");
  Info.Deref = Use(R, Method("operator*", OnConst), "'operator*()'");
  if (IsExpected)
    Info.Error = Use(R, Method("error", OnConst), "'error()'");
  if (Broken)
    return false;
  QualType ValueRef = Info.Deref->getReturnType();
  if (!ValueRef->isReference() ||
      (IsExpected && !Info.Error->getReturnType()->isReference())) {
    error(E->getTryLoc(), "'try' needs 'operator*()' and 'error()' of '" +
                              toString(Ty.withoutConst()) +
                              "' to return references");
    return false;
  }

  // The function gives up here if there is no value, so it has to be
  // able to return what is there instead.
  QualType Result = CurFunction ? CurFunction->getReturnType() : QualType();
  llvm::StringRef ResultKind = stdTemplateName(Result);
  auto WrongFunction = [&](const std::string &Needed) {
    std::string Msg = "'try' returns from the function when '" +
                      toString(Ty.withoutConst()) + "' has no value, so ";
    if (!CurFunction)
      Msg += "it can only be used in a function that returns " + Needed;
    else if (CurFunction->isConstructor() || CurFunction->isDestructor())
      Msg += "it cannot be used in a constructor or destructor, which "
             "returns nothing";
    else
      Msg += "the function has to return " + Needed + "; '" +
             CurFunction->getName().str() + "' returns '" +
             (Result ? toString(Result) : std::string("void")) + "'";
    error(E->getTryLoc(), Msg, Operand->getRange());
    return false;
  };
  if (!IsExpected) {
    if (ResultKind != "optional")
      return WrongFunction("a 'std::optional'");
    const RecordDecl *RR = Result->getRecordDecl();
    Info.FromUnexpected =
        Use(RR, RR->getDefaultConstructor(), "the constructor without "
                                             "arguments");
    markDefaultInitUsed(RR);
  } else {
    QualType Error = Info.Error->getReturnType()->getReferent().withoutConst();
    std::string Needed =
        "a 'std::expected' with the error type '" + toString(Error) + "'";
    if (ResultKind != "expected")
      return WrongFunction(Needed);
    const RecordDecl *RR = Result->getRecordDecl();
    // Spec §9: the error types are the same; nothing converts one error
    // into another.
    llvm::ArrayRef<TemplateArg> Args = RR->getTemplateArgs();
    if (Args.size() != 2 || Args[1].Ty.getType() != Error.getType())
      return WrongFunction(Needed);
    // expected(unexpected<E>&&) names the class std::unexpected<E>.
    const RecordDecl *Unexpected = nullptr;
    for (const FunctionDecl *Ctor : RR->getConstructors()) {
      if (Ctor->getParams().size() != 1 || !Ctor->getReturnType())
        continue;
      QualType P = Ctor->getParams()[0]->getType();
      if (P && P->isRValueReference() &&
          stdTemplateName(P->getReferent()) == "unexpected") {
        Unexpected = P->getReferent()->getRecordDecl();
        Info.FromUnexpected = Ctor;
      }
    }
    Use(RR, Info.FromUnexpected, "a constructor from 'std::unexpected&&'");
    if (Broken)
      return false;
    Info.UnexpectedTy = Unexpected->getType();
    Info.MakeUnexpected =
        Use(Unexpected, Constructor(Unexpected, Error, Move),
            "a constructor from the error");
    markDestroyUsed(Info.UnexpectedTy);
  }
  if (Broken)
    return false;
  Info.ResultTy = Result;
  Info.ValueTy = ValueRef->getReferent();
  Info.Moves = Move;
  markDestroyUsed(Ty);
  return true;
}

QualType Sema::checkTry(TryExpr *E) {
  Expr *Operand = E->getOperand();
  QualType Ty = checkExpr(Operand);
  TryInfo Info;
  if (!Ty || !findTry(E, Ty, isLValue(Operand), Info))
    return {};
  Body->setTry(E, Info);
  setType(E, Info.ValueTy, /*IsLValue=*/true);
  if (Info.Moves)
    setXValue(E);
  return Info.ValueTy;
}

bool Sema::convertToBool(Expr *E) {
  QualType Ty = typeOf(E);
  if (!Ty || !Ty->isRecord())
    return Ty && Ty->isBool();
  bool Ambiguous = false;
  const FunctionDecl *Fn = findUserConversion(E, Ctx.getBoolType(), Ambiguous,
                                              /*AllowExplicit=*/true);
  // Only "operator bool" itself: a class that converts to a number is
  // not thereby a condition (spec §7.1).
  if (!Fn || !Fn->getReturnType().getNonReferenceType()->isBool())
    return false;
  // Where it cannot be used that is reported, and there is nothing to add.
  applyUserConversion(E, Fn, Ctx.getBoolType(), ConversionSite::Initialization);
  return true;
}

QualType Sema::literalHint(QualType Hint) const {
  if (!Hint || !Hint->isRecord())
    return Hint;
  const RecordDecl *R = Hint->getRecordDecl();
  const_cast<Sema *>(this)->completeClass(R);
  // Constructor templates are not asked: they take the literal as
  // whatever type it is given, so they have no type to give it.
  QualType Found;
  for (const FunctionDecl *Ctor : R->getConstructors()) {
    if (!Ctor->isConverting() || !Ctor->getReturnType())
      continue;
    QualType P =
        Ctor->getParams()[0]->getType().getNonReferenceType().withoutConst();
    if (!P || !P->isInteger())
      continue;
    if (Found && Found != P)
      return Hint; // no single answer
    Found = P;
  }
  return Found ? Found : Hint;
}

const FunctionDecl *Sema::findUserConversion(const Expr *E, QualType To,
                                             bool &Ambiguous,
                                             bool AllowExplicit) const {
  Ambiguous = false;
  QualType From = typeOf(E);
  if (!From || !To || To->isReference() || From.getType() == To.getType())
    return nullptr;
  const_cast<Sema *>(this)->requireComplete(From, nullptr);
  const_cast<Sema *>(this)->requireComplete(To, nullptr);
  Sema &S = *const_cast<Sema *>(this);
  // Each candidate with how well E fits it: for a constructor, how well E
  // fits its parameter; for a conversion operator, how well E fits the
  // object it is called on, and then how well what it gives fits To.
  struct Candidate {
    const FunctionDecl *Fn;
    int Object, Rank;
  };
  llvm::SmallVector<Candidate, 4> Found;
  auto Consider = [&](const FunctionDecl *F, int Object, int Rank) {
    if (Rank >= 0 && F->getReturnType() && S.checkMemberConstraint(F, nullptr))
      Found.push_back({F, Object, Rank});
  };
  // Only one conversion of this kind happens at a time (spec §5.2), so
  // the argument has to fit the parameter without another one.
  auto ArgRank = [&](const FunctionDecl *Ctor) {
    return findConversion(E, Ctor->getParams()[0]->getType(), /*User=*/false)
        .Rank;
  };
  if (To->isRecord()) {
    const RecordDecl *R = To->getRecordDecl();
    for (const FunctionDecl *Ctor : R->getConstructors())
      if (Ctor->isConverting())
        Consider(Ctor, 0, ArgRank(Ctor));
    for (const TemplateDecl *T : R->getConstructorTemplates())
      if (cast<FunctionDecl>(T->getPattern())->isConverting())
        if (const FunctionDecl *Ctor = S.deduceConversion(T, E))
          Consider(Ctor, 0, ArgRank(Ctor));
  }
  if (From->isRecord())
    for (const FunctionDecl *M : From->getRecordDecl()->getMethods()) {
      if (!M->isConversion() || !(M->isConverting() || AllowExplicit))
        continue;
      if (!M->acceptsObject(From.isConst(), !isLValue(E)))
        continue;
      QualType Result = M->getReturnType();
      if (!Result)
        continue;
      // On an object that is not const, the operator that is not const
      // fits better, as for any member function (spec §6).
      int Object = !From.isConst() && M->takesConstObject() ? 1 : 0;
      // What it gives is what is wanted, or converts to it as a number
      // or pointer does.
      QualType Value = Result.getNonReferenceType();
      if (Value.getType() == To.getType())
        Consider(M, Object, 0);
      else if (!To->isRecord() && isImplicitlyConvertible(Value, To))
        Consider(M, Object, 2);
    }
  // The object first, as C++ compares the arguments of two candidates
  // before what their results become ([over.match.best]).
  auto Beats = [&](const Candidate &A, const Candidate &B) {
    if (A.Fn->isConversion() && B.Fn->isConversion() && A.Object != B.Object)
      return A.Object < B.Object;
    if (A.Rank != B.Rank)
      return A.Rank < B.Rank;
    return S.winsTie(A.Fn, B.Fn);
  };
  for (const Candidate &C : Found)
    if (llvm::all_of(Found, [&](const Candidate &Other) {
          return &Other == &C || Beats(C, Other);
        }))
      return C.Fn;
  Ambiguous = !Found.empty();
  return nullptr;
}

bool Sema::rejectDeleted(const FunctionDecl *F, llvm::SMLoc Loc,
                         llvm::SMRange Range) {
  if (!F->isDeleted())
    return false;
  // "void f(double) = delete;": it was the best fit, and that is the error.
  error(Loc, "this calls '" + describeFunction(F) + "', which is deleted",
        Range);
  noteDeleted(F);
  return true;
}

void Sema::noteDeleted(const FunctionDecl *F) {
  F = F->getCanonical();
  auto It = WhyDeleted.find(F);
  if (!F->isDefaulted())
    note(F->getNameLoc(), "it is deleted here");
  else // by refuseDefault, maybe while another module was checked
    note(F->getNameLoc(),
         "it is '= default' here, and the compiler cannot write it " +
             (It == WhyDeleted.end() ? "for these template arguments"
                                     : "because " + It->second));
}

bool Sema::applyUserConversion(Expr *E, const FunctionDecl *Fn, QualType To,
                               ConversionSite Site) {
  const RecordDecl *R = Fn->getParent();
  if (!checkMemberAccess(R, Fn, Fn->getAccess(), E->getLoc()) ||
      rejectDeleted(Fn, E->getLoc(), E->getRange()))
    return false;
  UserConversion Conv;
  Conv.Fn = Fn;
  if (Fn->isConstructor()) {
    // The argument is converted to what the constructor takes; that is
    // recorded for E itself.
    if (!convertTo(E, Fn->getParams()[0]->getType(), ConversionSite::Argument))
      return false;
    // "implicit T(int32_t v, int32_t base = 10)": the rest are defaults.
    if (!checkDefaultArgs(Fn, 1, E->getLoc()))
      return false;
    if (!R->isValid()) {
      // Reported where the class is: the conversion is left out, so the
      // code around it cannot be run.
      ++UnsoundUses;
      return false;
    }
    Conv.Ty = To.withoutConst();
  } else {
    QualType Result = Fn->getReturnType();
    Conv.LValue = Result->isReference() && !Result->isRValueReference();
    Conv.Ty = Result.getNonReferenceType();
    // What the operator gives may still need converting, as a number or
    // pointer does.
    if (Conv.Ty.getType() != To.getType()) {
      Conv.Converted = To.withoutConst();
      Conv.LValue = false;
    }
  }
  if ((Fn->isConstructor() || !Fn->getReturnType()->isReference()) &&
      !checkDestroy(Conv.Ty, E->getLoc(), E->getRange()))
    return false;
  markUsed(Fn);
  markDestroyUsed(Conv.Ty);
  Body->setUserConversion(E, Conv);
  checkImmediateConversion(E, Conv);
  return true;
}

Sema::ImplicitConversion Sema::findConversion(const Expr *E, QualType To,
                                              bool User) const {
  using Kind = ImplicitConversion::KindTy;
  ImplicitConversion C;
  QualType From = typeOf(E);
  if (!From || !To)
    return C;
  auto Set = [&](Kind K, int Rank) {
    C.Kind = K;
    C.Rank = Rank;
  };
  // A conversion through a function loses to every other (level 3).
  auto Through = [&](QualType Target, Kind K) {
    if (!User)
      return;
    bool Ambiguous = false;
    C.Fn = findUserConversion(E, Target, Ambiguous);
    if (C.Fn)
      Set(K, 3);
    else if (Ambiguous)
      Set(Kind::Ambiguous, 3);
  };

  if (!To->isReference()) {
    if (From->isPointer() && To->isPointer()) {
      QualType TP = To->getPointee();
      // A class pointer to void* is worse than to any of its bases.
      C.Up = TP->isVoid() && From->getPointee()->isRecord()
                 ? 1 << 20
                 : std::max(baseDistance(From->getPointee(), TP), 0);
    }
    if (isImplicitlyConvertible(From, To))
      Set(Kind::Value, From.getType() == To.getType() ? 0 : 2);
    else
      Through(To, Kind::User);
    return C;
  }

  // The rules of C++ for initializing a reference ([dcl.init.ref]). A
  // reference to E itself, or to the base of its class in it (level 2).
  QualType Referent = To->getReferent();
  bool RValueRef = To->isRValueReference();
  bool Same = From.getType() == Referent.getType();
  int Base = baseDistance(From, Referent);
  C.Up = std::max(Base, 0);
  bool ConstOk = Referent.isConst() || !From.isConst();
  bool LValue = isLValue(E);
  if (Same || Base > 0) {
    int Rank = Same ? 0 : 2;
    // Never to less constness than the object has. "T&&" takes what is
    // given up or temporary, which is how a move is chosen over a copy;
    // "T&" takes an object with a name; "const T&" takes either, and
    // loses a tie to "T&" for an object that is not const.
    if (!ConstOk)
      return C;
    if (RValueRef ? LValue : !Referent.isConst() && !LValue)
      return C;
    if (Same && Referent.isConst() && !RValueRef)
      Rank = LValue && From.isConst() ? 0 : 1;
    Set(Kind::Bind, Rank);
  } else if (RValueRef || Referent.isConst()) {
    // A reference to a temporary made from E: the value widened, or what
    // a function makes of it.
    if (isImplicitlyConvertible(From, Referent)) {
      Set(Kind::BindTemporary, 2);
    } else {
      Through(Referent.withoutConst(), Kind::BindTemporary);
      // "T&& r = o;" where o gives out a reference to a T still in use.
      if (C.Fn && RValueRef && C.Fn->isConversion() &&
          C.Fn->getReturnType()->isReference() &&
          !C.Fn->getReturnType()->isRValueReference() &&
          C.Fn->getReturnType()->getReferent().getType() == Referent.getType())
        C = {};
    }
  } else if (User) {
    if ((C.Fn = findReferenceConversion(E, Referent)))
      Set(Kind::Bind, 3);
  }
  // A temporary made first is bound better by a "T&&", as one that needs
  // no conversion is ([over.ics.rank]/3.2.3), so that
  // "v.push_back("text")" moves the string it makes. Against a "const B&",
  // a "T&" bound to a base of an lvalue is the better fit, as for a T
  // itself (3.2.6); it never competes with a "T&&", which takes rvalues.
  if (C.Rank >= 2)
    C.Ref = RValueRef || !Referent.isConst() ? 1 : 2;
  return C;
}

const FunctionDecl *Sema::findReferenceConversion(const Expr *E,
                                                  QualType T) const {
  QualType From = typeOf(E);
  if (!From || !From->isRecord())
    return nullptr;
  auto &S = *const_cast<Sema *>(this);
  S.requireComplete(From, nullptr);
  const FunctionDecl *Best = nullptr;
  for (const FunctionDecl *M : From->getRecordDecl()->getMethods()) {
    if (!M->isConversion() || !M->isConverting() || !M->getReturnType() ||
        !M->getReturnType()->isReference() ||
        M->getReturnType()->isRValueReference() ||
        !M->acceptsObject(From.isConst(), !isLValue(E)))
      continue;
    QualType Given = M->getReturnType()->getReferent();
    if (Given.getType() != T.getType() || (Given.isConst() && !T.isConst()) ||
        !S.checkMemberConstraint(M, nullptr))
      continue;
    // On an object that is not const, the operator that is not const fits
    // better.
    if (!Best || (Best->takesConstObject() && !M->takesConstObject()))
      Best = M;
  }
  return Best;
}

Expr *Sema::bindReference(Expr *E, QualType RefTy, ConversionSite Site) {
  QualType Referent = RefTy->getReferent();
  QualType From = typeOf(E);
  // Through a function is left to convertTo, which says why not.
  ImplicitConversion C = findConversion(E, RefTy, /*User=*/false);
  bool Same = From.getType() == Referent.getType();
  bool Related = Same || baseDistance(From, Referent) > 0;
  switch (C.Kind) {
  case ImplicitConversion::Bind:
    // "Shape& s = circle;": the reference refers to the Shape in the
    // Circle. A temporary of a derived class lives as long as the
    // reference does, all of it.
    if (!Same) {
      Body->get(E).BoundBase = Referent->getRecordDecl();
      if (!checkUnambiguousBase(From->getRecordDecl(),
                                Referent->getRecordDecl(), E->getLoc()))
        return nullptr;
    }
    noteNotRead(E);
    return E;
  case ImplicitConversion::BindTemporary:
    // The value is put in a temporary object and the reference refers to
    // that. The result is then an rvalue, which is how code generation
    // knows.
    return implicitCast(E, Referent);
  default:
    break;
  }
  // "T& r = o;", "T&& r = o;" with the conversion operator of o.
  bool ToLValue = false;
  if (!Related && !Referent.isConst()) {
    ImplicitConversion Through = findConversion(E, RefTy);
    if (Through.Kind == ImplicitConversion::Bind)
      return applyUserConversion(E, Through.Fn, Referent, Site) ? E : nullptr;
    ToLValue = RefTy->isRValueReference() && !Through &&
               findReferenceConversion(E, Referent.withConst());
  }
  if (!Related && !ToLValue &&
      (RefTy->isRValueReference() || Referent.isConst()))
    return convertTo(E, Referent.withoutConst(), Site);

  std::string Ref = "'" + toString(RefTy) + "'";
  if (ToLValue)
    error(E->getLoc(),
          "cannot bind a reference of type " + Ref + " to what the conversion "
              "operator of '" + toString(From.withoutConst()) +
              "' gives: a reference to an object that is still in use",
          E->getRange());
  else if (RefTy->isRValueReference() && isLValue(E))
    error(E->getLoc(),
          "cannot bind a reference of type " + Ref +
              " to an object that is still in use; write "
              "'std::move(...)' to give its value up",
          E->getRange());
  else if (!RefTy->isRValueReference() && !isLValue(E))
    error(E->getLoc(),
          "cannot bind a reference of type " + Ref +
              " to a temporary value; it needs an object to refer to. Use '" +
              toString(Ctx.getReferenceType(Referent.withConst())) +
              "' to accept temporaries",
          E->getRange());
  else if (Related)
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
  const auto *Ref = dyn_cast<DeclRefExpr>(ignoreParens(const_cast<Expr *>(E)));
  return mayChange(E, typeOf(E), isLValue(E), Ref ? declOf(Ref) : nullptr,
                   OpLoc, Action);
}

bool Sema::mayChange(const Expr *E, QualType T, bool IsLValue, const Decl *D,
                     llvm::SMLoc OpLoc, const char *Action) {
  if (!IsLValue) {
    error(OpLoc,
          llvm::Twine("cannot ") + Action +
              " a temporary value; the operand must name an object: a "
              "variable, '*p', 'p[i]' or a member of one",
          E->getRange());
    return false;
  }
  if (T.isConst()) {
    // A copy a lambda holds, which its operator() sees as const.
    const auto *F = llvm::dyn_cast_or_null<FieldDecl>(D);
    const ClosureInfo *C = currentClosure();
    if (F && C && C->find(F) && CurFunction->isConst() &&
        !F->getType().isConst()) {
      error(OpLoc,
            llvm::Twine("cannot ") + Action + " '" + F->getName() +
                "': the lambda holds a copy of it, which it can only "
                "change if " +
                (CurFunction->isExplicitObject()
                     ? "its explicit object parameter is not const"
                     : "it is 'mutable'"),
            E->getRange());
      return false;
    }
    // Which variable, when one is named: a constexpr one is const
    // without saying so (C++ [dcl.constexpr]/6).
    std::string Why;
    const auto *V = llvm::dyn_cast_or_null<VarDecl>(D);
    QualType VT = V ? varType(V) : QualType();
    if (V && VT && V->getBoundTo())
      Why = ": '" + V->getName().str() + "' names a " +
            (varType(V->getBoundTo()).getNonReferenceType().isConst()
                 ? "member of a const object"
                 : "const member");
    else if (V && VT && !VT->isReference())
      Why = V->isConstexpr()
                ? ": '" + V->getName().str() + "' is constexpr, a constant"
                : ": '" + V->getName().str() + "' is declared const";
    error(OpLoc, llvm::Twine("cannot ") + Action + " a const object" + Why,
          E->getRange());
    return false;
  }
  return true;
}

//===----------------------------------------------------------------------===//
// Expressions
//===----------------------------------------------------------------------===//

const ModuleDecl *Sema::importedStd() const {
  if (CurModule->getNamespace() == "std")
    return CurModule;
  for (const ImportDecl &Import : CurFile->getImports())
    if (Import.Namespace == "std")
      return Import.Target;
  return nullptr;
}

bool Sema::isOrderingType(QualType T) const {
  if (!T || !T->isEnum())
    return false;
  const EnumDecl *E = T->getEnumDecl();
  return E->getModule()->getNamespace() == "std" && !E->getParentClass() &&
         (E->getName() == "strong_ordering" ||
          E->getName() == "partial_ordering");
}

QualType Sema::orderingType(llvm::SMLoc Loc, bool Partial) {
  llvm::StringRef Name = Partial ? "partial_ordering" : "strong_ordering";
  const ModuleDecl *Std = importedStd();
  if (!Std) {
    error(Loc, "the result of '<=>' is a 'std::" + Name +
                   "', and this file does not import 'std'; add 'import "
                   "std;' at the top of the file");
    return {};
  }
  noteName(Std, Name);
  auto *E = llvm::dyn_cast_if_present<EnumDecl>(Std->Names.lookup(Name));
  if (E)
    completeEnum(E);
  const EnumeratorDecl *Less = E ? E->findEnumerator("less") : nullptr;
  const EnumeratorDecl *Greater = E ? E->findEnumerator("greater") : nullptr;
  if (!E || !E->getUnderlyingType()->isBuiltin(BuiltinTypeKind::Int8) ||
      !Less || !Greater || int8_t(Less->getValue()) != -1 ||
      Greater->getValue() != 1) {
    error(Loc, "the standard library's '" + Name + "' is not the enum the "
               "compiler expects: an 'int8_t' with 'less' as -1 and "
               "'greater' as 1");
    return {};
  }
  return E->getType();
}

const RecordDecl *Sema::stringViewClass(const Expr *Literal) {
  const ModuleDecl *Std = importedStd();
  if (!Std) {
    error(Literal->getLoc(),
          "a string literal is a 'std::string_view', and this file does not "
          "import 'std'; add 'import std;' at the top of the file, or write "
          "c\"...\" for a 'const char*'",
          Literal->getRange());
    return nullptr;
  }
  noteName(Std, "string_view");
  const auto *View =
      llvm::dyn_cast_if_present<RecordDecl>(Std->Names.lookup("string_view"));
  QualType Chars = Ctx.getPointerType(Ctx.getCharType().withConst());
  if (!View || View->isUnion() || View->getFields().size() != 2 ||
      View->getFields()[0]->getType() != Chars ||
      !View->getFields()[1]->getType() ||
      !View->getFields()[1]->getType()->isBuiltin(BuiltinTypeKind::Size)) {
    error(Literal->getLoc(),
          "the standard library's 'string_view' is not the class the "
          "compiler expects: its members are a 'const char*' and a 'size_t'",
          Literal->getRange());
    return nullptr;
  }
  return View;
}

const RecordDecl *Sema::sourceLocationClass(const Expr *E) {
  const ModuleDecl *Std = importedStd();
  if (!Std) {
    error(E->getLoc(),
          "'__builtin_source_location' makes a 'std::source_location', and "
          "this file does not import 'std'; add 'import std;' at the top of "
          "the file",
          E->getRange());
    return nullptr;
  }
  noteName(Std, "source_place");
  const auto *R = llvm::dyn_cast_if_present<RecordDecl>(
      Std->Names.lookup("source_place"));
  // The compiler fills in the members, in this order.
  QualType Chars = Ctx.getPointerType(Ctx.getCharType().withConst());
  auto IsUInt32 = [](const FieldDecl *F) {
    return F->getType() && F->getType()->isBuiltin(BuiltinTypeKind::UInt32);
  };
  if (!R || R->isUnion() || R->getFields().size() != 4 ||
      R->getFields()[0]->getType() != Chars ||
      R->getFields()[1]->getType() != Chars || !IsUInt32(R->getFields()[2]) ||
      !IsUInt32(R->getFields()[3])) {
    error(E->getLoc(),
          "the standard library's 'source_place' is not the class the "
          "compiler expects: its members are two 'const char*' and two "
          "'uint32_t'",
          E->getRange());
    return nullptr;
  }
  return R;
}

void Sema::checkStandalone(llvm::ArrayRef<Expr *> Exprs) {
  for (Expr *E : Exprs)
    if (auto *L = dyn_cast<InitListExpr>(E); L && !L->getTypeRepr())
      checkStandalone(L->getArgs());
    else if (auto *D = dyn_cast<DesignatedExpr>(E))
      checkStandalone(D->getValue());
    else
      checkExpr(E);
}

bool Sema::isDecltypeCall(const Expr *E) const {
  // "decltype((f()))" is the same.
  const Expr *Operand = DecltypeOperand;
  bool Found = Operand == E;
  while (const auto *P = llvm::dyn_cast_or_null<ParenExpr>(Operand)) {
    Operand = P->getInner();
    Found |= Operand == E;
  }
  return Found && !isa<InitListExpr>(Operand);
}

QualType Sema::checkExpr(Expr *E, QualType Hint) {
  // One whose errors have been reported is not checked again (an argument
  // checked against a parameter, and then on its own): they would be
  // reported twice, and nothing new would be learned.
  if (Body->get(E).Failed)
    return {};
  unsigned Before = Diags.getNumErrors();
  unsigned RealBefore = realErrors();
  unsigned UnsoundBefore = UnsoundUses;
  UseLoc = E->getLoc();
  QualType Ty = checkExprOfKind(E, Hint);
  // Again: the operands have been checked in between.
  UseLoc = E->getLoc();
  // A class is complete before anything uses an object of it.
  if (Ty && !requireComplete(Ty, E))
    Ty = {};
  // An expression that creates an object of class type: wherever the
  // object ends up, it is destroyed in the end. Only the call that is all
  // of a decltype makes no object ([dcl.type.decltype]).
  bool Creates = Ty && Ty->isRecord() && !isGLValue(E);
  if (Creates && !isDecltypeCall(E) &&
      !checkDestroy(Ty, E->getLoc(), E->getRange()))
    Ty = {};
  // Not while errors are only counted or held back: then they may not be
  // reported, and checking again is how they are.
  if (!Ty && !Trap && !Held && Diags.getNumErrors() != Before)
    Body->get(E).Failed = true;
  // After an error, an expression without a type, or of a class that
  // error left invalid, cannot be run; nor can the code around it.
  if (!Trap && !Held && !isWhole()) {
    bool Sound = Ty && isSoundType(Ty);
    // A call makes the arguments as the parameters say.
    if (const auto *Call = dyn_cast<CallExpr>(E); Sound && Call)
      if (const FunctionDecl *Fn = Body->calleeOf(Call))
        for (const ParamDecl *P : Fn->getParams())
          Sound = Sound && isSoundType(P->getType());
    if (!Sound)
      ++UnsoundUses;
  }
  if (UnsoundUses != UnsoundBefore || realErrors() != RealBefore)
    Body->get(E).Unsound = true;
  if (Ty && Creates)
    markDestroyUsed(Ty);
  return Ty;
}

QualType Sema::checkExprOfKind(Expr *E, QualType Hint) {
  // A destination of type "T&" asks for a T.
  Hint = Hint.getNonReferenceType();

  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    return checkIntegerLiteral(cast<IntegerLiteral>(E), Hint,
                               /*Negated=*/false);

  case Expr::K_FloatLiteral: {
    auto *L = cast<FloatLiteral>(E);
    if (!checkFloatLiteral(L))
      return {};
    setType(E, Ctx.getBuiltinType(L->isFloat() ? BuiltinTypeKind::Float
                                               : BuiltinTypeKind::Double));
    return typeOf(E);
  }

  case Expr::K_BoolLiteral:
    setType(E, Ctx.getBoolType());
    return typeOf(E);

  case Expr::K_CharLiteral: {
    std::optional<char> V = valueOf(cast<CharLiteral>(E));
    if (!V)
      return {};
    setValue(E, static_cast<uint8_t>(*V));
    setType(E, Ctx.getCharType());
    return typeOf(E);
  }

  case Expr::K_StringLiteral: {
    auto *S = cast<StringLiteral>(E);
    std::optional<std::string> Bytes = valueOf(S);
    if (!Bytes)
      return {};
    this->Body->setBytes(S, Ctx.copyString(*Bytes));
    if (S->isCString()) {
      setType(E, Ctx.getPointerType(Ctx.getCharType().withConst()));
      return typeOf(E);
    }
    // "text" is a std::string_view: where the characters are and how
    // many, without the '\0' that ends a C string.
    const RecordDecl *View = stringViewClass(E);
    if (!View)
      return {};
    setType(E, View->getType());
    return typeOf(E);
  }

  case Expr::K_NullptrLiteral:
    setType(E, Ctx.getBuiltinType(BuiltinTypeKind::NullPtr));
    return typeOf(E);

  case Expr::K_DeclRef:
    return checkDeclRef(cast<DeclRefExpr>(E), Hint);

  case Expr::K_Paren: {
    // Parentheses change nothing: same type, same value category.
    Expr *Inner = cast<ParenExpr>(E)->getInner();
    if (!checkExpr(Inner, Hint))
      return {};
    setTypeFrom(E, Inner);
    return typeOf(E);
  }

  case Expr::K_Try:
    return checkTry(cast<TryExpr>(E));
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
    return checkMember(cast<MemberExpr>(E), Hint);
  case Expr::K_InitList:
    if (cast<InitListExpr>(E)->isBracedList())
      return checkBracedList(cast<InitListExpr>(E), Hint);
    return checkInitList(cast<InitListExpr>(E));
  case Expr::K_This:
    return checkThis(cast<ThisExpr>(E));
  case Expr::K_ObjectArg: // its type is known when it is made
    return typeOf(E);
  case Expr::K_Lambda:
    return checkLambda(cast<LambdaExpr>(E));
  case Expr::K_Move:
    return checkMove(cast<MoveExpr>(E), Hint);
  case Expr::K_BuiltinCall:
    return checkBuiltinCall(cast<BuiltinCallExpr>(E));
  case Expr::K_TypeTrait:
    return checkTypeTrait(cast<TypeTraitExpr>(E));
  case Expr::K_Requires:
    return checkRequiresExpr(cast<RequiresExpr>(E));
  case Expr::K_Enumerator:
    return checkEnumerator(cast<EnumeratorExpr>(E), Hint);
  case Expr::K_Designated:
    error(E->getLoc(),
          "'." + cast<DesignatedExpr>(E)->getName() +
              " = value' gives a member of a class without constructors its "
              "value, and this does not create one",
          E->getRange());
    checkExpr(cast<DesignatedExpr>(E)->getValue());
    return {};
  case Expr::K_PackExpansion:
    error(cast<PackExpansionExpr>(E)->getEllipsisLoc(),
          "'...' expands a parameter pack into a list of arguments: of a "
          "call, of 'T{...}', or of a template; one value is expected here");
    return {};
  case Expr::K_PackElement:
    return checkPackElement(cast<PackElementExpr>(E), Hint);
  case Expr::K_PackIndex:
    return checkPackIndex(cast<PackIndexExpr>(E));
  case Expr::K_SizeofPack:
    return checkSizeofPack(cast<SizeofPackExpr>(E));
  case Expr::K_Fold:
    return checkFold(cast<FoldExpr>(E));
  }
  llvm_unreachable("unknown expression kind");
}

bool Sema::isVariableTemplate(const Decl *D) {
  if (const auto *V = llvm::dyn_cast_if_present<VarDecl>(D))
    return V->getParentClass() && V->getParentClass()->isVariableTemplate();
  const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
  return T && T->isClassTemplate() &&
         cast<RecordDecl>(T->getPattern())->isVariableTemplate();
}

VarDecl *Sema::findTemplateVariable(DeclRefExpr *E, bool &IsOne) {
  IsOne = false;
  const Decl *D = nullptr;
  const ModuleDecl *Mod = CurModule;
  if (E->getQualifier().empty()) {
    D = lookup(E->getName());
  } else if (isOwnQualifier(E->getQualifier())) {
    D = CurModule->Names.lookup(E->getName());
  } else {
    // A module the file does not import is reported by checkDeclRef.
    Mod = nullptr;
    for (const ImportDecl &Import : CurFile->getImports())
      if (Import.Namespace == E->getQualifier() && Import.Target) {
        Mod = Import.Target;
        D = Mod->Names.lookup(E->getName());
      }
  }
  // Inside its own initializer the name is the variable of the class
  // being checked; as in C++ it means the template there.
  if (const auto *Self = llvm::dyn_cast_if_present<VarDecl>(D);
      Self && Self->getParentClass() &&
      Self->getParentClass()->isVariableTemplate())
    D = Self->getParentClass()->getTemplate();
  const auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
  if (!T || !T->isClassTemplate() ||
      !cast<RecordDecl>(T->getPattern())->isVariableTemplate())
    return nullptr;
  IsOne = true;
  if (Mod)
    noteName(Mod, E->getName());
  if (Mod && Mod != CurModule && !T->isExported()) {
    error(E->getLoc(),
          "'" + E->getName() + "' is not exported from module '" +
              Mod->getName() + "'; only declarations marked 'export' can be "
              "used from another module",
          E->getRange());
    note(T->getNameLoc(), "'" + E->getName() + "' is declared here");
    return nullptr;
  }
  // Reported where it is written.
  if (cast<RecordDecl>(T->getPattern())->getTemplateVariable()->isInvalid())
    return nullptr;
  if (!E->hasTemplateArgs()) {
    error(E->getLoc(),
          "'" + E->getName() + "' is a variable template; say which "
          "variable: '" + E->getName() + "<...>'",
          E->getRange());
    return nullptr;
  }
  // The class it is kept as: made from the template, or a specialization.
  llvm::SmallVector<TemplateArg, 2> Args;
  if (!resolveTemplateArgs(T, E->getTemplateArgs(), E->getRange(), Args))
    return nullptr;
  QualType Ty = instantiateClass(T, Args, E->getLoc());
  if (!Ty)
    return nullptr;
  const RecordDecl *R = Ty->getRecordDecl();
  VarDecl *V = R->getTemplateVariable();
  if (!V) {
    // "template<> struct x_v<int32_t> { };"
    error(E->getLoc(),
          "'" + toString(Ty) + "' is written as a class, so it is not a "
          "variable of the variable template '" + E->getName() + "'",
          E->getRange());
    note(R->getNameLoc(), "it is written here");
    return nullptr;
  }
  return checkGlobal(V, E->getLoc()) ? V : nullptr;
}

bool Sema::resolveName(DeclRefExpr *E, Named &N) {
  // "Hashable<T>": whether the concept holds, a bool.
  bool Hidden = false;
  if (const ConceptDecl *C = findConcept(E->getQualifier(), E->getName(),
                                         E->getRange(), &Hidden)) {
    N.Holds = holdsAsWritten(E, C);
    return N.Holds && N.is(C, Ctx.getBoolType());
  }
  if (Hidden)
    return false;
  // "x_v<int32_t>": a variable made from a template.
  bool IsVariableTemplate;
  if (VarDecl *V = findTemplateVariable(E, IsVariableTemplate))
    return N.is(V, V->getType());
  if (IsVariableTemplate)
    return false;
  auto NoTemplate = [&](const std::string &Name) {
    error(E->getLoc(),
          "'" + Name + "' is a function template; using one as a value is "
          "not implemented yet, so wrap the call in a lambda",
          E->getRange());
    return false;
  };
  // "geom::area" outside a call. Functions are all a module has at
  // namespace scope besides classes, and a function can only be called.
  if (!E->getQualifier().empty()) {
    const ModuleDecl *Mod;
    if (!findModule(E->getQualifier(), E->getRange(), Mod))
      return false;
    // "std::nullopt": a constant of the module.
    if (auto *V =
            llvm::dyn_cast_or_null<VarDecl>(Mod->Names.lookup(E->getName()))) {
      noteName(Mod, E->getName());
      if (Mod != CurModule && !V->isExported()) {
        error(E->getLoc(),
              "'" + E->getName() + "' is not exported from module '" +
                  Mod->getName() + "'; only declarations marked 'export' "
                  "can be used from another module",
              E->getRange());
        note(V->getNameLoc(), "'" + V->getName() + "' is declared here");
        return false;
      }
      return checkGlobal(V, E->getLoc()) && N.is(V, V->getType());
    }
    if (Mod->FunctionTemplates.count(E->getName()))
      return NoTemplate((E->getQualifier() + "::" + E->getName()).str());
    return lookupModuleFunctions(Mod, E->getName(), E->getRange(),
                                 N.Functions);
  }
  if (isOwnInitializerUse(E->getName(), E->getRange()))
    return false;
  Decl *D = lookup(E->getName());
  // "&n" in a lambda that captures the constexpr variable n: the member of
  // the closure. Its other uses are the constant (checkLambda).
  if (llvm::isa_and_present<ConstantDecl>(D) && E->isAddressOperand())
    if (const RecordDecl *Class = currentClass(); Class && Class->getClosure())
      if (const FieldDecl *F = Class->findField(E->getName()))
        D = const_cast<FieldDecl *>(F);
  if (D && !isMemberNameUnambiguous(D, E->getName(), E->getLoc()))
    return false;
  if (!D) {
    if (FunctionsByName.count(E->getName()))
      return false;
    if (Trap && !Trap->Errors)
      Trap->Undeclared = true;
    if (Lexer::isRemovedKeyword(E->getName()))
      return false; // "typeid", which the lexer reported
    bool FuncName = E->getName() == "__func__" ||
                    E->getName() == "__FUNCTION__" ||
                    E->getName() == "__PRETTY_FUNCTION__";
    error(E->getLoc(),
          "use of undeclared name '" + E->getName() + "'" +
              (FuncName ? "; the name of the function is "
                          "'std::source_location::current()"
                          ".function_name()'"
                        : ""),
          E->getRange());
    noteOuterMember(E->getName());
    return false;
  }
  if (isa<PackDecl>(D)) {
    error(E->getLoc(),
          "'" + E->getName() + "' is a parameter pack; it stands for several "
          "values and has to be expanded with '...', as in 'f(" +
              E->getName() + "...)'",
          E->getRange());
    return false;
  }

  // A template parameter that is a value: a constant, not an object.
  if (const auto *C = dyn_cast<ConstantDecl>(D))
    return N.is(D, C->getType());
  // A name of an enum that "using enum" brought in.
  if (const auto *Name = dyn_cast<EnumeratorDecl>(D))
    return N.is(D, Name->getParent()->getType());
  if (auto *V = dyn_cast<VarDecl>(D); V && V->isGlobal())
    return checkGlobal(V, E->getLoc()) && N.is(D, V->getType());
  if (const auto *V = dyn_cast<VarDecl>(D))
    return N.is(D, varType(V));
  if (const auto *P = dyn_cast<ParamDecl>(D)) {
    if (!Unevaluated && rejectDefaultArgName(P, P->getName(), E->getRange()))
      return false;
    QualType Ty = P->getType();
    return N.is(D, Ty && ConstCopies.count(P)
                       ? Ty.getNonReferenceType().withConst()
                       : Ty);
  }
  if (const auto *F = dyn_cast<FieldDecl>(D)) {
    // In the type of a member, as in C++: the members before it.
    if (DeclaringField && !CurFunction && UnevaluatedClass &&
        llvm::is_contained(UnevaluatedClass->getFields(), DeclaringField) &&
        llvm::is_contained(UnevaluatedClass->getFields(), F) &&
        F->getIndex() >= DeclaringField->getIndex()) {
      error(E->getLoc(),
            "'" + F->getName() + "' is declared further down; 'decltype' "
            "can only ask about the members before it",
            E->getRange());
      return false;
    }
    // A member of a base, named on its own, may be private to it.
    if (F->getParent() && !F->getParent()->isClosure() &&
        !checkMemberAccess(F->getParent(), F, F->getAccess(), E->getLoc(),
                           implicitObjectClass()))
      return false;
    if (DefaultArgOf && !CurFunction) {
      // "sizeof(m)" needs no object.
      if (!Unevaluated) {
        rejectDefaultArgName(F, F->getName(), E->getRange());
        return false;
      }
      return askNamedField(F, E->getLoc()) && N.is(D, F->getType());
    }
    // "this->member", or what a lambda captured.
    return N.is(D, implicitMemberType(F, E->getLoc(), E->getRange()));
  }
  if (const auto *T = dyn_cast<TemplateDecl>(D);
      T && isa<FunctionDecl>(T->getPattern()))
    return NoTemplate(E->getName().str());
  const auto *F = dyn_cast<FunctionDecl>(D);
  if (!F) {
    error(E->getLoc(),
          "'" + E->getName() + "' is a " +
              (isa<TemplateDecl>(D) ? "template" : "type") + ", not a value",
          E->getRange());
    return false;
  }
  // A static member function: a pointer to it, as to any function.
  if (F->isStatic() && F->getParent() && !F->isInClosure()) {
    N.Functions = staticMethods(F->getParent(), E->getName());
    return true;
  }
  if (F->isMethod() || F->isExplicitObject()) {
    // C++ has "&Class::f", a pointer to a member function; Kern does
    // not (spec §3.1).
    error(E->getLoc(),
          "'" + E->getName() + "' is a member function, which cannot be used "
          "as a value; a lambda can call it: '[this](...) { return " +
              E->getName() + "(...); }'",
          E->getRange());
    return false;
  }
  // checkCall handles a function name in callee position itself.
  noteName(CurModule, E->getName());
  askFunctions(CurModule, E->getName());
  llvm::append_range(N.Functions, CurModule->Functions.lookup(E->getName()));
  return true;
}

QualType Sema::checkDeclRef(DeclRefExpr *E, QualType Hint) {
  Named N;
  if (!resolveName(E, N))
    return {};
  if (!N.D)
    return checkFunctionName(E, N.Functions, Hint);
  setTarget(E, N.D);
  if (N.Holds)
    setValue(E, *N.Holds);
  if (const auto *F = dyn_cast<FieldDecl>(N.D); F && !(DefaultArgOf && !CurFunction))
    noteMemberUse(E, F);
  setType(E, N.Ty, !N.isConstant());
  return N.Ty;
}

QualType Sema::functionTypeOf(const FunctionDecl *F) {
  llvm::SmallVector<QualType, 4> Params;
  for (const ParamDecl *P : F->getParams()) {
    if (!P->getType())
      return {};
    Params.push_back(P->getType());
  }
  return Ctx.getFunctionType(F->getReturnType(), Params, F->isVariadic());
}

QualType Sema::pointedToType(FunctionDecl *F, const Expr *E,
                             llvm::StringRef Name) {
  if (!F->getReturnType())
    return {}; // its declaration is broken, which was reported
  if (F->isDeleted()) {
    error(E->getLoc(), "'" + Name + "' is deleted; there is no function to "
                       "point to", E->getRange());
    noteDeleted(F);
    return {};
  }
  // "auto f()": the type is known once the body is checked.
  return requireReturnType(F, E->getLoc(), E->getRange()) ? functionTypeOf(F)
                                                          : QualType();
}

QualType Sema::checkFunctionName(DeclRefExpr *E,
                                 llvm::ArrayRef<FunctionDecl *> Candidates,
                                 QualType Hint) {
  std::string Name = (E->getQualifier().empty()
                          ? E->getName()
                          : E->getQualifier() + "::" + E->getName())
                         .str();
  return checkFunctionName(E, Name, Candidates, Hint);
}

QualType Sema::checkFunctionName(Expr *E, llvm::StringRef Name,
                                 llvm::ArrayRef<FunctionDecl *> Candidates,
                                 QualType Hint) {
  FunctionDecl *F = nullptr;
  if (Candidates.size() == 1) {
    F = Candidates[0];
  } else {
    // "Fn p = f;": the overload whose type the pointer is made for.
    QualType Wanted = Hint && Hint->isFunctionPointer()
                          ? Hint->getPointee().withoutConst()
                          : QualType();
    if (Wanted)
      for (FunctionDecl *C : Candidates) {
        if (C->getReturnType() &&
            !requireReturnType(C, E->getLoc(), E->getRange()))
          return {};
        if (C->getReturnType() && functionTypeOf(C) == Wanted)
          F = C;
      }
    if (!F) {
      error(E->getLoc(),
            Wanted ? "no overload of '" + Name + "' has the type '" +
                         toString(Wanted) + "'"
                   : "'" + Name + "' names " + llvm::Twine(Candidates.size()) +
                         " overloaded functions; say which one by giving "
                         "the pointer a type: 'using Fn = R(*)(Args...); Fn "
                         "p = " + Name + ";'",
            E->getRange());
      for (const FunctionDecl *C : Candidates)
        note(C->getNameLoc(), "candidate: '" + toString(functionTypeOf(C)) +
                                  "'");
      return {};
    }
  }
  QualType Fn = pointedToType(F, E, Name);
  if (!Fn)
    return {};
  markUsed(F);
  setTarget(E, F);
  QualType Ty = Ctx.getPointerType(Fn);
  setType(E, Ty);
  checkImmediateName(E, F);
  return Ty;
}

bool Sema::requireThis(const Expr *E) {
  // Inside a lambda, the object of the member function it is in.
  const RecordDecl *R = implicitObjectClass();
  if (!R || (!CurFunction && !DefaultInitClass)) {
    error(E->getLoc(), "'this' can only be used inside a member function "
                       "or a default member initializer");
    return false;
  }
  if (inStaticMember()) {
    if (outermostFunction()->isExplicitObject())
      error(E->getLoc(), noThisFunction() + " has no 'this'; the object is "
                                            "that parameter");
    else
      error(E->getLoc(), noThisFunction() + " has no 'this': it is not "
                                            "called on an object");
    return false;
  }
  return requireCapturedThis(E->getLoc(), E->getRange(),
                             "'this' is the object of the enclosing member "
                             "function");
}

QualType Sema::checkThis(ThisExpr *E) {
  if (!requireThis(E))
    return {};
  setType(E, Ctx.getPointerType(implicitObjectType()));
  return typeOf(E);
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
        setType(P, Ty);
      setType(E, Ty);
      return Ty;
    }
  }

  // "&f" for a pointer to one overload of f: which one, the type says.
  bool PassHint = Op == UnaryOp::Plus || Op == UnaryOp::Minus ||
                  Op == UnaryOp::BitNot ||
                  (Op == UnaryOp::AddrOf && Hint && Hint->isFunctionPointer());
  QualType Full = checkExpr(Operand, PassHint ? Hint : QualType());
  if (!Full)
    return {};
  QualType Ty = Full.withoutConst();
  const char *Spelling = getSpelling(Op);

  // On an object of class type the operator calls an operator function,
  // and on a value of an enum, which has no operators of its own. '&' is
  // the exception: it always takes the address.
  // "!o" asks for a bool, like a condition, unless the class says what
  // '!' means for it.
  if (Op == UnaryOp::LogicalNot && Ty->isRecord() &&
      !hasMemberFunction(memberScope(Ty->getRecordDecl(), "operator!"),
                         "operator!") &&
      convertToBool(Operand)) {
    setType(E, Ctx.getBoolType());
    return Ctx.getBoolType();
  }
  // "+[](int32_t x) { ... }": the pointer the lambda converts to.
  if (Op == UnaryOp::Plus && Ty->isRecord() &&
      Ty->getRecordDecl()->isClosure())
    for (const FunctionDecl *M : Ty->getRecordDecl()->getMethods())
      if (M->isClosureConversion() && M->getReturnType()) {
        QualType Pointer = M->getReturnType();
        if (!applyUserConversion(Operand, M, Pointer,
                                 ConversionSite::Initialization))
          return {};
        setType(E, Pointer);
        return Pointer;
      }
  if ((Ty->isRecord() || Ty->isEnum()) && Op != UnaryOp::AddrOf) {
    Expr *Operands[] = {Operand};
    const FunctionDecl *F = resolveOperator(
        Spelling, Operands,
        E->getOpLoc(), E->getRange(), /*MarkerParams=*/isPostfix(Op) ? 1 : 0);
    if (!F)
      return {};
    setTarget(E, F);
    return setCallResult(E, F);
  }

  auto Invalid = [&](const char *Wanted) {
    error(E->getOpLoc(),
          llvm::Twine("operator '") + Spelling + "' needs " + Wanted +
              ", but the operand has type '" + toString(Ty) + "'",
          Operand->getRange());
    return QualType();
  };

  switch (Op) {
  case UnaryOp::Plus:
    // "+p" is p, "+f" the pointer to f ([expr.unary.op]/7).
    if (Ty->isPointer()) {
      setType(E, Ty);
      return Ty;
    }
    [[fallthrough]];
  case UnaryOp::Minus:
    if (!Ty->isArithmetic())
      return Invalid("a number");
    setType(E, Ty);
    return Ty;

  case UnaryOp::LogicalNot:
    // No conversion to bool, so !p and !n are not allowed (spec §7.1).
    if (!Ty->isBool())
      return Invalid("a 'bool'");
    setType(E, Ty);
    return Ty;

  case UnaryOp::BitNot:
    if (!Ty->isInteger())
      return Invalid("an integer");
    setType(E, Ty);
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
    // "*fp" is the function, which has no value of its own: as in C++,
    // using it gives the pointer back, so "(*fp)(x)" is "fp(x)".
    if (Pointee->isFunction()) {
      setType(E, Ty);
      return Ty;
    }
    setType(E, Pointee, /*IsLValue=*/true);
    return Pointee;
  }

  case UnaryOp::AddrOf: {
    // "&f" is a pointer to f, the same as "f".
    if (Body->designatesFunction(Operand)) {
      setType(E, Ty);
      return Ty;
    }
    if (!isLValue(Operand)) {
      error(E->getOpLoc(), "cannot take the address of a temporary value",
            Operand->getRange());
      return {};
    }
    noteNotRead(Operand);
    // The pointee keeps the object's constness: &c is "const T*".
    QualType Result = Ctx.getPointerType(Full);
    setType(E, Result);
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
        Ty->isArithmetic() || (Ty->isPointer() && !Ty->getPointee()->isVoid() &&
                               !Ty->getPointee()->isFunction());
    if (!Steppable)
      return Invalid("a number or an object pointer");
    // ++x is the variable itself; x++ is a copy of its old value.
    setType(E, Ty, /*IsLValue=*/!isPostfix(Op));
    return Ty;
  }
  }
  llvm_unreachable("unknown unary operator");
}

void Sema::checkOperandPair(Expr *LHS, Expr *RHS, QualType Hint) {
  if (hasLiteralType(LHS) && !hasLiteralType(RHS)) {
    QualType R = checkExpr(RHS, Hint);
    checkExpr(LHS, R ? literalHint(R) : Hint);
  } else {
    QualType L = checkExpr(LHS, Hint);
    checkExpr(RHS, hasLiteralType(RHS) && L ? literalHint(L) : Hint);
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
  // The type of a shift is that of its left operand, and the amount has
  // nothing to do with it: the 1 of "1 << n" does not become a uint8_t
  // because n is one.
  bool IsShift = Op == BinaryOp::Shl || Op == BinaryOp::Shr;
  QualType LHint = ResultIsOperandType ? Hint : QualType();
  QualType RHint = IsShift ? QualType() : LHint;
  Expr *LHS = E->getLHS(), *RHS = E->getRHS();
  bool LIsLiteral = isIntegerLiteralForm(LHS);
  bool RIsLiteral = isIntegerLiteralForm(RHS);
  if (LIsLiteral && RIsLiteral) {
    checkOperandPair(LHS, RHS, LHint);
  } else {
    // An integer literal takes its type from the operand next to it, so
    // the other operand is checked first. If that one is an object of
    // class type, the operator is a call to an operator function, and the
    // literal takes the type of the parameter it is passed to instead.
    // "1 << n" follows the other operand too, but has a type of its own
    // as an argument.
    bool LFollows = !LIsLiteral && !IsShift && hasLiteralType(LHS) &&
                    !hasLiteralType(RHS);
    bool RFollows = !RIsLiteral && !IsShift && hasLiteralType(RHS) &&
                    !hasLiteralType(LHS);
    auto HintFrom = [](QualType Other, QualType Else) {
      return Other && Other->isInteger() ? Other.withoutConst() : Else;
    };
    QualType L, R;
    if (LFollows) {
      R = checkExpr(RHS, RHint);
      L = checkExpr(LHS, HintFrom(R, LHint));
    } else {
      L = LIsLiteral ? QualType() : checkExpr(LHS, LHint);
      R = RIsLiteral ? QualType()
                     : checkExpr(RHS, RFollows ? HintFrom(L, RHint) : RHint);
    }
    bool Broken = (!LIsLiteral && !L) || (!RIsLiteral && !R);
    if (!Broken && usesOperatorFunction(Op, L, R))
      return checkOverloadedBinary(E);
    if (LIsLiteral)
      checkExpr(LHS, R && !IsShift ? R : LHint);
    if (RIsLiteral)
      checkExpr(RHS, L ? L : RHint);
  }
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr) {
    convertToBool(LHS);
    convertToBool(RHS);
  }
  if (!typeOf(E->getLHS()) || !typeOf(E->getRHS()))
    return {};

  QualType Result = checkBinaryOperands(Op, E);
  if (Result && !checkLiteralArithmetic(E, Result))
    return {};
  if (Result)
    setType(E, Result);
  return Result;
}

bool Sema::checkLiteralArithmetic(BinaryExpr *E, QualType T) {
  if (!T->isInteger() || !isIntegerLiteralForm(E->getLHS()) ||
      !isIntegerLiteralForm(E->getRHS()))
    return true;
  // "1 / 0" has no value; that is not reported here.
  llvm::SaveAndRestore<const Expr *> Keep(NotConstant);
  std::optional<llvm::APSInt> L = evaluate(E->getLHS());
  std::optional<llvm::APSInt> R = evaluate(E->getRHS());
  return !L || !R || checkLiteralArithmetic(E, T, *L, *R);
}

bool Sema::checkLiteralArithmetic(const BinaryExpr *E, QualType T,
                                  const llvm::APSInt &L,
                                  const llvm::APSInt &R) {
  BinaryOp Op = E->getOp();
  // Wide enough for the exact result of every operator.
  unsigned Width = T->getIntegerWidth();
  auto Widen = [](const llvm::APSInt &V) {
    llvm::APSInt W = V.extend(192);
    W.setIsSigned(true);
    return W;
  };
  llvm::APSInt A = Widen(L), B = Widen(R), Exact(192, /*isUnsigned=*/false);
  switch (Op) {
  case BinaryOp::Add:
    Exact = A + B;
    break;
  case BinaryOp::Sub:
    Exact = A - B;
    break;
  case BinaryOp::Mul:
    Exact = A * B;
    break;
  case BinaryOp::Shl:
  case BinaryOp::Shr:
    if (B.isNegative() || B.uge(Width)) {
      error(E->getOpLoc(),
            "shift by " + llvm::toString(B, 10) + ", and '" + toString(T) +
                "' has " + llvm::Twine(Width) + " bits",
            E->getRange());
      return false;
    }
    if (Op == BinaryOp::Shr)
      return true;
    // "1 << 31" is the sign bit, as in C++20; a bit past it is lost.
    Exact = llvm::APSInt(A.shl(B.getExtValue()), /*isUnsigned=*/false);
    if (Exact.isNonNegative() && Exact.getActiveBits() <= Width)
      return true;
    break;
  default:
    return true;
  }
  bool Fits = T->isSignedInteger()
                  ? Exact.getSignificantBits() <= Width
                  : Exact.isNonNegative() && Exact.getActiveBits() <= Width;
  if (!Fits)
    error(E->getOpLoc(),
          "the value of this, " + llvm::toString(Exact, 10) +
              ", does not fit in '" + toString(T) + "'",
          E->getRange());
  return Fits;
}

void Sema::reportOperands(const BinaryExpr *E, BinaryOp Op, QualType L,
                          QualType R) {
  std::string Spelling = std::string("'") + getSpelling(E->getOp()) + "'";
  std::string Left = "'" + toString(L.withoutConst()) + "'";
  std::string Right = "'" + toString(R.withoutConst()) + "'";
  bool Whole = Op == BinaryOp::Rem || Op == BinaryOp::BitAnd ||
               Op == BinaryOp::BitXor || Op == BinaryOp::BitOr;
  bool Converts = Op != BinaryOp::Shl && Op != BinaryOp::Shr &&
                  Op != BinaryOp::LogicalAnd && Op != BinaryOp::LogicalOr;
  auto Fits = [&](QualType T) {
    return Whole ? T->isInteger() : T->isArithmetic();
  };
  // Both operands are numbers of different types. C++ would convert one of
  // them silently; Kern asks the programmer to choose (spec §4.2).
  bool Mismatch = Converts && Fits(L) && Fits(R) &&
                  L.withoutConst() != R.withoutConst();
  error(E->getOpLoc(),
        Mismatch
            ? "the operands of " + Spelling + " have different types, " + Left +
                  " and " + Right +
                  "; there are no implicit conversions between operands, so "
                  "convert one of them explicitly"
            : "operator " + Spelling + " cannot be applied to " + Left +
                  " and " + Right,
        {E->getLHS()->getRange(), E->getRHS()->getRange()});
}

QualType Sema::checkBinaryOperands(BinaryOp Op, BinaryExpr *E) {
  QualType L = typeOf(E->getLHS()).withoutConst();
  QualType R = typeOf(E->getRHS()).withoutConst();
  auto Invalid = [&] {
    reportOperands(E, Op, L, R);
    return QualType();
  };
  auto Mismatch = Invalid;
  auto IsObjectPointer = [](QualType T) {
    return T->isPointer() && !T->getPointee()->isVoid() &&
           !T->getPointee()->isFunction();
  };
  // "const T*" against "T*", a pointer to a class against one to its base,
  // p == nullptr: both are brought to one type ([expr.type]/4).
  auto ToOnePointerType = [&]() {
    QualType T = compositePointerType(L, R);
    if (!T)
      return false;
    implicitCast(E->getLHS(), T);
    implicitCast(E->getRHS(), T);
    return true;
  };
  // Functions are not in any order: only == and != compare them.
  if (L->isFunctionPointer() || R->isFunctionPointer())
    if (Op != BinaryOp::Equal && Op != BinaryOp::NotEqual)
      return Invalid();

  switch (Op) {
  case BinaryOp::Add:
  case BinaryOp::Sub:
    // Pointer arithmetic, unchecked as in C++ (spec §4.3).
    if (IsObjectPointer(L) && R->isInteger())
      return L;
    if (Op == BinaryOp::Add && L->isInteger() && IsObjectPointer(R))
      return R;
    // "const T*" minus "T*" as well: how far apart two elements are
    // has nothing to do with whether they can be changed.
    if (Op == BinaryOp::Sub && IsObjectPointer(L) && IsObjectPointer(R) &&
        L->getPointee().withoutConst() == R->getPointee().withoutConst())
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

  case BinaryOp::Spaceship:
    // The operands of '<', and the answer says which way they differ.
    // Two floating-point numbers can also be unordered: one is a NaN.
    if (L->isArithmetic() && R->isArithmetic() && L != R)
      return Mismatch();
    if ((L == R && (L->isArithmetic() || L->isChar() || L->isEnum())) ||
        (L->isPointer() && R->isPointer() && ToOnePointerType()))
      return orderingType(E->getOpLoc(), L->isFloating());
    return Invalid();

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
    if (L == R && (L->isChar() || L->isEnum() ||
                   (IsEquality && (L->isBool() || L->isNullPtr()))))
      return Ctx.getBoolType();
    // nullptr is equal to a pointer or not; it is not in any order.
    auto Comparable = [&](QualType T) {
      return T->isPointer() || (IsEquality && T->isNullPtr());
    };
    if (Comparable(L) && Comparable(R) && ToOnePointerType())
      return Ctx.getBoolType();
    return Invalid();
  }

  case BinaryOp::LogicalAnd:
  case BinaryOp::LogicalOr:
    if (!L->isBool() || !R->isBool())
      return Invalid();
    return Ctx.getBoolType();

  default:
    llvm_unreachable("assignment handled elsewhere");
  }
}

bool Sema::usesOperatorFunction(BinaryOp Op, QualType L, QualType R) {
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr)
    return false;
  if ((L && L->isRecord()) || (R && R->isRecord()))
    return true;
  if (!(L && L->isEnum()) && !(R && R->isEnum()))
    return false;
  // An enum has the comparisons with itself and nothing else. The
  // relational ones cannot be written as functions ('<=>' generates
  // them), so those are left to report what is wrong with the operands.
  if (Op >= BinaryOp::Spaceship && Op <= BinaryOp::GreaterEqual)
    return false;
  if ((Op == BinaryOp::Equal || Op == BinaryOp::NotEqual) && L && R &&
      L.withoutConst() == R.withoutConst())
    return false;
  return true;
}

QualType Sema::checkOverloadedBinary(BinaryExpr *E) {
  // "a < b" asks operator<=> and looks at the answer (spec §5.6).
  if (E->getOp() > BinaryOp::Spaceship &&
      E->getOp() <= BinaryOp::GreaterEqual) {
    Expr *Operands[] = {E->getLHS(), E->getRHS()};
    const FunctionDecl *F =
        resolveOperator("<=>", Operands, E->getOpLoc(), E->getRange(), 0, {},
                        getSpelling(E->getOp()));
    if (!F)
      return {};
    setTarget(E, F);
    markUsed(F);
    setType(E, Ctx.getBoolType());
    return typeOf(E);
  }
  // "a != b" means "!(a == b)" (spec §5.6): it calls operator==.
  BinaryOp Op =
      E->getOp() == BinaryOp::NotEqual ? BinaryOp::Equal : E->getOp();
  Expr *Operands[] = {E->getLHS(), E->getRHS()};
  const FunctionDecl *F = resolveOperator(
      getSpelling(Op), Operands,
      E->getOpLoc(), E->getRange());
  if (!F)
    return {};
  setTarget(E, F);
  return setCallResult(E, F);
}

/// Says what stands in the way.
void Sema::reportNotAssignable(const RecordDecl *R, llvm::SMLoc Loc,
                               llvm::SMRange Range) {
  std::string Why;
  if (const FieldDecl *F = findConstField(R)) {
    Why = "its " + describeField(F) +
          (F->getType()->isReference()
               ? " is a reference, which cannot be bound again (a pointer "
                 "can be changed)"
               : " is const");
  } else if (R->hasUserSpecialMember()) {
    Why = "'" + R->getName().str() +
          "' declares a destructor or a copy or move operation, and then "
          "gets only the ones it declares (spec §5.4); it declares no "
          "assignment operator";
  } else if (R->isUnion()) {
    for (const FieldDecl *F : R->getFields())
      if (RecordDecl::classOf(F) &&
          !RecordDecl::classOf(F)->hasTrivialCopy()) {
        Why = "'" + R->getName().str() + "' is a union and its member '" +
              F->getName().str() + "' cannot be assigned as bytes; a "
              "union with such a member has only the operations it "
              "declares";
        break;
      }
  } else {
    for (const FieldDecl *F : R->getFields()) {
      if (!RecordDecl::classOf(F))
        continue;
      const FunctionDecl *Op =
          RecordDecl::classOf(F)->getCopyAssignment();
      if (Op && isAccessibleFromOwner(F, Op))
        continue;
      Why = Op ? "the assignment operator of its " + describeField(F) +
                     " is " + getSpelling(Op->getAccess())
               : "its " + describeField(F) + " cannot be assigned to";
      break;
    }
  }
  error(Loc, "cannot assign to an object of type '" + toString(R->getType()) +
                 "' because " + Why,
        Range);
}

QualType Sema::checkClassAssignment(BinaryExpr *E) {
  Expr *LHS = E->getLHS(), *RHS = E->getRHS();
  QualType L = typeOf(LHS).withoutConst();
  const RecordDecl *R = L->getRecordDecl();
  Expr *Operands[] = {LHS, RHS};

  // "a += b" is whatever the class defines "operator+=" to be. It is not
  // derived from "operator+".
  if (E->getOp() != BinaryOp::Assign) {
    // The type of b says where non-member candidates are.
    if (!isIntegerLiteralForm(RHS) && !checkExpr(RHS))
      return {};
    const FunctionDecl *F =
        resolveOperator(getSpelling(E->getOp()), Operands,
                        E->getOpLoc(), E->getRange());
    if (!F)
      return {};
    setTarget(E, F);
    return setCallResult(E, F);
  }

  // A temporary object can be assigned to, as in C++: its operator= is a
  // member function like any other ("proxy(v, i) = x"). A class keeps
  // that out with "operator=(...) &".
  if (isLValue(LHS) &&
      !requireModifiableLValue(LHS, E->getOpLoc(), "assign to")) {
    checkExpr(RHS, L);
    return {};
  }
  if (!checkSettled(R, E->getOpLoc(), E->getRange()))
    return {};
  llvm::SmallVector<FunctionDecl *, 4> Declared;
  collectMethods(R, "operator=", Declared);
  // The assignment operators the compiler declared (spec §5.4) are not
  // among the member functions.
  llvm::SmallVector<FunctionDecl *, 2> Implicit;
  for (FunctionDecl *F : {R->getCopyAssignment(), R->getMoveAssignment()})
    if (F && F->isImplicit())
      Implicit.push_back(F);

  if (Declared.empty() && Implicit.empty()) {
    reportNotAssignable(R, E->getOpLoc(), LHS->getRange());
    checkExpr(RHS, L);
    return {};
  }

  // A class that is copied bit by bit and declares no operator= of its
  // own: assignment stores the new value, as for a number.
  if (Declared.empty() && R->hasTrivialCopy()) {
    if (!checkExpr(RHS, L))
      return {};
    Expr *Value = convertTo(RHS, L, ConversionSite::Assignment);
    if (!Value)
      return {};
    setType(E, L, /*IsLValue=*/true);
    return L;
  }

  const FunctionDecl *F =
      resolveOperator("=", Operands, E->getOpLoc(), E->getRange(),
                      /*MarkerParams=*/0, Implicit);
  if (!F)
    return {};
  // "shape = circle" through Shape's copy assignment would take only the
  // Shape part of the circle.
  if (F->getParent() == R && F->getParams().size() == 1 &&
      F->getParams()[0]->getType()->isReference() &&
      F->getParams()[0]->getType()->getReferent().getType() == L.getType() &&
      isSlicing(typeOf(RHS), L)) {
    error(RHS->getLoc(),
          "assigning a '" + toString(typeOf(RHS).withoutConst()) +
              "' to a '" + toString(L) + "' would copy only the '" +
              toString(L) + "' part of it; write '" + toString(L) +
              "{...}' if that is what is meant",
          RHS->getRange());
    return {};
  }
  setTarget(E, F);
  return setCallResult(E, F);
}

QualType Sema::checkAssignment(BinaryExpr *E) {
  QualType Full = checkExpr(E->getLHS());
  if (Full && Full->isRecord())
    return checkClassAssignment(E);
  // The right side is checked even if the left side is broken, to report
  // its errors too.
  QualType L = Full.withoutConst();
  // "flags |= f": an enum has no operators of its own, so this calls an
  // operator function. An integer literal on the right takes the type of
  // the parameter it is passed to.
  bool IsCompound = E->getOp() != BinaryOp::Assign;
  bool ToEnum = IsCompound && Full && Full->isEnum();
  QualType R = ToEnum && isIntegerLiteralForm(E->getRHS())
                   ? L
                   : checkExpr(E->getRHS(), ToEnum ? QualType() : L);
  if (!Full || !R)
    return {};
  if (ToEnum || (IsCompound && (R->isRecord() || R->isEnum()))) {
    Expr *Operands[] = {E->getLHS(), E->getRHS()};
    const FunctionDecl *F =
        resolveOperator(getSpelling(E->getOp()), Operands, E->getOpLoc(),
                        E->getRange());
    if (!F)
      return {};
    setTarget(E, F);
    return setCallResult(E, F);
  }
  if (!requireModifiableLValue(E->getLHS(), E->getOpLoc(), "assign to"))
    return {};
  if (E->getOp() == BinaryOp::Assign) {
    Expr *RHS = convertTo(E->getRHS(), L, ConversionSite::Assignment);
    if (!RHS)
      return {};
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
  setType(E, L, /*IsLValue=*/true);
  return L;
}

QualType Sema::checkConditional(ConditionalExpr *E, QualType Hint) {
  checkCondition(E->getCond());
  Expr *Then = E->getThen(), *Else = E->getElse();
  checkOperandPair(Then, Else, Hint);
  QualType T = typeOf(Then), F = typeOf(Else);
  if (!T || !F || !typeOf(E->getCond()))
    return {};

  // When both branches name an object, the result is whichever object was
  // chosen, as in C++: "return a < b ? b : a;" in a function returning
  // "const T&" refers to a or b, not to a copy.
  auto Names = [&](QualType Ty, bool AsLValue) {
    setType(E, Ty, AsLValue);
    if (!AsLValue)
      setXValue(E);
    noteNotRead(Then);
    noteNotRead(Else);
    return Ty;
  };
  // Otherwise it is a new value. An object is made from the chosen branch
  // right where the result is wanted.
  auto Makes = [&](QualType Ty) {
    if (Ty->isRecord() &&
        (!requireCopyOrMove(Ty, Then, ConversionSite::Initialization) ||
         !requireCopyOrMove(Ty, Else, ConversionSite::Initialization)))
      return QualType();
    setType(E, Ty);
    return Ty;
  };
  auto Mismatch = [&](const llvm::Twine &Why = "") {
    error(E->getLoc(),
          "the two branches of '?:' have different types, '" +
              toString(T.withoutConst()) + "' and '" +
              toString(F.withoutConst()) + "'" + Why,
          {Then->getRange(), Else->getRange()});
    return QualType();
  };

  if (T.getType() == F.getType()) {
    // One 'const' is enough for the result.
    QualType Either = T.isConst() ? T : F;
    if (isLValue(Then) && isLValue(Else))
      return Names(Either, /*AsLValue=*/true);
    if (isXValue(Then) && isXValue(Else))
      return Names(Either, /*AsLValue=*/false);
    return Makes(T->isRecord() ? Either : T.withoutConst());
  }

  // Two numbers of different types are a mismatch, exactly as for a binary
  // operator. Pointers are brought to a common type: "c ? p : nullptr".
  auto IsPointerLike = [](QualType Ty) {
    return Ty->isPointer() || Ty->isNullPtr();
  };
  if (IsPointerLike(T) && IsPointerLike(F)) {
    QualType Common = compositePointerType(T, F);
    if (!Common)
      return Mismatch();
    implicitCast(Then, Common);
    implicitCast(Else, Common);
    return Makes(Common);
  }
  if (T->isVoid() || F->isVoid() || (!T->isRecord() && !F->isRecord()))
    return Mismatch();

  // One of them is an object of a class: one branch may become what the
  // other is ([expr.cond]/4). Best is a reference to the other's type,
  // bound to the object itself: "c ? circle : shape" names a Shape.
  struct Attempt {
    ImplicitConversion C;
    QualType Target;
    bool Slices = false;
  };
  auto Try = [&](const Expr *From, const Expr *To) {
    Attempt A;
    QualType FromTy = typeOf(From), ToTy = typeOf(To);
    if (isGLValue(To)) {
      A.Target = Ctx.getReferenceType(ToTy, isXValue(To));
      A.C = findConversion(From, A.Target, /*User=*/false);
      if (A.C.Kind == ImplicitConversion::Bind)
        return A;
    }
    A.Target = ToTy;
    A.C = {};
    A.Slices = isSlicing(FromTy, ToTy);
    if (!A.Slices)
      A.C = findConversion(From, ToTy.withoutConst());
    return A;
  };
  Attempt ThenToElse = Try(Then, Else), ElseToThen = Try(Else, Then);
  // "c ? name : "none"": a string literal becomes what it is used for, as
  // a number does. The other branch does not become a string_view.
  if (ThenToElse.C && ElseToThen.C) {
    if (isa<StringLiteral>(ignoreParens(Else)))
      ThenToElse.C = {};
    else if (isa<StringLiteral>(ignoreParens(Then)))
      ElseToThen.C = {};
  }
  if (ThenToElse.C && ElseToThen.C)
    return Mismatch("; each converts to the other, so write the one that is "
                    "meant");
  if (!ThenToElse.C && !ElseToThen.C) {
    // A Circle and a Shape that is a temporary, or a const Circle and a
    // Shape that is not const: nothing they could both name.
    if (ThenToElse.Slices || ElseToThen.Slices)
      return Mismatch("; the result would be a copy of only the base class "
                      "part of one of them");
    return Mismatch();
  }
  bool ThenConverts = bool(ThenToElse.C);
  const Attempt &A = ThenConverts ? ThenToElse : ElseToThen;
  Expr *From = ThenConverts ? Then : Else;
  if (!convertTo(From, A.Target, ConversionSite::Initialization))
    return {};
  if (A.Target->isReference())
    return Names(A.Target->getReferent(), isLValue(ThenConverts ? Else : Then));
  return Makes(A.Target->isRecord() ? A.Target : A.Target.withoutConst());
}

void Sema::forgetLiteralType(Expr *E) {
  if (!isIntegerLiteralForm(E))
    return;
  setType(E, QualType());
  if (auto *P = dyn_cast<ParenExpr>(E))
    forgetLiteralType(P->getInner());
  else if (auto *U = dyn_cast<UnaryExpr>(E))
    forgetLiteralType(U->getOperand());
  else if (auto *B = dyn_cast<BinaryExpr>(E)) {
    forgetLiteralType(B->getLHS());
    forgetLiteralType(B->getRHS());
  }
}

QualType Sema::checkCall(CallExpr *E) {
  Body->dropObjectArg(E);
  if (!expandArgs(E, E->getArgs())) {
    for (Expr *Arg : argsOf(E))
      checkExpr(Arg);
    return {};
  }
  // The callee is a name, "f(x)", or a member access, "o.f(x)" / "p->f(x)".
  // Either way the name may stand for several overloaded functions.
  Expr *CalleeExpr = ignoreParens(E->getCallee());
  llvm::SmallVector<FunctionDecl *, 4> Candidates;
  const RecordDecl *MemberOf = nullptr; // for "o.f(x)": the class of o
  // For a protected member: the class of the object it is used on.
  const RecordDecl *NamingClass = nullptr;
  bool Found = false;
  CallSite Site;
  Site.Loc = E->getLoc();
  Site.DefaultsAt = E->getSiteLoc(/*CallsObject=*/false);
  Site.Range = E->getRange();

  // "o(x)" where o is an object of class type calls its operator(). The
  // callee is then an expression like any other, evaluated before the
  // arguments.
  bool CallsObject = false;
  // "fp(x)": a call through a function pointer.
  QualType Indirect;
  // The object where a candidate takes it as a parameter, "f(this S&)":
  // the expression that is written, or what "p->" or 'this' point to.
  auto PointedTo = [&](QualType T) -> Expr * {
    auto *Object = Ctx.create<ObjectArgExpr>(CalleeExpr, Site.ObjectRange);
    setType(Object, T, /*IsLValue=*/true);
    return Object;
  };
  auto OnThis = [&]() -> Expr * { return PointedTo(implicitObjectType()); };
  auto CallObject = [&](QualType Object) {
    if (!Object)
      return;
    if (Object->isFunctionPointer()) {
      Indirect = Object.withoutConst();
      return;
    }
    if (!Object->isRecord()) {
      // Something with a name is said by its name.
      if (auto *Ref = dyn_cast<DeclRefExpr>(CalleeExpr))
        error(Ref->getLoc(), "'" + Ref->getName() + "' is not a function",
              Ref->getRange());
      else if (auto *Member = dyn_cast<MemberExpr>(CalleeExpr))
        error(Member->getNameLoc(), "'" + Member->getName() +
                                        "' is a data member, not a function");
      else
        error(CalleeExpr->getLoc(),
              "a value of type '" + toString(Object.withoutConst()) +
                  "' cannot be called",
              CalleeExpr->getRange());
      return;
    }
    NamingClass = Object->getRecordDecl();
    const RecordDecl *R = memberScope(Object->getRecordDecl(), "operator()");
    if (!hasMemberFunction(R, "operator()")) {
      error(CalleeExpr->getLoc(),
            "an object of type '" + toString(Object.withoutConst()) +
                "' cannot be called: '" + R->getName() +
                "' has no 'operator()'",
            CalleeExpr->getRange());
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return;
    }
    Site.Name = "'operator()'";
    Site.NameLoc = CalleeExpr->getLoc();
    Site.ObjectRange = CalleeExpr->getRange();
    if (!collectMemberCandidates(
            R, "operator()",
            TemplateCall({}, CalleeExpr->getLoc(), CalleeExpr->getRange(), E,
                         argsOf(E)),
            /*HasTemplateArgs=*/false, Candidates, Site,
            [&] { return CalleeExpr; }))
      return;
    MemberOf = R;
    Site.HasObject = CallsObject = true;
    Site.DefaultsAt = E->getSiteLoc(/*CallsObject=*/true);
    Site.ObjectIsConst = Object.isConst();
    Site.ObjectIsRValue = !isLValue(CalleeExpr);
    Found = true;
  };

  auto *Qualified = dyn_cast<DeclRefExpr>(CalleeExpr);
  if (Qualified && !Qualified->getQualifier().empty()) {
    // "geom::area(s)": a function of another module.
    Site.Name = ("'" + Qualified->getQualifier() + "::" +
                 Qualified->getName() + "'")
                    .str();
    Site.NameLoc = Qualified->getLoc();
    Site.ObjectRange = Qualified->getRange();
    const ModuleDecl *Mod;
    if (findModule(Qualified->getQualifier(), Qualified->getRange(), Mod)) {
      noteName(Mod, Qualified->getName());
      if (llvm::isa_and_present<VarDecl>(
              Mod->Names.lookup(Qualified->getName())) ||
          isVariableTemplate(Mod->Names.lookup(Qualified->getName()))) {
        // "ops::table(x)": a constant of the module that is a pointer to
        // a function or an object with an operator().
        CallObject(checkExpr(CalleeExpr));
      } else if (!Mod->FunctionTemplates.count(Qualified->getName())) {
        Found = lookupModuleFunctions(Mod, Qualified->getName(),
                                      Qualified->getRange(), Candidates);
      } else {
        if (!collectCallCandidates(Mod, Qualified, E, Candidates, Site))
          return {};
        Found = true;
      }
    }
  } else if (auto *Callee = dyn_cast<DeclRefExpr>(CalleeExpr)) {
    Site.Name = "'" + Callee->getName().str() + "'";
    Site.NameLoc = Callee->getLoc();
    Site.ObjectRange = Callee->getRange();
    if (isOwnInitializerUse(Callee->getName(), Callee->getRange()))
      return {};
    Decl *D = lookup(Callee->getName());
    if (D && !isMemberNameUnambiguous(D, Callee->getName(), Callee->getLoc()))
      return {};
    auto *F = llvm::dyn_cast_if_present<FunctionDecl>(D);
    auto *Template = llvm::dyn_cast_if_present<TemplateDecl>(D);
    // The friend function templates defined in the classes of the
    // arguments (collectHiddenFriends).
    llvm::SmallVector<TemplateDecl *, 2> FriendTemplates;
    // A member function by its bare name. Without 'this' of its class -
    // in a static member function, in a class declared inside that one,
    // or in a lambda that did not capture 'this' - only the static ones
    // can be called; with it, all of them.
    const RecordDecl *Owner =
        F && !F->isInClosure() ? F->getParent()
        : Template             ? Template->getOuterClass()
                               : nullptr;
    auto HasStatic = [&] {
      for (const FunctionDecl *M : Owner->getMethods())
        if (M->getName() == Callee->getName() && M->isStatic())
          return true;
      for (const TemplateDecl *T : Owner->getMemberTemplates())
        if (T->getName() == Callee->getName() &&
            cast<FunctionDecl>(T->getPattern())->isStatic())
          return true;
      return false;
    };
    if (isVariableTemplate(D)) {
      // "twice<int32_t>(21)": a variable made from a template, called.
      CallObject(checkExpr(CalleeExpr));
    } else if (Owner && !hasThisOf(Owner) &&
        (inStaticMember() || !implicitObjectClass() ||
         !implicitObjectClass()->derivesFrom(Owner) || HasStatic())) {
      Site.NoObject = true;
      const RecordDecl *Here = implicitObjectClass();
      Site.NoObjectWhy =
          inStaticMember() ? noThisFunction().str() + " has none"
          : Here != Owner && Here
              ? "'" + Here->getName().str() + "' is not a '" +
                    Owner->getName().str() + "' and has no 'this' of one"
              : "the lambda does not capture 'this'";
      if (!collectMemberCandidates(Owner, Callee->getName(),
                                   {Callee, E, argsOf(E)},
                                   Callee->hasTemplateArgs(), Candidates,
                                   Site))
        return {};
      MemberOf = Owner;
      Found = true;
    } else if ((F && F->getParent() && !F->isInClosure()) ||
               (Template && Template->getOuterClass())) {
      // A member function called by its bare name is called on *this,
      // which a const member function only has as a const object.
      if (!requireCapturedThis(Callee->getLoc(), Callee->getRange(),
                               "'" + Callee->getName() +
                                   "' is a member function, called on "
                                   "'this'"))
        return {};
      if (!collectMemberCandidates(implicitObjectClass(), Callee->getName(),
                                   {Callee, E, argsOf(E)},
                                   Callee->hasTemplateArgs(), Candidates, Site,
                                   OnThis))
        return {};
      Site.HasObject = Site.ImplicitThis = true;
      Site.ObjectIsConst = implicitObjectType().isConst();
      Found = true;
    } else if (Template && isa<FunctionDecl>(Template->getPattern())) {
      // The functions and the function templates of the name together,
      // with the friends defined in the classes of the arguments.
      collectHiddenFriends(Callee->getName(), argsOf(E), Candidates,
                           &FriendTemplates, Callee->hasTemplateArgs());
      if (!collectCallCandidates(CurModule, Callee, E, Candidates, Site,
                                 FriendTemplates))
        return {};
      Found = true;
    } else if (!D &&
               (collectHiddenFriends(Callee->getName(), argsOf(E), Candidates,
                                     &FriendTemplates,
                                     Callee->hasTemplateArgs()),
                !Candidates.empty() || !FriendTemplates.empty())) {
      // A friend function defined in the class of an argument, which only
      // a call with such an argument finds, as in C++.
      if (!FriendTemplates.empty()) {
        llvm::SmallVector<FunctionDecl *, 2> Friends(Candidates.begin(),
                                                     Candidates.end());
        Candidates.clear();
        if (!chooseCallCandidates(FriendTemplates, Friends,
                                  {Callee, E, argsOf(E)}, Candidates, Site))
          return {};
      }
      Found = true;
    } else if (!D) {
      // What is wrong with the signature of a function is reported there.
      if (!FunctionsByName.count(Callee->getName())) {
        if (Trap && !Trap->Errors)
          Trap->Undeclared = true;
        if (Lexer::isRemovedKeyword(Callee->getName()))
          return {}; // "noexcept(x)", which the lexer reported
        error(Callee->getLoc(),
              "use of undeclared name '" + Callee->getName() + "'",
              Callee->getRange());
        noteOuterMember(Callee->getName());
      }
    } else if (isa<VarDecl>(D) || isa<ParamDecl>(D) || isa<FieldDecl>(D)) {
      CallObject(checkExpr(CalleeExpr));
    } else if (!F) {
      error(Callee->getLoc(), "'" + Callee->getName() + "' is not a function",
            Callee->getRange());
    } else {
      noteName(CurModule, Callee->getName());
      askFunctions(CurModule, Callee->getName());
      Candidates = CurModule->Functions.lookup(Callee->getName());
      if (!Callee->hasTemplateArgs())
        collectHiddenFriends(Callee->getName(), argsOf(E), Candidates,
                             &FriendTemplates);
      if (!FriendTemplates.empty()) {
        llvm::SmallVector<FunctionDecl *, 4> Functions(Candidates.begin(),
                                                       Candidates.end());
        Candidates.clear();
        if (!chooseCallCandidates(FriendTemplates, Functions,
                                  {Callee, E, argsOf(E)}, Candidates, Site))
          return {};
      }
      Found = true;
    }
  } else if (auto *Callee = dyn_cast<MemberExpr>(CalleeExpr)) {
    Site.Name = "'" + Callee->getName().str() + "'";
    Site.NameLoc = Callee->getNameLoc();
    Site.ObjectRange = Callee->getBase()->getRange();
    QualType Object;
    bool ObjectIsLValue;
    if (const RecordDecl *R =
            checkMemberObject(Callee, Object, ObjectIsLValue)) {
      // The function may be a member of a base.
      NamingClass = R;
      R = qualifiedMemberScope(Callee, R);
      if (!R)
        return {};
      bool IsFunction = hasMemberFunction(R, Callee->getName());
      if (!IsFunction && R->findField(Callee->getName()) &&
          !Callee->hasTemplateArgs()) {
        // "o.fn(x)" where fn is a data member: the member is called.
        CallObject(checkExpr(CalleeExpr));
      } else if (!IsFunction) {
        error(Callee->getNameLoc(),
              "'" + R->getName() + "' has no member function '" +
                  Callee->getName() + "'");
        note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      } else if (!collectMemberCandidates(
                     R, Callee->getName(),
                     TemplateCall(Callee->getTemplateArgs(),
                                  Callee->getNameLoc(), Callee->getNameRange(),
                                  E, argsOf(E)),
                     Callee->hasTemplateArgs(), Candidates, Site, [&] {
                       return Callee->isArrow() ? PointedTo(Object)
                                                : Callee->getBase();
                     })) {
        return {};
      } else {
        MemberOf = R;
        Site.HasObject = true;
        Site.ObjectIsConst = Object.isConst();
        Site.ObjectIsRValue = !ObjectIsLValue;
        Found = true;
      }
    }
  } else if (auto *Qualified = dyn_cast<EnumeratorExpr>(CalleeExpr);
             Qualified && namesMemberFunction(Qualified)) {
    // "Shape::make(x)": a member function named through its class. On
    // 'this' if the code has one of that class, as in C++.
    QualType Class = resolveType(Qualified->getTypeRepr()).withoutConst();
    const RecordDecl *R = Class->getRecordDecl();
    Site.Name = "'" + toString(Class) + "::" + Qualified->getName().str() + "'";
    Site.NameLoc = Qualified->getNameLoc();
    Site.ObjectRange = Qualified->getRange();
    if (!collectMemberCandidates(
            R, Qualified->getName(),
            TemplateCall(Qualified->getTemplateArgs(), Qualified->getNameLoc(),
                         Qualified->getRange(), E, argsOf(E)),
            Qualified->hasTemplateArgs(), Candidates, Site,
            hasThisOf(R) ? llvm::function_ref<Expr *()>(OnThis)
                         : llvm::function_ref<Expr *()>()))
      return {};
    if (hasThisOf(R)) {
      Site.HasObject = Site.ImplicitThis = true;
      Site.ObjectIsConst = implicitObjectType().isConst();
    } else {
      Site.NoObject = true;
      Site.NoObjectWhy = "the code here has no 'this' of '" +
                         R->getName().str() + "'";
    }
    MemberOf = R;
    Found = true;
  } else {
    CallObject(checkExpr(CalleeExpr));
  }

  if (Indirect)
    return checkIndirectCall(E, Indirect);
  // Without a usable callee the arguments are still checked on their own.
  if (!Found) {
    for (Expr *Arg : argsOf(E))
      checkExpr(Arg);
    return {};
  }
  Site.NoMatch = "no overload of " + Site.Name + " accepts these arguments";
  Site.Ambiguous = "this call to " + Site.Name +
                   " is ambiguous: more than one overload fits equally well";
  llvm::SmallVector<Expr *, 8> WithObject;
  if (Site.Object) {
    WithObject.push_back(Site.Object);
    WithObject.append(argsOf(E).begin(), argsOf(E).end());
  }
  FunctionDecl *F = resolveOverload(
      Candidates, Site.Object ? llvm::ArrayRef<Expr *>(WithObject) : argsOf(E),
      Site);
  if (!F)
    return {};
  // From here on the object is one of the arguments of the call.
  if (F->isExplicitObject())
    Body->setArgsWithObject(E, Ctx.copyArray<Expr *>(WithObject));
  // Access is checked for the function that was chosen, as in C++, in
  // the class that declares it: a base's, for one inherited.
  const RecordDecl *Declaring =
      F->getParent() && !F->isInClosure() && !F->isFriend() ? F->getParent()
                                                             : MemberOf;
  // Through "using Base::f;" the name has the access of that declaration.
  MemberAccess Named = accessViaUsing(NamingClass, F, Declaring);
  Declaring = Named.Class;
  if (CallsObject) {
    if (!checkMemberAccess(Declaring, F, Named.Access, CalleeExpr->getLoc(),
                           NamingClass, Named.Via))
      return {};
  } else if (Declaring) {
    llvm::SMLoc NameLoc = Site.NameLoc;
    if (!checkMemberAccess(Declaring, F, Named.Access, NameLoc, NamingClass,
                           Named.Via))
      return {};
    setTarget(CalleeExpr, F);
  } else {
    setTarget(CalleeExpr, F);
  }

  // What is left are the arguments matching the "..." of a C function.
  if (!checkVariadicArgs(argsOf(E).drop_front(
          std::min(F->getParams().size(), argsOf(E).size()))))
    return {};

  setTarget(E, F);
  return setCallResult(E, F);
}

bool Sema::checkVariadicArgs(llvm::ArrayRef<Expr *> Extra) {
  bool Valid = true;
  for (Expr *Arg : Extra) {
    Expr *Converted = nullptr;
    QualType Ty = typeOf(Arg) ? typeOf(Arg) : checkExpr(Arg);
    if ((Ty = Ty.withoutConst())) {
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
      } else if (Ty->isEnum()) {
        // No type on the other side says what it is to be read as.
        error(Arg->getLoc(),
              "a value of the enum '" + toString(Ty) + "' cannot be passed "
              "to a C variadic function; convert it, as in 'int32_t(...)'",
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

    if (!Converted)
      Valid = false;
  }
  return Valid;
}

bool Sema::namesMemberFunction(EnumeratorExpr *E) {
  // Quietly: if the type is wrong, checking the expression says so.
  QualType T;
  {
    DiagTrap Quiet;
    llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
    T = resolveType(E->getTypeRepr());
  }
  if (!T || !T->isRecord())
    return false;
  const RecordDecl *R = memberScope(T->getRecordDecl(), E->getName());
  return hasMemberFunction(R, E->getName());
}

QualType Sema::checkIndirectCall(CallExpr *E, QualType Callee) {
  const auto *Fn = cast<FunctionType>(Callee->getPointee().getType());
  llvm::ArrayRef<Expr *> Args = argsOf(E);
  size_t NumParams = Fn->getParams().size();
  if (Args.size() < NumParams ||
      (Args.size() > NumParams && !Fn->isVariadic())) {
    error(E->getLoc(),
          "a function of type '" + toString(QualType(Fn)) + "' takes " +
              (Fn->isVariadic() ? "at least " : "") + llvm::Twine(NumParams) +
              (NumParams == 1 ? " argument" : " arguments") + ", but " +
              llvm::Twine(Args.size()) + (Args.size() == 1 ? " was" : " were") +
              " given",
          E->getRange());
    for (Expr *Arg : Args)
      checkExpr(Arg);
    return {};
  }
  bool Valid = true;
  for (size_t I = 0; I != NumParams; ++I) {
    QualType ParamTy = Fn->getParams()[I];
    Expr *Arg = Args[I];
    Valid &= checkExpr(Arg, ParamTy) &&
             convertTo(Arg, ParamTy, ConversionSite::Argument);
  }
  Valid &= checkVariadicArgs(Args.drop_front(NumParams));
  if (!Valid)
    return {};
  // As for a call by name (setCallResult).
  QualType Ret = Fn->getReturnType();
  if (Ret->isReference()) {
    setType(E, Ret->getReferent(), /*IsLValue=*/!Ret->isRValueReference());
    if (Ret->isRValueReference())
      setXValue(E);
  } else {
    setType(E, Ret.withoutConst());
  }
  return typeOf(E);
}

QualType Sema::checkSubscript(SubscriptExpr *E) {
  QualType Object = checkExpr(E->getBase());
  bool Expanded = expandArgs(E, E->getArgs());
  llvm::ArrayRef<Expr *> Args = argsOf(E);
  if (!Object || !Expanded) {
    for (Expr *Arg : Args)
      checkExpr(Arg);
    return {};
  }
  // "o[i]" on an object of class type calls its operator[].
  if (Object->isRecord()) {
    llvm::SmallVector<Expr *, 4> Operands = {E->getBase()};
    Operands.append(Args.begin(), Args.end());
    const FunctionDecl *F = resolveOperator(
        "[]", Operands,
        E->getLBracketLoc(), E->getRange());
    if (!F)
      return {};
    setTarget(E, F);
    return setCallResult(E, F);
  }
  QualType Base = Object.withoutConst();
  bool Valid = true;
  for (Expr *Arg : Args)
    Valid &= !checkExpr(Arg).isNull();
  if (!Valid)
    return {};

  // Only pointers can be indexed so far, and that is unchecked (spec §4.3).
  if (!Base->isPointer() || Base->getPointee()->isVoid() ||
      Base->getPointee()->isFunction()) {
    error(E->getBase()->getLoc(),
          "cannot index a value of type '" + toString(Base) + "'",
          E->getBase()->getRange());
    return {};
  }
  if (Args.size() != 1) {
    error(E->getLBracketLoc(),
          "a pointer takes one index, but " + llvm::Twine(Args.size()) +
              " were given; only a class with such an 'operator[]' takes "
              "another number",
          E->getRange());
    return {};
  }
  QualType Index = typeOf(Args[0]).withoutConst();
  if (!Index->isInteger()) {
    error(Args[0]->getLoc(),
          "an index must be an integer, not '" + toString(Index) + "'",
          Args[0]->getRange());
    return {};
  }
  setType(E, Base->getPointee(), /*IsLValue=*/true);
  return typeOf(E);
}

QualType Sema::checkReferenceCast(CastExpr *E, QualType To) {
  QualType Referent = To->getReferent();
  Expr *Operand = E->getOperand();
  QualType From = checkExpr(Operand, getRepresentation(Referent));
  if (!From)
    return {};
  CastKind Kind = E->getCastKind();
  bool IsStatic = Kind == CastKind::Static;
  bool SameType = From.getType() == Referent.getType();
  bool BothRecords = From->isRecord() && Referent->isRecord();
  bool Up = BothRecords && !SameType &&
            From->getRecordDecl()->derivesFrom(Referent->getRecordDecl());
  bool Down = BothRecords && !SameType &&
              Referent->getRecordDecl()->derivesFrom(From->getRecordDecl());
  bool DropsConst = From.isConst() && !Referent.isConst();
  // What the reference may name: "T&" an lvalue, "T&&" an xvalue too.
  bool Exists = isLValue(Operand) ||
                (To->isRValueReference() && isXValue(Operand));
  bool Ok = false;
  switch (Kind) {
  case CastKind::Static:
    // "static_cast<Circle&>(shape)", "static_cast<Shape&>(circle)": the
    // same object, seen as another class of its chain. The address changes
    // for a base other than the first (spec §5.7).
    Ok = Exists && !DropsConst && (SameType || Up || Down);
    if (!Ok && !DropsConst && !isLValue(Operand) &&
        (To->isRValueReference() || Referent.isConst()))
      // A temporary, which the reference is bound to as a variable of that
      // type would be. It is not cast to a class derived from its own.
      Ok = SameType || Up;
    // "static_cast<const double&>(f)": likewise, to the converted value.
    if (!Ok && !SameType && !BothRecords &&
        (To->isRValueReference() || Referent.isConst()) &&
        isImplicitlyConvertible(From.withoutConst(),
                                Referent.withoutConst())) {
      Operand = convertTo(Operand, Referent.withoutConst(),
                          ConversionSite::Initialization);
      Ok = Operand != nullptr;
    }
    break;
  case CastKind::Const:
    // The same object; what changes is the 'const' ([expr.const.cast]/4).
    // A temporary is one for the cast only if it is of a class.
    Ok = isSimilar(From, Referent) &&
         (Exists || (To->isRValueReference() && From->isRecord()));
    break;
  case CastKind::Reinterpret:
    // "*reinterpret_cast<T*>(&x)" ([expr.reinterpret.cast]/11).
    Ok = Exists && !DropsConst && !castsAwayConst(From, Referent);
    break;
  case CastKind::Dynamic:
  case CastKind::Functional:
    break;
  case CastKind::CStyle:
    llvm_unreachable("handled by checkCast");
  }
  if (!Ok) {
    std::string Msg = "cannot convert '" + toString(From) + "' to '" +
                      toString(To) + "' with " +
                      (Kind == CastKind::Functional
                           ? std::string("a function-style cast")
                           : std::string(getCastKindName(Kind)));
    if (Kind == CastKind::Dynamic)
      Msg += ": Kern has no RTTI, and dynamic_cast only gives a 'void*' "
             "(spec §5.7)";
    else if (DropsConst && Kind != CastKind::Const &&
             (SameType || Up || Down || Kind == CastKind::Reinterpret))
      Msg += "; removing 'const' takes a const_cast";
    else if (!Exists && !To->isRValueReference())
      Msg += ": the operand is a temporary value, and '" + toString(To) +
             "' names an object that lives on";
    else if (Kind == CastKind::Const)
      Msg += ", which only adds or removes 'const'";
    else if (IsStatic)
      Msg += ": it goes between a class and one derived from it, or to the "
             "same type";
    error(E->getLoc(), Msg, E->getOperand()->getRange());
    return {};
  }
  if (IsStatic && BothRecords &&
      !checkClassCast(From->getRecordDecl(), Referent->getRecordDecl(), E))
    return {};
  setType(E, Referent, /*IsLValue=*/!To->isRValueReference());
  if (To->isRValueReference())
    setXValue(E);
  return Referent;
}

bool Sema::checkClassCast(const RecordDecl *From, const RecordDecl *To,
                          const CastExpr *E) {
  if (From == To)
    return true;
  if (From->derivesFrom(To))
    return checkUnambiguousBase(From, To, E->getLoc());
  if (!To->derivesFrom(From))
    return true;
  if (!checkUnambiguousBase(To, From, E->getLoc()))
    return false;
  // Where a virtual base is in the object depends on the class of the
  // whole object, which a cast does not know (no RTTI), as in C++.
  if (To->isVirtualPath(From)) {
    error(E->getLoc(),
          "cannot cast from '" + From->getName() + "' down to '" +
              To->getName() + "': '" + From->getName() + "' is a virtual "
              "base of it, or in one, and where a virtual base is in an "
              "object depends on the class of the whole object (spec §5.7)",
          E->getRange());
    return false;
  }
  return true;
}

QualType Sema::checkCast(CastExpr *E) {
  QualType To = resolveType(E->getTypeRepr()).withoutConst();
  // "(T)x" is an error already. What it would convert is not another one.
  if (E->getCastKind() == CastKind::CStyle) {
    QualType Hint = To ? To.getNonReferenceType().withoutConst() : QualType();
    if (!checkExpr(E->getOperand(), getRepresentation(Hint)) || !To)
      return {};
    setType(E, To.getNonReferenceType(), /*IsLValue=*/To->isReference());
    return typeOf(E);
  }
  if (To && To->isReference())
    return checkReferenceCast(E, To);
  // "static_cast<S>(x)" creates an S as "S(x)" does ([expr.static.cast]/4):
  // that is what is checked, and what the cast hands on.
  if (To && To->isRecord() && E->getCastKind() == CastKind::Static) {
    Expr *Operand = E->getOperand();
    auto *List = Ctx.create<InitListExpr>(
        E->getTypeRepr(), Ctx.copyArray<Expr *>(Operand), E->getRange());
    List->setParenthesized();
    Expr *Made[] = {List};
    Body->setExpansion(E, Ctx.copyArray<Expr *>(Made));
    if (!checkExpr(List))
      return {};
    setType(E, To);
    return To;
  }
  // A literal operand takes the target type directly, so uint8_t(300) is
  // reported as a literal that does not fit.
  QualType From =
      checkExpr(E->getOperand(), getRepresentation(To)).withoutConst();
  if (!To || !From)
    return {};

  bool BothPointers = From->isPointer() && To->isPointer();
  bool DropsConst = BothPointers && castsAwayConst(From, To);
  bool Ok = false;

  switch (E->getCastKind()) {
  case CastKind::Functional:
  case CastKind::Static:
    // Everything implicit, every conversion between numbers, and void*
    // back to an object pointer.
    // "void(f())" throws a value away on purpose.
    if (To->isVoid()) {
      setType(E, To);
      return To;
    }
    // "static_cast<Circle*>(shape)": back down to a derived class. As in
    // C++ it is not checked that the object is one; that is the
    // programmer's promise.
    Ok = isImplicitlyConvertible(From, To) || isCastable(From, To) ||
         (BothPointers && From->getPointee()->isVoid() && !DropsConst &&
          !To->isFunctionPointer()) ||
         (BothPointers && !DropsConst &&
          baseDistance(To->getPointee(), From->getPointee()) > 0 &&
          E->getCastKind() == CastKind::Static);
    // A conversion operator of the operand's class: asked for here, so
    // it need not be 'implicit'.
    if (!Ok && From->isRecord()) {
      bool Ambiguous = false;
      if (const FunctionDecl *Fn = findUserConversion(
              E->getOperand(), To, Ambiguous, /*AllowExplicit=*/true))
        Ok = applyUserConversion(E->getOperand(), Fn, To,
                                 ConversionSite::Initialization);
    }
    break;
  case CastKind::Reinterpret: {
    auto IsAddressSized = [](QualType T) {
      return T->isInteger() && T->getIntegerWidth() == 64;
    };
    Ok = (BothPointers && !DropsConst) ||
         (From->isPointer() && IsAddressSized(To)) ||
         (IsAddressSized(From) && To->isPointer()) ||
         // To its own type: the same value ([expr.reinterpret.cast]/2).
         (From.getType() == To.getType() &&
          (To->isInteger() || To->isBool() || To->isChar() || To->isEnum()));
    break;
  }
  case CastKind::Const:
    Ok = BothPointers && !To->isFunctionPointer() && isSimilar(From, To);
    break;
  case CastKind::Dynamic:
    // The one dynamic_cast that needs no RTTI: where the whole object
    // starts, which the table of virtual functions records.
    if (!BothPointers || !To->getPointee()->isVoid() || DropsConst ||
        !From->getPointee()->isRecord() ||
        !From->getPointee()->getRecordDecl()->isPolymorphic()) {
      error(E->getLoc(),
            "Kern has no RTTI: dynamic_cast only converts a pointer to an "
            "object of a class with virtual functions to 'void*', which "
            "points to the whole object it is part of (spec §5.7)",
            E->getRange());
      return {};
    }
    Ok = true;
    break;
  case CastKind::CStyle:
    llvm_unreachable("handled above");
  }

  if (Ok && BothPointers && From->getPointee()->isRecord() &&
      To->getPointee()->isRecord() && E->getCastKind() != CastKind::Reinterpret &&
      !checkClassCast(From->getPointee()->getRecordDecl(),
                      To->getPointee()->getRecordDecl(), E))
    return {};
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

  setType(E, To);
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
    // "p->m" for an object with "operator->": the operator gives the
    // pointer. It is recorded as a conversion of p.
    // An operator that gives another object has that one asked in turn, as
    // in C++; these calls after the first are recorded with E.
    llvm::SmallVector<const FunctionDecl *, 2> Chain;
    llvm::SmallPtrSet<const FunctionDecl *, 4> Asked;
    bool ValueIsLValue = isLValue(E->getBase());
    while (Base->isRecord()) {
      const RecordDecl *R = Base->getRecordDecl();
      requireComplete(Base, nullptr);
      const FunctionDecl *Arrow = nullptr;
      for (FunctionDecl *M : R->getMethods()) {
        if (M->getOperatorSpelling() != "->" || !M->getReturnType() ||
            !M->acceptsObject(Base.isConst(), !ValueIsLValue))
          continue;
        // An object that is not const prefers the one that is not.
        if (!Arrow || (!Base.isConst() && Arrow->takesConstObject()))
          Arrow = M;
      }
      if (!Arrow)
        break;
      if (!Asked.insert(Arrow).second) {
        error(E->getNameLoc(),
              "'->' never gets to a pointer: the 'operator->' of '" +
                  toString(Base.withoutConst()) + "' leads back to it",
              E->getBase()->getRange());
        return nullptr;
      }
      if (!checkMemberAccess(R, Arrow, Arrow->getAccess(), E->getNameLoc()) ||
          rejectDeleted(Arrow, E->getNameLoc(), E->getBase()->getRange()))
        return nullptr;
      markUsed(Arrow);
      QualType Ret = Arrow->getReturnType();
      ValueIsLValue = Ret->isReference() && !Ret->isRValueReference();
      QualType Next = Ret.getNonReferenceType();
      if (Asked.size() == 1)
        Body->setUserConversion(E->getBase(),
                                {Arrow, Next, {}, ValueIsLValue});
      else
        Chain.push_back(Arrow);
      if (!Ret->isReference() && !checkDestroy(Ret, E->getNameLoc()))
        return nullptr;
      if (Next->isRecord())
        markDestroyUsed(Ret);
      Base = Next;
    }
    if (!Chain.empty())
      Body->setArrowChain(E, Ctx.copyArray<const FunctionDecl *>(Chain));
    if (!Base->isPointer()) {
      bool HasArrow = false;
      if (Base->isRecord())
        for (const FunctionDecl *M : Base->getRecordDecl()->getMethods())
          HasArrow |= M->getOperatorSpelling() == "->";
      if (HasArrow)
        error(E->getNameLoc(),
              "cannot use '->' on a const object of type '" +
                  toString(Base.withoutConst()) +
                  "' because its 'operator->' is not a const member function",
              E->getBase()->getRange());
      else if (!Asked.empty())
        error(E->getNameLoc(),
              "'operator->' gives an object of type '" +
                  toString(Base.withoutConst()) +
                  "', which has no 'operator->' of its own",
              E->getBase()->getRange());
      else
        error(E->getNameLoc(),
              "'->' needs a pointer or an object with 'operator->', but the "
              "operand has type '" + toString(Base.withoutConst()) +
                  "'; use '.'",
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
    ObjectIsLValue = isLValue(E->getBase());
  }

  if (!Object->isRecord()) {
    error(E->getNameLoc(),
          "type '" + toString(Object.withoutConst()) + "' has no members",
          E->getBase()->getRange());
    return nullptr;
  }
  return Object->getRecordDecl();
}

bool Sema::isAccessibleHere(const RecordDecl *R, AccessSpecifier Access,
                            const RecordDecl *Naming) const {
  // Private and protected members are for the class's own member
  // functions.
  // CurRecord: where the members of R are declared, outside of a body.
  if (Access == AccessSpecifier::Public || isInsideClass(R) ||
      isFriendHere(R))
    return true;
  for (const RecordDecl *C = CurRecord; C; C = C->getParentClass())
    if (C == R)
      return true;
  // Protected: also for the classes derived from R, on objects of their
  // own kind, as in C++. A Circle can use the protected members of the
  // Shape in a Circle, not those of some other Shape.
  if (Access == AccessSpecifier::Protected) {
    auto Derives = [&](const RecordDecl *C) {
      for (; C; C = C->getParentClass())
        if (C != R && C->derivesFrom(R) &&
            (!Naming || Naming->derivesFrom(C)))
          return true;
      return false;
    };
    const ClosureInfo *Closure = currentClosure();
    if (Derives(currentClass()) || Derives(CurRecord) ||
        (Closure && Derives(Closure->Owner)))
      return true;
  }
  return false;
}

bool Sema::isAccessibleFromClass(const RecordDecl *R, bool IsBase,
                                 const FunctionDecl *Special) const {
  const RecordDecl *M = Special->getParent();
  // A lambda's copies are checked where it captures: its closure type is
  // a class of the function it is written in.
  if (Special->getAccess() == AccessSpecifier::Public || R->isClosure() ||
      (IsBase && Special->getAccess() == AccessSpecifier::Protected))
    return true;
  for (const RecordDecl *C = R; C; C = C->getParentClass())
    if (C == M || isFriendClassOf(C, M))
      return true;
  return false;
}

bool Sema::isAccessibleFromOwner(const FieldDecl *F,
                                 const FunctionDecl *Special) const {
  return isAccessibleFromClass(F->getParent(), F->isBase(), Special);
}

const FunctionDecl *Sema::findBlockedDefault(const FieldDecl *F) const {
  if (!RecordDecl::classOf(F) || F->getDefaultInit())
    return nullptr;
  const RecordDecl *M = RecordDecl::classOf(F);
  if (!M->hasConstructors())
    return nullptr;
  const FunctionDecl *Ctor =
      const_cast<Sema *>(this)->findDefaultConstructor(M);
  return Ctor && !isAccessibleFromOwner(F, Ctor) ? Ctor : nullptr;
}

bool Sema::checkEmptyInit(const RecordDecl *R, const Expr *E) {
  if (R->hasConstructors()) {
    const FunctionDecl *Ctor = findDefaultConstructor(R);
    if (!Ctor || isAccessibleHere(R, Ctor->getAccess(), R))
      return true;
    error(E->getLoc(),
          "what this leaves out is made with the default constructor of '" +
              R->getName() + "', which is " + getSpelling(Ctor->getAccess()),
          E->getRange());
    note(Ctor->getNameLoc(), "it is declared here");
    return false;
  }
  if (R->isUnion() || R->isClosure())
    return true;
  for (const FieldDecl *F : R->getFields())
    if (!F->getDefaultInit() && RecordDecl::classOf(F) &&
        !checkEmptyInit(RecordDecl::classOf(F), E))
      return false;
  return true;
}

const FunctionDecl *Sema::findBlockedDestructor(const RecordDecl *R,
                                                const FieldDecl *&Where) {
  // The captures of a lambda are checked where it is written, and the
  // members of a union are left alone. A destructor with a body of its own
  // answers for the members itself (checkFunctionBody).
  const FunctionDecl *Own = R->getDestructor();
  if (R->isClosure() || R->isUnion() ||
      (Own && !Own->isImplicit() && !Own->isDefaulted()))
    return nullptr;
  if (auto It = BlockedDestructors.find(R); It != BlockedDestructors.end()) {
    Where = It->second.second;
    return It->second.first;
  }
  const FunctionDecl *Found = nullptr;
  for (const FieldDecl *F : R->getFields()) {
    if (!RecordDecl::classOf(F))
      continue;
    const RecordDecl *M = RecordDecl::classOf(F);
    if (const FunctionDecl *D = M->getDestructor();
        D && !isAccessibleFromOwner(F, D)) {
      Where = F;
      Found = D;
    } else {
      Found = findBlockedDestructor(M, Where);
    }
    if (Found)
      break;
  }
  // The virtual bases further up are destroyed by the whole object too; an
  // abstract class has none.
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  if (!Found && !R->isAbstract())
    R->getVirtualBases(Virtual);
  for (const RecordDecl *V : Virtual)
    if (const FunctionDecl *D = V->getDestructor();
        !Found && D && !isAccessibleFromClass(R, /*IsBase=*/true, D)) {
      Where = findVirtualBaseField(R, V);
      Found = D;
    }
  if (R->isKnown(Property::SpecialMembers))
    BlockedDestructors[R] = {Found, Found ? Where : nullptr};
  return Found;
}

bool Sema::checkDestroy(QualType T, llvm::SMLoc Loc, llvm::SMRange Range) {
  T = getBaseElementType(T);
  if (!T || !T->isRecord())
    return true;
  const RecordDecl *R = T->getRecordDecl();
  if (!checkSettled(R, Loc, Range))
    return false;
  const FunctionDecl *Dtor = R->getDestructor();
  if (Dtor && !isAccessibleHere(R, Dtor->getAccess(), R)) {
    error(Loc,
          "an object of type '" + toString(T.withoutConst()) +
              "' cannot be destroyed here: its destructor is " +
              getSpelling(Dtor->getAccess()),
          Range);
    note(Dtor->getNameLoc(), "the destructor is declared here");
    return false;
  }
  const FieldDecl *Where = nullptr;
  Dtor = findBlockedDestructor(R, Where);
  if (!Dtor)
    return true;
  error(Loc,
        "an object of type '" + toString(T.withoutConst()) +
            "' cannot be destroyed: the destructor of " +
            describeFieldOf(R, Where) + " is " + getSpelling(Dtor->getAccess()),
        Range);
  note(Dtor->getNameLoc(), "the destructor is declared here");
  return false;
}

bool Sema::isDestructibleAnywhere(QualType T) {
  if (!T || !T->isRecord())
    return true;
  const RecordDecl *R = T->getRecordDecl();
  const FunctionDecl *Dtor = R->getDestructor();
  const FieldDecl *Where = nullptr;
  return (!Dtor || Dtor->getAccess() == AccessSpecifier::Public) &&
         !findBlockedDestructor(R, Where);
}

bool Sema::checkMemberAccess(const RecordDecl *R, const Decl *Member,
                             AccessSpecifier Access, llvm::SMLoc UseLoc,
                             const RecordDecl *Naming, const UsingMember *Via) {
  if (isAccessibleHere(R, Access, Naming))
    return true;
  error(UseLoc, "'" + Member->getName() + "' is a " +
                    (Access == AccessSpecifier::Private ? "private"
                                                        : "protected") +
                    " member of '" + R->getName() + "'");
  if (Via)
    note(Via->NameLoc, "the using-declaration that makes it a member of '" +
                           R->getName() + "' is here");
  else
    note(Member->getNameLoc(), "'" + Member->getName() + "' is declared here");
  return false;
}

const RecordDecl *Sema::qualifiedMemberScope(const MemberExpr *E,
                                             const RecordDecl *R) {
  if (E->getQualifier().empty())
    return checkUnambiguousMember(R, E->getName(), E->getNameLoc())
               ? memberScope(R, E->getName())
               : nullptr;
  // The name of a base is a name in the derived class, as in C++: written
  // without template arguments, it is the base made from its template.
  const RecordDecl *Named = nullptr;
  // "b.Box<int32_t>::get()": that class, which is R or one of its bases.
  const RecordDecl *Wanted = nullptr;
  if (const TypeRepr *T = E->getQualifierType()) {
    QualType Ty = resolveType(T);
    if (!Ty)
      return nullptr;
    Wanted = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
    if (!Wanted) {
      error(E->getQualifierLoc(), "'" + toString(Ty) + "' is not a class");
      return nullptr;
    }
  }
  auto Find = [&](auto &Self, const RecordDecl *C) -> void {
    if (!Named && (Wanted ? C == Wanted : C->getName() == E->getQualifier()))
      Named = C;
    for (const FieldDecl *F : C->getBaseFields())
      if (const RecordDecl *Base = RecordDecl::classOf(F))
        Self(Self, Base);
  };
  Find(Find, R);
  if (Named && Named != R && !checkUnambiguousBase(R, Named, E->getQualifierLoc()))
    return nullptr;
  if (Named && Named != R)
    Body->get(E).NamingClass = Named;
  if (Named)
    return checkUnambiguousMember(Named, E->getName(), E->getNameLoc())
               ? memberScope(Named, E->getName())
               : nullptr;
  error(E->getQualifierLoc(),
        "'" + (Wanted ? Wanted->getQualifiedName() : E->getQualifier().str()) +
            "' is not '" + R->getName() +
            "' or a base class of it, so it has no member of the object");
  return nullptr;
}

bool Sema::resolveMember(MemberExpr *E, const RecordDecl *R,
                         const RecordDecl *Naming, Named &N) {
  const FieldDecl *F = R->findField(E->getName());
  // The class may not be complete, behind a pointer.
  if (F && !askNamedField(F, E->getLoc()))
    return false;
  if (const PackDecl *Pack = F ? nullptr : R->findFieldPack(E->getName())) {
    // "t.elems": inside an expansion, the member that is its element.
    F = llvm::cast_if_present<FieldDecl>(currentElement(Pack));
    if (!F) {
      error(E->getNameLoc(),
            "'" + E->getName() + "' is a member pack; it stands for several "
            "members and has to be expanded with '...', or one of them taken "
            "with '...[I]'",
            E->getRange());
      return false;
    }
  }
  // "o.N" of "static constexpr int32_t N": the constant of the class. The
  // object is evaluated all the same, as in C++.
  if (VarDecl *V = F ? nullptr : R->findStaticVar(E->getName()))
    return checkMemberAccess(R, V, V->getAccess(), E->getNameLoc()) &&
           checkGlobal(V, E->getLoc()) && N.is(V, V->getType());
  if (!F) {
    // checkCall handles "o.f(x)" itself, so a member function that gets
    // here is being used as a value: a static one is a function like any
    // other, and the object is evaluated all the same.
    askMethods(R, E->getName());
    llvm::SmallVector<FunctionDecl *, 2> Static =
        staticMethods(R, E->getName());
    // Only one function can be meant ([over.over]/1 is about names, "S::h").
    if (!Static.empty() &&
        llvm::count_if(R->getMethods(), [&](const FunctionDecl *M) {
          return M->getName() == E->getName();
        }) > 1) {
      error(E->getNameLoc(),
            "'" + E->getName() + "' is overloaded; through an object it can "
            "only be called, so name the function as '" +
                R->getQualifiedName() + "::" + E->getName() + "'",
            E->getRange());
      return false;
    }
    if (!Static.empty()) {
      N.Functions = std::move(Static);
      return true;
    }
    if (hasMemberFunction(R, E->getName()))
      error(E->getNameLoc(), "'" + E->getName() +
                                 "' is a member function; it can only be "
                                 "called");
    else
      error(E->getNameLoc(), "'" + R->getName() + "' has no member named '" +
                                 E->getName() + "'");
    note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
    return false;
  }
  if (!checkMemberAccess(R, F, F->getAccess(), E->getNameLoc(), Naming))
    return false;
  // The storage of std::array: naming it gives only the first element,
  // which is how the library itself gets at the elements.
  if (F->isArray() && (!CurModule || CurModule->getNamespace() != "std")) {
    error(E->getNameLoc(),
          "'" + E->getName() + "' is the storage of '" + toString(R->getType()) +
              "'; use 'data()', '[]' or a range-for",
          E->getRange());
    return false;
  }
  return N.is(F, F->getType());
}

QualType Sema::checkMember(MemberExpr *E, QualType Hint) {
  QualType Object;
  bool ObjectIsLValue;
  const RecordDecl *R = checkMemberObject(E, Object, ObjectIsLValue);
  if (!R)
    return {};
  // The member may be one of a base; R is the class of the object.
  const RecordDecl *Naming = R;
  R = qualifiedMemberScope(E, R);
  if (!R)
    return {};

  Named N;
  if (!resolveMember(E, R, Naming, N))
    return {};
  if (!N.D) {
    QualType Ty = checkFunctionName(
        E, (R->getQualifiedName() + "::" + E->getName()).str(), N.Functions,
        Hint);
    const FunctionDecl *Fn = N.Functions[0];
    return Ty && checkMemberAccess(R, Fn, Fn->getAccess(), E->getNameLoc(),
                                   Naming)
               ? Ty
               : QualType();
  }
  if (isa<VarDecl>(N.D)) {
    setTarget(E, N.D);
    setType(E, N.Ty, /*IsLValue=*/true);
    return N.Ty;
  }
  const auto *F = cast<FieldDecl>(N.D);
  setTarget(E, F);
  if (!F->getType())
    return {};
  if (E->isArrow() && isa<ThisExpr>(ignoreParens(E->getBase())))
    noteMemberUse(E, F);

  // A reference member names the object it is bound to, which has nothing
  // to do with this one being const or a temporary ([expr.ref]/6).
  if (F->getType()->isReference()) {
    QualType Ty = F->getType()->getReferent();
    setType(E, Ty, /*IsLValue=*/true);
    return Ty;
  }
  // A member of a const object is const, unless it is 'mutable', and a
  // member of a temporary is a temporary.
  // Naming the storage of std::array gives its first element.
  QualType FT = getBaseElementType(F->getType());
  QualType Ty = Object.isConst() && !F->isMutable() ? FT.withConst() : FT;
  setType(E, Ty, ObjectIsLValue);
  // A member of a temporary is part of an object that already exists: an
  // xvalue ([expr.ref]/6.2), and one of a class is moved from when it is
  // used as a value.
  if (!ObjectIsLValue)
    setXValue(E);
  return Ty;
}

/// Whether E is "{...}" with no type in front of it.
static bool isUntypedList(const Expr *E) {
  const auto *List = llvm::dyn_cast_or_null<InitListExpr>(E);
  return List && List->isBracedList();
}

bool Sema::takesList(QualType T) {
  const RecordDecl *R = T && T->isRecord() ? T->getRecordDecl() : nullptr;
  if (!R)
    return false;
  if (!R->hasConstructors())
    return R->getArrayStorage() != nullptr;
  return llvm::any_of(R->getConstructors(), [&](const FunctionDecl *C) {
    return !listConstructorElement(C).isNull();
  });
}

QualType Sema::checkNestedList(InitListExpr *E, QualType T) {
  T = T.getNonReferenceType().withoutConst();
  if (!requireComplete(T, E))
    return {};
  if (takesList(T))
    return checkBracedList(E, T);
  if (T->isRecord() && T->getRecordDecl()->hasConstructors() &&
      !E->getArgs().empty()) {
    error(E->getLoc(),
          "a '{...}' without a type lists the elements of a container or the "
          "members of a class without constructors; to call a constructor of "
          "'" + toString(T) + "' write '" + toString(T) + "{...}'",
          E->getRange());
    checkStandalone(E->getArgs());
    return {};
  }
  setType(E, T);
  return checkInitList(E);
}

bool Sema::placeDesignated(InitListExpr *E, QualType T,
                           llvm::SmallVectorImpl<Expr *> &Slots) {
  const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
  if (!R || R->hasConstructors() || R->getArrayStorage()) {
    error(E->getArgs()[0]->getLoc(),
          "'." + cast<DesignatedExpr>(E->getArgs()[0])->getName() +
              " = value' gives a member of a class without constructors its "
              "value; '" + toString(T) + "' " +
              (!R                     ? "is not a class"
               : R->hasConstructors() ? "has constructors"
                                      : "has elements, not members"),
          E->getArgs()[0]->getRange());
    return false;
  }
  const DesignatedExpr *Last = nullptr;
  for (Expr *Arg : E->getArgs()) {
    auto *D = cast<DesignatedExpr>(Arg);
    const FieldDecl *Member = nullptr;
    for (const FieldDecl *F : R->getFields())
      if (!F->isBase() && F->getName() == D->getName())
        Member = F;
    if (!Member) {
      error(D->getNameLoc(),
            "'" + R->getName() + "' has no member '" + D->getName() +
                "' of its own to give a value" +
                (R->getBaseFields().empty()
                     ? ""
                     : "; the members of a base cannot be named here"));
      note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
      return false;
    }
    size_t Index = Member->getIndex();
    if (Index < Slots.size() && Slots[Index]) {
      error(D->getNameLoc(),
            "member '" + D->getName() + "' is given a value twice");
      return false;
    }
    if (R->isUnion() && Last) {
      error(D->getNameLoc(), "a union holds one member at a time, and '" +
                                 Last->getName() + "' is given a value here");
      return false;
    }
    if (Index < Slots.size()) {
      error(D->getNameLoc(),
            "member '" + D->getName() + "' comes before '" + Last->getName() +
                "' in '" + R->getName() + "'; the values are worked out and "
                "written in the order of the members");
      note(Member->getNameLoc(),
           "member '" + D->getName() + "' is declared here");
      return false;
    }
    Slots.resize(Index + 1);
    Slots[Index] = D->getValue();
    Last = D;
  }
  return true;
}

bool Sema::isListable(QualType Ty, llvm::ArrayRef<Expr *> Args,
                      const Expr *E) {
  const RecordDecl *R = Ty->getRecordDecl();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  const FieldDecl *Elements = R->getArrayStorage();
  size_t Slots = !Elements             ? Fields.size()
                 : Elements->getType() ? Elements->getType()->getArraySize()
                                       : 0;
  // A class with virtual bases has the compiler's default constructor
  // when it can (declareSpecialMembers), so here it has none.
  if (R->hasVirtualBases()) {
    reportNoDefaultConstructor(R, E->getLoc(), E->getRange());
    return false;
  }

  // A class with bases is an aggregate too, as in C++17: the values go
  // to the bases first, in order, then to the members (the bases are
  // the first members, FieldDecl::isBase). "Circle{}" gives every
  // member, the bases too, its default.
  // Nor is one with virtual functions (spec §5.5), as in C++: its
  // objects hold more than its members.
  if (R->isPolymorphic() && !Args.empty()) {
    error(E->getLoc(),
          "'" + R->getName() + "' has virtual functions, so it is not "
          "initialized member by member from a list; give it a "
          "constructor");
    return false;
  }
  // The closure type of a lambda that captures something, as in C++:
  // only the lambda expression makes one, or a copy.
  if (R->isClosure() && !Fields.empty()) {
    error(E->getLoc(),
          "the closure type of a lambda that captures variables has no "
          "constructor: an object of it is made by its lambda expression "
          "or copied from another one");
    return false;
  }
  // "T{}" gives every member its default, or zero, which needs no
  // access to them: in C++ that is value-initialization.
  for (const FieldDecl *F : Fields)
    if (!Args.empty() && F->getAccess() != AccessSpecifier::Public) {
      error(E->getLoc(),
            "'" + R->getName() + "' cannot be initialized from a list "
            "because its member '" + F->getName() + "' is not public; give '" + R->getName() + "' a constructor");
      return false;
    }
  if (R->isUnion() && Args.size() > 1 && Args[0]) {
    error(Args[1]->getLoc(),
          "a union holds one member at a time: '" + R->getName() +
              "{value}' gives its first member, '" + Fields[0]->getName() +
              "', a value, and '" + R->getName() +
              "{.name = value}' another one");
    note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
    return false;
  }
  if (Args.size() > Slots) {
    // The bases take values too, before the members.
    size_t Bases = Elements ? 0 : R->getBaseFields().size();
    size_t Members = Slots - Bases;
    auto Count = [](size_t N, const char *One, const char *Many) {
      return (N == 0 ? std::string("no ") + Many
                     : std::to_string(N) + " " + (N == 1 ? One : Many));
    };
    error(Args[Slots]->getLoc(),
          "too many values for '" +
              (Elements ? toString(Ty) : R->getName().str()) +
              "', which has " +
              (Elements ? Count(Slots, "element", "elements")
               : Bases  ? Count(Bases, "base", "bases") + " and " +
                             Count(Members, "member", "members")
                        : Count(Members, "member", "members")));
    note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
    return false;
  }
  return true;
}

bool Sema::canLeaveOut(QualType Ty, llvm::ArrayRef<Expr *> Args,
                       const Expr *E,
                       llvm::function_ref<void(const RecordDecl *)> Made) {
  const RecordDecl *R = Ty->getRecordDecl();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  const FieldDecl *Elements = R->getArrayStorage();
  size_t Slots = !Elements             ? Fields.size()
                 : Elements->getType() ? Elements->getType()->getArraySize()
                                       : 0;
  // The members without a value are created from their defaults. In a
  // union that is one member: the one with a default value, or else
  // the first.
  for (size_t I = 0; I < Slots; ++I) {
    if (I < Args.size() && Args[I])
      continue;
    const FieldDecl *F = Elements ? Elements : Fields[I];
    if (Elements && I != Args.size())
      break; // the same for each element
    if (R->isUnion() &&
        (!Args.empty() || I != 0 || R->getDefaultUnionMember()))
      break;
    if (F->getDefaultInit() || !F->getType())
      continue;
    const FieldDecl *Unbound =
        F->getType()->isReference() ? F
        : RecordDecl::classOf(F)
            ? findUnboundReference(RecordDecl::classOf(F))
            : nullptr;
    if (Unbound) {
      error(E->getLoc(), "reference member '" + Unbound->getName() +
                             "' of '" + Unbound->getParent()->getName() +
                             "' is not bound to an object; give it one");
      note(Unbound->getNameLoc(),
           "member '" + Unbound->getName() + "' is declared here");
      return false;
    }
    const RecordDecl *Member = RecordDecl::classOf(F);
    if (!Member)
      continue;
    if (Member->hasConstructors() && !findDefaultConstructor(Member) &&
        Elements) {
      error(E->getLoc(),
            "'" + toString(Ty) + "' has " + llvm::Twine(Slots) +
                " elements and " + llvm::Twine(Args.size()) +
                (Args.size() == 1 ? " value is" : " values are") +
                " given; the others would be made with the default "
                "constructor of '" + Member->getName() + "', " +
                (Member->hasAmbiguousDefault()
                     ? "and it " + lacksDefault(Member)
                     : "which it does not have"));
      return false;
    } else if (Member->hasConstructors() && !findDefaultConstructor(Member)) {
      if (F->isBase()) {
        error(E->getLoc(), "no value is given for the base '" +
                               toString(F->getType()) + "' of '" +
                               R->getName() + "', and '" +
                               Member->getName() + "' " +
                               lacksDefault(Member));
        note(F->getLoc(), "the base is named here");
      } else {
        error(E->getLoc(), "no value is given for member '" + F->getName() +
                               "', and '" + Member->getName() + "' " +
                               lacksDefault(Member));
        note(F->getNameLoc(),
             "member '" + F->getName() + "' is declared here");
      }
      return false;
    } else if (!checkEmptyInit(Member, E)) {
      return false;
    } else {
      Made(Member);
    }
  }
  // Whoever initializes the members one by one has to be able to
  // destroy them, as in C++ ([dcl.init.aggr]).
  if (!R->isUnion())
    for (const FieldDecl *F : Fields)
      if (!checkDestroy(F->getType(), E->getLoc(), E->getRange())) {
        note(F->isBase() ? F->getLoc() : F->getNameLoc(),
             "it is the " + describeField(F) + " of '" + R->getName() + "'");
        return false;
      }
  return true;
}

QualType Sema::checkInitList(InitListExpr *E) {
  // (A second check starts from what is written again.)
  if (E->isDesignated())
    Body->setExpansion(E, E->getArgs());
  if (!expandArgs(E, E->getArgs())) {
    for (Expr *Arg : argsOf(E))
      checkExpr(Arg);
    return {};
  }
  // An aggregate initialization: where the immediate invocations of the
  // default member values it uses start among PendingImmediates.
  const RecordDecl *Aggregate = nullptr;
  size_t DefaultsBefore = 0;
  // A list that Sema built for "T x{...}" already carries its type.
  QualType Ty;
  if (const auto *B = llvm::dyn_cast_or_null<BuiltinTypeRepr>(E->getTypeRepr());
      B && B->getBuiltinKind() == BuiltinTypeKind::Auto) {
    // "auto(x)": of the type "auto y = x;" would have.
    if (argsOf(E).size() != 1)
      error(E->getLoc(), "'auto(x)' makes a copy of one value, but " +
                             llvm::Twine(argsOf(E).size()) + " were given",
            E->getRange());
    else if (Ty = checkExpr(argsOf(E)[0]); Ty && Ty->isVoid()) {
      error(E->getLoc(), "cannot create a value of type 'void'");
      return {};
    }
  } else {
    Ty = E->getTypeRepr() ? resolveOrDeduceType(E->getTypeRepr(), argsOf(E))
                          : typeOf(E);
  }
  Ty = Ty.withoutConst();
  if (!Ty) {
    checkStandalone(argsOf(E));
    return {};
  }
  setType(E, {}); // stays null unless everything below succeeds
  // Whether it has constructors, and which.
  if (!requireComplete(Ty, E))
    return {};
  if (E->isDesignated()) {
    llvm::SmallVector<Expr *, 8> Slots;
    if (!placeDesignated(E, Ty, Slots)) {
      checkStandalone(E->getArgs());
      return {};
    }
    Body->setExpansion(E, Ctx.copyArray<Expr *>(Slots));
  }
  // "T{{1, 2, 3}}": the T that "T x = {1, 2, 3};" makes (spec §3.2). Inside
  // a '{...}' without a type the inner one is for the first member.
  if (!E->isBracedList() && argsOf(E).size() == 1 &&
      isUntypedList(argsOf(E)[0]) && !E->isDesignated()) {
    auto *List = cast<InitListExpr>(argsOf(E)[0]);
    if (!takesList(Ty)) {
      if (stdTemplateName(Ty) == "initializer_list")
        error(E->getLoc(),
              "a 'std::initializer_list' only refers to its elements, which "
              "would be gone at the end of this expression; declare it, "
              "'std::initializer_list<T> x = {...};'",
              E->getRange());
      else
        error(List->getLoc(),
              "'T{{...}}' makes a container from a list of elements, and '" +
                  toString(Ty) + "' has no constructor that takes a "
                  "'std::initializer_list'; write '" + toString(Ty) +
                  "{...}'",
              List->getRange());
      checkStandalone(List->getArgs());
      return {};
    }
    if (!checkBracedList(List, Ty))
      return {};
    Body->setCopy(E);
    setType(E, Ty);
    return Ty;
  }

  llvm::ArrayRef<Expr *> Args = argsOf(E);
  bool Valid = true;

  if (!Ty->isRecord()) {
    // int32_t{} is zero and int32_t{x} is x converted as by initialization.
    // "void()" does nothing ([expr.type.conv]/2).
    if (Ty->isVoid() && !Args.empty()) {
      error(E->getLoc(), "cannot create a value of type 'void'");
      Valid = false;
    } else if (Args.size() > 1) {
      error(Args[1]->getLoc(), "a value of type '" + toString(Ty) +
                                   "' is initialized from a single value");
      Valid = false;
    }
    for (unsigned I = 0; I != Args.size(); ++I) {
      Expr *Converted = nullptr;
      QualType From =
          checkExpr(Args[I], getRepresentation(Ty)).withoutConst();
      if (From && Valid) {
        // "T(x)" where T turned out not to be a class is a function-style
        // cast: it also converts between any two kinds of number.
        bool Ambiguous = false;
        const FunctionDecl *Fn = nullptr;
        if (E->isParenthesized() && !isImplicitlyConvertible(From, Ty) &&
            isCastable(From, Ty))
          Converted = implicitCast(Args[I], Ty);
        else if (From->isRecord() &&
                 (Fn = findUserConversion(Args[I], Ty, Ambiguous,
                                          /*AllowExplicit=*/true)))
          // "bool(o)", "int32_t{o}": a conversion operator, asked for.
          Converted = applyUserConversion(Args[I], Fn, Ty,
                                          ConversionSite::Initialization)
                          ? Args[I]
                          : nullptr;
        else
          Converted = convertTo(Args[I], Ty, ConversionSite::Initialization);
      }
      if (!Converted)
        Valid = false;
    }
  } else {
    // Aggregate initialization: the values initialize the members in
    // declaration order. Members without a value get their default member
    // initializer, or zero if they have none, as in C++.
    const RecordDecl *R = Ty->getRecordDecl();
    if (E != BaseInit && !requireConcrete(R, E->getLoc(), E->getRange()))
      return {};
    llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
    // std::array: the values are its elements, each of which is like a
    // member here.
    const FieldDecl *Elements = R->getArrayStorage();
    QualType ArrayTy = Elements ? Elements->getType() : QualType();
    size_t Slots = !Elements ? Fields.size()
                   : ArrayTy ? ArrayTy->getArraySize()
                             : 0;
    // The type of the value slot I takes: an element, or a member.
    auto SlotType = [&](size_t I) {
      return Elements ? (ArrayTy ? ArrayTy->getElementType() : QualType())
                      : Fields[I]->getType();
    };

    // "Meters(f)" where the class of f has a conversion operator to
    // Meters: the type is written out, so the operator need not be
    // 'implicit', as for a conversion to a type that is not a class. A
    // way of creating a Meters from f directly comes first, as in C++.
    if (Args.size() == 1 && !E->isDesignated() && !isUntypedList(Args[0]) &&
        !dependsOnHint(Args[0])) {
      QualType ArgTy = typeOf(Args[0]) ? typeOf(Args[0]) : checkExpr(Args[0]);
      if (!ArgTy)
        return {};
      ArgTy = ArgTy.withoutConst();
      // "T(T(x))", "T(make())": the value is the object, made in its place
      // with nothing copied ([dcl.init.general]/16.6.1). Not for a base,
      // whose object is not a whole one.
      if (E != BaseInit && ArgTy.getType() == Ty.getType() &&
          !Body->userConversionOf(Args[0]) &&
          classifyInit(Args[0]) == InitSource::InPlace) {
        Body->setCopy(E);
        setType(E, Ty);
        return Ty;
      }
      auto Direct = [&] {
        if (!R->hasConstructors())
          return !Fields.empty() && SlotType(0) &&
                 isImplicitlyConvertible(ArgTy, SlotType(0).withoutConst());
        // A constructor template takes the argument as it is, if its
        // template arguments can be worked out from it.
        for (const TemplateDecl *T : R->getConstructorTemplates())
          if (deduceConversion(T, Args[0]))
            return true;
        for (const FunctionDecl *C : R->getConstructors())
          if (C->takesOneArgument() && C->getParams()[0]->getType() &&
              isImplicitlyConvertible(ArgTy, C->getParams()[0]
                                                 ->getType()
                                                 .getNonReferenceType()
                                                 .withoutConst()))
            return true;
        return false;
      };
      bool Ambiguous = false;
      if (ArgTy->isRecord() && ArgTy->getRecordDecl() != R && !Direct())
        if (const FunctionDecl *Fn = findUserConversion(
                Args[0], Ty, Ambiguous, /*AllowExplicit=*/true)) {
          if (!applyUserConversion(Args[0], Fn, Ty,
                                   ConversionSite::Initialization))
            return {};
          Body->setCopy(E);
          setType(E, Ty);
          return Ty;
        }
    }

    // A class with constructors is only ever created through one of them.
    if (R->hasConstructors()) {
      if (!checkConstructorCall(E, R) || !R->isValid())
        return {};
      setType(E, Ty);
      checkImmediateCall(E,
                         llvm::dyn_cast_or_null<FunctionDecl>(Body->get(E).Target),
                         Ty);
      return Ty;
    }

    // "T{x}" where x is itself a T copies or moves x, as in C++, instead
    // of initializing the first member with it.
    bool FirstChecked = false;
    if (Args.size() == 1 && !E->isDesignated() && !isUntypedList(Args[0]) &&
        !isIntegerLiteralForm(Args[0])) {
      QualType ArgTy =
          typeOf(Args[0])
              ? typeOf(Args[0])
              : checkExpr(Args[0], Fields.empty() ? QualType() : SlotType(0));
      FirstChecked = true;
      // "Shape{circle}" copies the Shape part of the circle, which is
      // how that is asked for.
      if (ArgTy && ArgTy->isRecord() &&
          ArgTy->getRecordDecl()->derivesFrom(R)) {
        if (!requireCopyOrMove(Ty, Args[0], ConversionSite::Initialization))
          return {};
        Body->setCopy(E);
        setType(E, Ty);
        return Ty;
      }
    }

    // What cannot be listed at all is not looked at one by one.
    if (R->hasVirtualBases() || (R->isClosure() && !Fields.empty())) {
      isListable(Ty, Args, E);
      return {};
    }
    Valid = isListable(Ty, Args, E);
    for (unsigned I = 0; I != Args.size(); ++I) {
      if (!Args[I]) // "T{.b = 1}" gives a no value
        continue;
      QualType FieldTy = Valid && I < Slots ? SlotType(I) : QualType();
      Expr *Converted = nullptr;
      // (Checked already as well: the values a template's arguments
      // were worked out from.)
      // A literal takes the type of its member even so.
      QualType ArgTy = (I == 0 && FirstChecked) ||
                               (typeOf(Args[I]) &&
                                !isIntegerLiteralForm(Args[I]))
                           ? typeOf(Args[I])
                       : FieldTy && isUntypedList(Args[I])
                           ? checkNestedList(cast<InitListExpr>(Args[I]),
                                             FieldTy)
                           : checkExpr(Args[I], FieldTy);
      if (ArgTy && FieldTy)
        Converted = convertTo(Args[I], FieldTy, ConversionSite::Initialization);
      if (!Converted)
        Valid = false;
    }
    Aggregate = R;
    DefaultsBefore = PendingImmediates.size();
    // The default values of the members left out, computed for this
    // initialization. A union given a value holds its first member.
    if (Valid && !Elements && !(R->isUnion() && !Args.empty())) {
      llvm::SmallVector<bool, 8> Given(Fields.size(), false);
      for (size_t I = 0; I < std::min(Args.size(), Fields.size()); ++I)
        Given[I] = Args[I] != nullptr;
      useMemberDefaults(R, closingBraceOf(E), /*Fresh=*/false, nullptr,
                        Given);
    }
    Valid = Valid && canLeaveOut(Ty, Args, E, [&](const RecordDecl *Member) {
              markDefaultInitUsed(Member, closingBraceOf(E),
                                  /*FromList=*/true);
            });
    Valid &= R->isValid();
  }

  if (!Valid)
    return {};
  setType(E, Ty);
  // What those cannot compute on their own makes the whole initialization
  // an immediate invocation ([expr.const]/15).
  if (Aggregate)
    computeWholeObject(Aggregate, E, DefaultsBefore, closingBraceOf(E));
  return Ty;
}

std::string kern::describeFunction(const FunctionDecl *F) {
  std::string S = F->getName().str() + "(";
  for (size_t I = 0; I != F->getParams().size(); ++I) {
    if (I)
      S += ", ";
    if (I == 0 && F->isExplicitObject())
      S += "this ";
    S += toString(F->getParams()[I]->getType());
  }
  if (F->isVariadic())
    S += F->getParams().empty() ? "..." : ", ...";
  S += ")";
  if (F->isConst())
    S += " const";
  if (F->getRefQualifier() == FunctionDecl::RefQualifier::LValue)
    S += F->isConst() ? "&" : " &";
  else if (F->getRefQualifier() == FunctionDecl::RefQualifier::RValue)
    S += F->isConst() ? "&&" : " &&";
  return S;
}

FunctionDecl *
Sema::resolveOverload(llvm::ArrayRef<FunctionDecl *> Candidates,
                      llvm::ArrayRef<Expr *> Args,
                      const CallSite &Site) {
  auto CheckArgsOnly = [&]() -> FunctionDecl * {
    for (Expr *Arg : Args)
      if (!typeOf(Arg))
        checkExpr(Arg);
    return nullptr;
  };
  // Member functions that require something of their class which does not
  // hold (spec §8.7), with the reason.
  llvm::SmallVector<std::pair<const FunctionDecl *, std::string>, 1> Refused;
  auto NoteCandidates = [&](llvm::ArrayRef<FunctionDecl *> List) {
    for (const FunctionDecl *F : List)
      note(F->getNameLoc(), "candidate: '" + describeFunction(F) + "'");
    for (const auto &[F, Why] : Refused)
      note(F->getNameLoc(), "this member function is not a candidate: its "
                            "constraint is not satisfied: " + Why);
    for (const auto &[Loc, Message] : Site.Notes)
      note(Loc, Message);
  };

  // A candidate whose declaration is broken was reported already.
  llvm::SmallVector<FunctionDecl *, 4> Usable;
  for (FunctionDecl *F : Candidates) {
    if (!F->getReturnType())
      continue;
    if (std::string Why; !checkMemberConstraint(F, &Why)) {
      Refused.push_back({F, std::move(Why)});
      continue;
    }
    Usable.push_back(F);
  }
  if (Usable.empty()) {
    if (Refused.size() == 1) {
      error(Site.Loc,
            Site.Name + " cannot be called: its constraint is not satisfied: " +
                Refused[0].second,
            Site.Range);
      note(Refused[0].first->getNameLoc(), Site.Name + " is declared here");
    } else if (!Refused.empty()) {
      error(Site.Loc,
            Site.Name + " cannot be called: the constraint of none of its "
                        "overloads is satisfied",
            Site.Range);
      NoteCandidates({});
    }
    return CheckArgsOnly();
  }

  // For an operator, a member candidate is called on the first operand,
  // so its parameters start at the second one.
  // So is a static operator[], which does not get it.
  auto ObjectArgs = [&](const FunctionDecl *F) -> size_t {
    return (Site.OperatorCall || Site.Object) &&
                   (F->isMethod() || F->isStatic())
               ? 1
               : 0;
  };
  // A static member function is not called on the object, which is only
  // evaluated.
  auto HasObject = [&](const FunctionDecl *F) {
    return !F->isStatic() && !F->isExplicitObject() &&
           (Site.HasObject || ObjectArgs(F) != 0);
  };
  // The parameters that receive an argument.
  // Of those, the ones the call passes an argument to; the rest take
  // their default arguments.
  auto Passed = [&](const FunctionDecl *F) -> size_t {
    size_t Given = Args.size() - std::min(Args.size(), ObjectArgs(F));
    return std::min(F->getParams().size() - Site.MarkerParams, Given);
  };
  auto ArgParams = Passed;
  // The parameters that need an argument.
  auto MinArgs = [&](const FunctionDecl *F) -> size_t {
    return std::min<size_t>(F->getMinArgs(),
                            F->getParams().size() - Site.MarkerParams);
  };
  // Once a function is chosen: whether it may be, and the default
  // arguments it is called with.
  auto WithDefaults = [&](FunctionDecl *F) -> FunctionDecl * {
    if (rejectDeleted(F, Site.Loc, Site.Range))
      return nullptr;
    return checkDefaultArgs(F, Passed(F) + Site.MarkerParams,
                            Site.DefaultsAt.isValid() ? Site.DefaultsAt
                                                      : Site.Loc)
               ? F
               : nullptr;
  };

  // Step 1: the number of arguments.
  llvm::SmallVector<FunctionDecl *, 4> Fitting;
  for (FunctionDecl *F : Usable) {
    if (F->getParams().size() < Site.MarkerParams)
      continue;
    size_t NumParams = F->getParams().size() - Site.MarkerParams + ObjectArgs(F);
    size_t Needed = MinArgs(F) + ObjectArgs(F);
    if (Site.NoObject && F->isExplicitObject()) {
      --NumParams;
      --Needed;
    }
    if ((Args.size() >= Needed && Args.size() <= NumParams) ||
        (F->isVariadic() && Args.size() > NumParams))
      Fitting.push_back(F);
  }
  if (Fitting.empty()) {
    if (Site.OperatorCall) {
      error(Site.Loc, Site.NoMatch, Site.Range);
      NoteCandidates(Usable);
    } else if (Usable.size() == 1) {
      const FunctionDecl *F = Usable[0];
      // The object is not counted as one, whichever way it is passed.
      size_t NumParams = F->getParams().size() - F->isExplicitObject();
      size_t Needed = F->getMinArgs() - F->isExplicitObject();
      size_t Given = Args.size() - (Site.Object ? 1 : 0);
      std::string Range =
          Needed != NumParams && !F->isVariadic()
              ? (llvm::Twine(Needed) + " to ").str()
              : std::string();
      if (F->isVariadic())
        NumParams = Needed;
      error(Site.Loc,
            Site.Name + " takes " + (F->isVariadic() ? "at least " : "") +
                Range + llvm::Twine(NumParams) +
                (NumParams == 1 ? " argument" : " arguments") + ", but " +
                llvm::Twine(Given) + (Given == 1 ? " was" : " were") +
                " given",
            Site.Range);
      note(F->getNameLoc(), Site.Name + " is declared here");
    } else {
      // Templates left out (by a constraint, or for what their arguments
      // are) may take this many: then the count is not what is wrong.
      if (Site.Notes.empty())
        error(Site.Loc,
              "no overload of " + Site.Name + " takes " +
                  llvm::Twine(Args.size() - (Site.Object ? 1 : 0)) +
                  (Args.size() - (Site.Object ? 1 : 0) == 1 ? " argument"
                                                            : " arguments"),
              Site.Range);
      else
        error(Site.Loc, "no overload of " + Site.Name + " accepts these arguments",
              Site.Range);
      for (const FunctionDecl *F : Usable) {
        size_t NumParams = F->getParams().size() - Site.MarkerParams -
                           F->isExplicitObject();
        size_t Needed = MinArgs(F) - F->isExplicitObject();
        std::string Count =
            F->isVariadic() ? "at least " + std::to_string(Needed)
            : Needed != NumParams
                ? std::to_string(Needed) + " to " + std::to_string(NumParams)
                : std::to_string(NumParams);
        note(F->getNameLoc(),
             "candidate: '" + describeFunction(F) + "': it takes " + Count +
                 (Count == "1" ? " argument" : " arguments"));
      }
      for (const auto &[F, Why] : Refused)
        note(F->getNameLoc(), "this member function is not a candidate: its "
                              "constraint is not satisfied: " + Why);
      for (const auto &[Loc, Message] : Site.Notes)
        note(Loc, Message);
    }
    return CheckArgsOnly();
  }

  // Step 1b: without an object, only the static member functions.
  if (Site.NoObject) {
    auto NeedsObject = [](const FunctionDecl *F) {
      return F->isMethod() || F->isExplicitObject();
    };
    const FunctionDecl *First = nullptr;
    for (const FunctionDecl *F : Fitting)
      if (!First && NeedsObject(F))
        First = F;
    llvm::erase_if(Fitting, NeedsObject);
    if (Fitting.empty()) {
      error(Site.NameLoc,
            "cannot call " + Site.Name + " here: it is not static, so it "
            "is called on an object, and " + Site.NoObjectWhy,
            Site.ObjectRange);
      note(First->getNameLoc(), Site.Name + " is declared here");
      return CheckArgsOnly();
    }
  }

  // Step 2: a const object only has its const member functions.
  if (Site.ObjectIsConst) {
    auto NeedsMutableObject = [&](const FunctionDecl *F) {
      return HasObject(F) && !F->isConst();
    };
    const FunctionDecl *First = nullptr;
    for (const FunctionDecl *F : Fitting)
      if (!First && NeedsMutableObject(F))
        First = F;
    llvm::erase_if(Fitting, NeedsMutableObject);
    if (Fitting.empty()) {
      if (Site.ImplicitThis)
        error(Site.NameLoc,
              "cannot call " + Site.Name + " from the const member function '" +
                  CurFunction->getName() + "' because " + Site.Name +
                  " is not const",
              Site.ObjectRange);
      else
        error(Site.NameLoc,
              "cannot call " + Site.Name + " on a const object because it is "
              "not a const member function",
              Site.ObjectRange);
      note(First->getNameLoc(), Site.Name + " is declared here");
      return CheckArgsOnly();
    }
  }

  // Step 2b: "f() &&" only on an rvalue, "f() &" only on an lvalue.
  if (Site.HasObject || Site.OperatorCall) {
    auto Refuses = [&](const FunctionDecl *F) {
      return HasObject(F) && !F->acceptsObject(false, Site.ObjectIsRValue);
    };
    const FunctionDecl *First = nullptr;
    for (const FunctionDecl *F : Fitting)
      if (!First && Refuses(F))
        First = F;
    llvm::erase_if(Fitting, Refuses);
    if (Fitting.empty()) {
      bool WantsRValue =
          First->getRefQualifier() == FunctionDecl::RefQualifier::RValue;
      error(Site.NameLoc,
            "cannot call " + Site.Name + " on " +
                (WantsRValue ? "an object that is still in use, because it "
                               "is declared '&&'; give the object up with "
                               "'std::move' if that is meant"
                             : "a temporary, because it is declared '&'"),
            Site.ObjectRange);
      note(First->getNameLoc(), Site.Name + " is declared here");
      return CheckArgsOnly();
    }
  }

  // Step 3: an integer literal has no type until it meets a parameter, so
  // it cannot be ranked. But it can only ever be passed to a number, which
  // usually leaves one candidate: "Buf{5}" does not consider Buf(const Buf&).
  if (Fitting.size() > 1) {
    auto Before = Fitting;
    for (size_t I = 0; I != Args.size(); ++I) {
      if (!isIntegerLiteralForm(Args[I]))
        continue;
      llvm::erase_if(Fitting, [&](const FunctionDecl *F) {
        if (I < ObjectArgs(F))
          return true; // a number is not an object to call a member on
        size_t Param = I - ObjectArgs(F);
        if (Param >= F->getParams().size())
          return false;
        QualType P = F->getParams()[Param]->getType();
        if (P->isReference()) {
          if (!P->isRValueReference() && !P->getReferent().isConst())
            return true; // "T&" needs an object
          P = P->getReferent();
        }
        if (P->isRecord())
          return !literalHint(P)->isInteger(); // unless it converts one
        return P->isPointer();
      });
    }
    if (Fitting.empty())
      Fitting = Before; // report it the ordinary way
  }

  FunctionDecl *Best = nullptr;
  if (Fitting.size() == 1) {
    // No choice to make: check the arguments against its parameters, so
    // that literals take the parameter types and a mismatch is reported
    // precisely.
    Best = Fitting[0];
    bool Valid = true;
    size_t First = ObjectArgs(Best);
    for (size_t I = 0; I != ArgParams(Best); ++I) {
      QualType ParamTy = Best->getParams()[I]->getType();
      Expr *Arg = Args[First + I];
      Expr *Converted = nullptr;
      // The operands of an operator may have been checked already, and
      // so may the values template arguments were worked out from. An
      // integer literal among them still takes the type of its parameter:
      // "f(x, 6)" for "f(T, uint8_t)".
      if ((typeOf(Arg) && !isIntegerLiteralForm(Arg)) ||
          checkExpr(Arg, ParamTy))
        Converted = convertTo(Arg, ParamTy, ConversionSite::Argument);
      if (!Converted)
        Valid = false;
    }
    if (Valid)
      return WithDefaults(Best);
    // The remaining arguments still get checked (checkExpr skips one that
    // has just failed).
    for (Expr *Arg : Args)
      if (!typeOf(Arg))
        checkExpr(Arg);
    return nullptr;
  }

  // Step 4: several candidates. The arguments are typed on their own; each
  // candidate is then ranked by how well they fit its parameters.
  bool Valid = true;
  for (size_t I = 0; I != Args.size(); ++I) {
    if (typeOf(Args[I]) && !isIntegerLiteralForm(Args[I]))
      continue;
    // Where all candidates agree on the parameter type, an integer
    // literal takes it: "at(size_t)" and "at(size_t) const" called as
    // "v.at(0)".
    QualType Common;
    bool Agree = true;
    for (const FunctionDecl *F : Fitting) {
      size_t First = ObjectArgs(F);
      if (I < First || I - First >= F->getParams().size()) {
        Agree = false;
        break;
      }
      QualType P = F->getParams()[I - First]
                       ->getType()
                       .getNonReferenceType()
                       .withoutConst();
      if (!Common)
        Common = P;
      else if (Common != P)
        Agree = false;
    }
    Valid &= !checkExpr(Args[I], Agree ? Common : QualType()).isNull();
  }
  if (!Valid)
    return nullptr;

  llvm::SmallVector<FunctionDecl *, 4> Viable;
  llvm::SmallVector<llvm::SmallVector<int, 4>, 4> Ranks;
  // Next to each rank, for an argument that becomes a temporary (it is
  // converted first): 1 if the parameter is a "T&&", 2 if a "const T&".
  // The "T&&" is the better fit, as it is for a temporary that needs no
  // conversion, so that "v.push_back("text")" moves the string it makes.
  llvm::SmallVector<llvm::SmallVector<int, 4>, 4> Refs;
  llvm::SmallVector<llvm::SmallVector<int, 4>, 4> Ups;
  // For each candidate that does not fit, the first argument that does
  // not convert, for the notes: (parameter index, argument).
  llvm::SmallVector<std::pair<size_t, Expr *>, 4> Misfits;
  for (FunctionDecl *F : Fitting) {
    llvm::SmallVector<int, 4> Rank, Ref, Up;
    bool Ok = true;
    size_t First = ObjectArgs(F);
    // The first operand of an operator: a member function takes it as its
    // object, which fits a non-const one better if the operand is not
    // const, exactly like a "T&" parameter against a "const T&" one.
    // On an rvalue, "f() &&" fits better than "f() const&", as a "T&&"
    // parameter does than a "const T&" one.
    auto ObjectRef = [&] {
      if (!Site.ObjectIsRValue)
        return 0;
      switch (F->getRefQualifier()) {
      case FunctionDecl::RefQualifier::None:
        return 0;
      case FunctionDecl::RefQualifier::RValue:
        return 1;
      case FunctionDecl::RefQualifier::LValue:
        return 2;
      }
      return 0;
    };
    if (First) {
      Rank.push_back(!Site.ObjectIsConst && F->isConst() ? 1 : 0);
      Ref.push_back(ObjectRef());
      Up.push_back(0);
    }
    size_t Misfit = 0;
    for (size_t I = 0; I != ArgParams(F) && Ok; ++I) {
      QualType Param = F->getParams()[I]->getType();
      ImplicitConversion C = findConversion(Args[First + I], Param);
      Up.push_back(C.Up);
      Rank.push_back(C.Rank);
      Ref.push_back(C.Ref);
      Ok = bool(C);
      Misfit = I;
    }
    // The object a member function is called on counts as an argument:
    // on an object that is not const, the non-const overload fits better.
    bool OnObject =
        Site.HasObject && !F->isStatic() && !F->isExplicitObject();
    Rank.push_back(OnObject && !Site.ObjectIsConst && F->isConst() ? 1 : 0);
    Ref.push_back(OnObject ? ObjectRef() : 0);
    Up.push_back(0);
    if (Ok) {
      Viable.push_back(F);
      Ranks.push_back(std::move(Rank));
      Refs.push_back(std::move(Ref));
      Ups.push_back(std::move(Up));
    } else {
      Misfits.push_back({Misfit, Args[First + Misfit]});
    }
  }
  if (Viable.empty()) {
    // Each candidate with the argument it does not take, as clang says:
    // "candidate: 'f(int32_t)': argument 1 has type 'Point', which does
    // not convert to 'int32_t'".
    error(Site.Loc, Site.NoMatch, Site.Range);
    for (size_t I = 0; I != Fitting.size(); ++I) {
      const FunctionDecl *F = Fitting[I];
      auto [Param, Arg] = Misfits[I];
      size_t Shown = Param + 1 + (Site.HasObject && !Site.OperatorCall ? 0
                                                                  : ObjectArgs(F));
      std::string Given =
          isIntegerLiteralForm(Arg) || !typeOf(Arg)
              ? std::string("is an integer literal")
              : "has type '" + toString(typeOf(Arg).withoutConst()) + "'";
      std::string Which =
          (Site.OperatorCall ? "operand " : "argument ") +
          llvm::utostr(Shown - (Site.Object && F->isExplicitObject()));
      if (Site.Object && F->isExplicitObject() && Param == 0)
        Which = "the object";
      note(F->getNameLoc(),
           "candidate: '" + describeFunction(F) + "': " + Which + " " + Given +
               ", which does not convert to '" +
               toString(F->getParams()[Param]->getType()) + "'");
    }
    for (const auto &[F, Why] : Refused)
      note(F->getNameLoc(), "this member function is not a candidate: its "
                            "constraint is not satisfied: " + Why);
    for (const auto &[Loc, Message] : Site.Notes)
      note(Loc, Message);
    return nullptr;
  }
  // The best candidate is at least as good as every other one on every
  // argument, and better on at least one.
  for (size_t I = 0; I != Viable.size() && !Best; ++I) {
    bool BeatsAll = true;
    for (size_t J = 0; J != Viable.size() && BeatsAll; ++J) {
      if (I == J)
        continue;
      bool NeverWorse = true, OnceBetter = false;
      for (size_t K = 0; K != Ranks[I].size(); ++K) {
        int Mine = Ranks[I][K], Other = Ranks[J][K];
        // To the nearer base: f(Circle&) over f(Shape&) for a Square. This
        // comes before what the references are (C++ [over.ics.rank]/4.4
        // before 3.2.3 and 3.2.6): f(const Circle&) over f(Shape&&).
        if (Mine == Other && Ups[I][K] && Ups[J][K] && Ups[I][K] != Ups[J][K]) {
          Mine = Ups[I][K];
          Other = Ups[J][K];
        } else if (Mine == Other && Refs[I][K] && Refs[J][K]) {
          Mine = Refs[I][K];
          Other = Refs[J][K];
        }
        NeverWorse &= Mine <= Other;
        OnceBetter |= Mine < Other;
      }
      if (NeverWorse && !OnceBetter)
        OnceBetter = winsTie(Viable[I], Viable[J]);
      BeatsAll = NeverWorse && OnceBetter;
    }
    if (BeatsAll)
      Best = Viable[I];
  }
  if (!Best) {
    error(Site.Loc, Site.Ambiguous, Site.Range);
    NoteCandidates(Viable);
    return nullptr;
  }
  size_t First = ObjectArgs(Best);
  for (size_t I = 0; I != ArgParams(Best); ++I) {
    Expr *Converted =
        convertTo(Args[First + I], Best->getParams()[I]->getType(),
                  ConversionSite::Argument);
    if (!Converted)
      return nullptr;
  }
  return WithDefaults(Best);
}

bool Sema::winsTie(const FunctionDecl *A, const FunctionDecl *B) {
  const TemplateDecl *TA = A->getTemplate(), *TB = B->getTemplate();
  if (TA && TB && TA != TB)
    return compareSpecialization(TA, TB) < 0 ||
           (haveSameSignature(TA, TB) && compareConstraints(TA, TB) < 0);
  if (!TA && !TB)
    return haveSameParams(A, B) && A->isConst() == B->isConst() &&
           A->getRefQualifier() == B->getRefQualifier() &&
           compareConstraints(A, B) < 0;
  return TB && !TA;
}

const FunctionDecl *
Sema::resolveOperator(llvm::StringRef Spelling, llvm::ArrayRef<Expr *> Operands,
                      llvm::SMLoc OpLoc, llvm::SMRange Range,
                      unsigned MarkerParams,
                      llvm::ArrayRef<FunctionDecl *> Extra,
                      llvm::StringRef Written) {
  std::string Name = ("operator" + Spelling).str();
  llvm::SmallVector<FunctionDecl *, 4> Candidates(Extra.begin(), Extra.end());
  QualType Object = typeOf(Operands[0]); // null for an integer literal
  const RecordDecl *R =
      Object && Object->isRecord() ? Object->getRecordDecl() : nullptr;
  if (R)
    collectMethods(R, Name, Candidates);
  // A member template, "template<typename U> bool operator==(const U&)",
  // takes the operands after the first, which is its object.
  // Also a base's, as for the member functions above.
  llvm::SmallVector<TemplateDecl *, 2> MemberTemplates;
  if (R)
    memberOverloads(memberScope(R, Name), Name, nullptr, &MemberTemplates);
  // The non-member ones are found through the operands, not through the
  // module the expression is written in: an operator function is written
  // in the module of a class that its parameters are made of, so those
  // modules are where the ones for these operands can be. "a + b" then
  // means the same wherever it is written, a template included.
  llvm::SmallVector<const ModuleDecl *, 4> Modules;
  for (Expr *Operand : Operands)
    forEachUserTypeIn(typeOf(Operand),
                      [&](const ModuleDecl *Home, llvm::StringRef) {
                        if (!llvm::is_contained(Modules, Home))
                          Modules.push_back(Home);
                        return false;
                      });
  const Decl *Hidden = nullptr;
  std::vector<std::pair<llvm::SMLoc, std::string>> Notes;
  // For the templates an integer literal is checked on its own; it goes
  // back to having no type afterwards, as in a call (spec §8.6).
  llvm::SmallVector<Expr *, 2> CheckedHere;
  struct Forget {
    Sema &S;
    llvm::SmallVector<Expr *, 2> &Args;
    ~Forget() {
      for (Expr *Arg : Args)
        S.forgetLiteralType(Arg);
    }
  };
  {
  // Before the candidates are compared: that is where a literal takes the
  // type of its parameter.
  Forget ForgetLiterals{*this, CheckedHere};
  auto TryTemplate = [&](const TemplateDecl *T,
                         llvm::ArrayRef<Expr *> Args) -> bool {
    for (Expr *Operand : Operands)
      if (!typeOf(Operand)) {
        if (!checkExpr(Operand))
          return false;
        CheckedHere.push_back(Operand);
      }
    TemplateCall Call;
    Call.NameLoc = Call.Loc = OpLoc;
    Call.NameRange = Call.Range = Range;
    Call.Args = Args;
    Call.MarkerParams = MarkerParams;
    llvm::SmallVector<TemplateArg, 2> TArgs;
    DeductionFailure Failure;
    if (!findCallTemplateArgs(T, Call, /*Quiet=*/true, TArgs, Failure)) {
      if (Failure.Reported)
        return false;
      Notes.push_back(
          {T->getNameLoc(),
           "this template is not a candidate: " +
               llvm::StringRef(Failure.Message).split(';').first.str()});
      return true;
    }
    FunctionDecl *F = instantiateFunction(T, TArgs, OpLoc);
    if (!F)
      return false;
    Candidates.push_back(F);
    return true;
  };
  for (const TemplateDecl *T : MemberTemplates)
    if (!TryTemplate(T, cast<FunctionDecl>(T->getPattern())->isExplicitObject()
                            ? Operands
                            : Operands.drop_front()))
      return nullptr;
  for (const ModuleDecl *Mod : Modules) {
    // Also when there is none: one declared later would be a candidate.
    if (Deps)
      noteName(Mod, Deps->save(Name));
    askFunctions(Mod, Name);
    if (auto It = Mod->Functions.find(Name); It != Mod->Functions.end())
      for (FunctionDecl *F : It->second) {
        if (Mod == CurModule || F->getCanonical()->isExported())
          Candidates.push_back(F);
        else if (!Hidden)
          Hidden = F;
      }
    auto It = Mod->FunctionTemplates.find(Name);
    if (It == Mod->FunctionTemplates.end())
      continue;
    for (TemplateDecl *T : It->second) {
      if (Mod != CurModule && !T->isExported()) {
        if (!Hidden)
          Hidden = T;
        continue;
      }
      if (!TryTemplate(T, Operands))
        return nullptr;
    }
  }
  // "friend bool operator==(const P&, const P&) { ... }" in the class of
  // an operand, and the friend templates defined there.
  llvm::SmallVector<TemplateDecl *, 2> FriendTemplates;
  collectHiddenFriends(Name, Operands, Candidates, &FriendTemplates);
  for (const TemplateDecl *T : FriendTemplates)
    if (!TryTemplate(T, Operands))
      return nullptr;
  }

  if (Candidates.empty()) {
    for (Expr *Operand : Operands)
      if (!typeOf(Operand) && !checkExpr(Operand))
        return nullptr;
    if (Hidden) {
      error(OpLoc,
            "'" + Name + "' is not exported from module '" +
                Hidden->getModule()->getName() +
                "'; only declarations marked 'export' can be used from "
                "another module",
            Range);
      note(Hidden->getNameLoc(), "'" + Name + "' is declared here");
      return nullptr;
    }
    auto NoteTemplates = [&] {
      for (const auto &[Loc, Message] : Notes)
        note(Loc, Message);
    };
    auto TypeOf = [&](unsigned I) {
      return "'" + toString(typeOf(Operands[I]).withoutConst()) + "'";
    };
    if (Spelling == "[]")
      error(Operands[0]->getLoc(),
            "cannot index a value of type " + TypeOf(0) + ": '" +
                R->getName() + "' has no 'operator[]'",
            Operands[0]->getRange());
    else if (Operands.size() == 1)
      error(OpLoc,
            "operator '" + Spelling + "' cannot be applied to " + TypeOf(0) +
                ": no '" + Name + "' is declared for it",
            Operands[0]->getRange());
    else if (!Written.empty()) // "a < b", which asks operator<=>
      error(OpLoc,
            "operator '" + Written + "' cannot be applied to " + TypeOf(0) +
                " and " + TypeOf(1) + ": '" + Written + "' is worked out "
                "from '" + Name + "', and none is declared for them",
            {Operands[0]->getRange(), Operands[1]->getRange()});
    else
      error(OpLoc,
            "operator '" + Spelling + "' cannot be applied to " + TypeOf(0) +
                " and " + TypeOf(1) + ": no '" + Name +
                "' is declared for them",
            {Operands[0]->getRange(), Operands[1]->getRange()});
    NoteTemplates();
    return nullptr;
  }

  CallSite Site;
  Site.Loc = Site.NameLoc = OpLoc;
  Site.Range = Range;
  Site.ObjectRange = Operands[0]->getRange();
  Site.Name = "'" + Name + "'";
  Site.NoMatch = "no '" + Name + "' accepts these operands";
  Site.Ambiguous = "this use of operator '" + Spelling.str() +
                   "' is ambiguous: more than one '" + Name +
                   "' fits equally well";
  Site.OperatorCall = true;
  Site.ObjectIsConst = R && Object.isConst();
  Site.ObjectIsRValue = R && !isLValue(Operands[0]);
  Site.MarkerParams = MarkerParams;
  Site.Notes = std::move(Notes);
  FunctionDecl *F = resolveOverload(Candidates, Operands, Site);
  if (!F)
    return nullptr;
  if (F->isMethod() || F->isStatic() || F->isExplicitObject()) {
    MemberAccess Named = accessViaUsing(R, F, F->getParent());
    if (!checkMemberAccess(Named.Class, F, Named.Access, OpLoc, nullptr,
                           Named.Via))
      return nullptr;
  }
  return F;
}

QualType Sema::setCallResult(Expr *E, const FunctionDecl *F) {
  // "auto f()": what the call gives is known once the body is checked.
  if (!requireReturnType(const_cast<FunctionDecl *>(F), E->getLoc(),
                         E->getRange()))
    return {};
  // The function is used where the call is, as clang says (spec §10):
  // the member name of "o.f()", the '(' of "o()", the start of the rest.
  // The arguments were checked after that place.
  if (auto *Call = dyn_cast<CallExpr>(E)) {
    QualType CalleeTy = typeOf(ignoreParens(Call->getCallee()));
    UseLoc = Call->getSiteLoc(F->getOperatorSpelling() == "()" && CalleeTy &&
                              CalleeTy->isRecord());
  }
  markUsed(F);
  // A call to a function returning "T&" names the object referred to.
  QualType Ret = F->getReturnType();
  if (Ret->isReference()) {
    setType(E, Ret->getReferent(), /*IsLValue=*/!Ret->isRValueReference());
    if (Ret->isRValueReference())
      setXValue(E); // an rvalue that names an existing object
  } else {
    setType(E, Ret.withoutConst());
  }
  // A consteval function: the call is computed here.
  checkImmediateCall(E, F, Ret->isReference() ? Ret : typeOf(E));
  return typeOf(E);
}

QualType Sema::listConstructorElement(const FunctionDecl *C) const {
  if (!C->getReturnType() || !C->takesOneArgument() ||
      !C->getParams()[0]->getType())
    return {};
  QualType P = C->getParams()[0]->getType();
  // By value, as in C++'s own classes, or by "const&" or "&&"; a list
  // that can be changed is not something "{...}" gives.
  if (P->isReference() && !P->isRValueReference() &&
      !P->getReferent().isConst())
    return {};
  P = P.getNonReferenceType();
  if (stdTemplateName(P) != "initializer_list")
    return {};
  llvm::ArrayRef<TemplateArg> Args = P->getRecordDecl()->getTemplateArgs();
  return Args.size() == 1 && !Args[0].IsValue ? Args[0].Ty : QualType();
}

QualType Sema::rangeListType(InitListExpr *List, const VarDecl *LoopVar) {
  const ModuleDecl *Std = importedStd();
  if (!Std) {
    error(List->getLoc(),
          "a loop over '{...}' goes over a 'std::initializer_list', and this "
          "file does not import 'std'; add 'import std;' at the top of the "
          "file",
          List->getRange());
    return {};
  }
  noteName(Std, "initializer_list");
  const auto *Template = llvm::dyn_cast_if_present<TemplateDecl>(
      Std->Names.lookup("initializer_list"));
  if (!Template) {
    error(List->getLoc(), "the standard library has no 'initializer_list'",
          List->getRange());
    return {};
  }
  if (!expandArgs(List, List->getArgs()))
    return {};
  llvm::ArrayRef<Expr *> Elems = argsOf(List);
  QualType Elem;
  const Expr *First = nullptr;
  bool Valid = true;
  auto Take = [&](Expr *E, QualType Ty) {
    if (!Ty) {
      Valid = false;
      return;
    }
    Ty = Ty.withoutConst();
    if (Elem && Ty != Elem) {
      error(E->getLoc(),
            "the elements of a loop over '{...}' have one type, and this one "
            "is of type '" + toString(Ty) + "', not '" + toString(Elem) + "'",
            E->getRange());
      note(First->getLoc(), "the first one is here");
      Valid = false;
    } else if (!Elem) {
      Elem = Ty;
      First = E;
    }
  };
  for (Expr *E : Elems) {
    if (const auto *Inner = dyn_cast<InitListExpr>(E);
        Inner && Inner->isBracedList()) {
      error(E->getLoc(), "'{...}' does not say what it creates; write its "
                         "type in front of it, 'T{...}'",
            E->getRange());
      Valid = false;
    } else if (!hasLiteralType(E)) {
      Take(E, checkExpr(E));
    }
  }
  if (!Valid)
    return {};
  if (!Elem || !Elem->isInteger()) {
    // Only literals, or nothing at all: the loop variable decides.
    const TypeRepr *Written = LoopVar->getTypeRepr();
    while (const auto *Ref = dyn_cast<ReferenceTypeRepr>(Written))
      Written = Ref->getReferent();
    QualType Var;
    if (const auto *B = dyn_cast<BuiltinTypeRepr>(Written);
        B && B->getBuiltinKind() != BuiltinTypeKind::Auto)
      Var = Ctx.getBuiltinType(B->getBuiltinKind());
    else if (isa<NamedTypeRepr>(Written)) // "T", an alias
      Var = resolveType(const_cast<TypeRepr *>(Written));
    if (Var)
      Var = Var.getNonReferenceType().withoutConst();
    if (Var && !Var->isInteger())
      Var = {};
    for (Expr *E : Elems)
      if (hasLiteralType(E))
        Take(E, checkExpr(E, Var));
    if (!Valid)
      return {};
  }
  if (!Elem || Elem->isVoid() || Elem->isNullPtr()) {
    error(List->getLoc(),
          Elem ? "a loop cannot go over values of type '" + toString(Elem) +
                     "'"
               : "a loop over '{}' has no elements to take a type from",
          List->getRange());
    return {};
  }
  TemplateArg Arg;
  Arg.Ty = Elem;
  return instantiateClass(Template, Ctx.copyArray(llvm::ArrayRef(Arg)),
                          List->getLoc());
}

QualType Sema::checkBracedList(InitListExpr *E, QualType Hint) {
  setType(E, {});
  bool Valid = expandArgs(E, E->getArgs());
  llvm::ArrayRef<Expr *> Elems = Valid ? argsOf(E) : E->getArgs();
  auto Fail = [&] {
    // The elements are checked anyway, for their own errors.
    for (Expr *Elem : Elems)
      if (!typeOf(Elem) && !isa<InitListExpr>(Elem))
        checkStandalone(Elem);
    return QualType();
  };
  if (!Valid)
    return Fail();
  QualType Ty = Hint ? Hint.getNonReferenceType().withoutConst() : QualType();
  if (!Ty) {
    error(E->getLoc(),
          "'{...}' does not say what it creates; it is written after '=' "
          "in a declaration whose type is given: 'T x = {...};'",
          E->getRange());
    return Fail();
  }
  requireComplete(Ty, nullptr);

  // "std::array<int32_t, 3> a = {1, 2, 3};" gives the elements their
  // values, as "a{1, 2, 3}" does (spec §3.2 ③).
  if (const RecordDecl *R = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
      R && !R->hasConstructors() && R->getArrayStorage()) {
    QualType Elem = getBaseElementType(R->getArrayStorage()->getType());
    for (Expr *Arg : Elems)
      if (isUntypedList(Arg))
        Valid &= !checkNestedList(cast<InitListExpr>(Arg), Elem).isNull();
    if (!Valid)
      return {};
    setType(E, Ty);
    return checkInitList(E);
  }

  ListInit Info;
  if (stdTemplateName(Ty) == "initializer_list") {
    // "std::initializer_list<int32_t> l = {1, 2};" is the list itself.
    Info.ListTy = Ty;
  } else {
    const RecordDecl *R = Ty->isRecord() ? Ty->getRecordDecl() : nullptr;
    llvm::SmallVector<const FunctionDecl *, 2> Found;
    if (R)
      for (const FunctionDecl *C : R->getConstructors())
        if (listConstructorElement(C))
          Found.push_back(C);
    std::string Name = "'" + toString(Ty) + "'";
    if (Found.empty()) {
      error(E->getLoc(),
            R ? Name + " has no constructor that takes a "
                       "'std::initializer_list', which is the only kind "
                       "'= {...}' calls (spec §3.2); write 'x{...}' to call "
                       "another constructor, or to give the members of a "
                       "class without constructors their values"
              : "a value of type " + Name + " is not created from a list; "
                "write '= value'",
            E->getRange());
      return Fail();
    }
    if (Found.size() > 1) {
      // As in C++, the list fits a constructor as well as its worst
      // element fits the element type. An element written "{...}" fits
      // any. The element types are found out first, without the type of
      // the elements to go by; a literal goes back to having none after.
      llvm::SmallVector<Expr *, 8> CheckedHere;
      for (Expr *Elem : Elems)
        if (!isa<InitListExpr>(Elem) && !typeOf(Elem)) {
          if (!checkExpr(Elem))
            return Fail();
          CheckedHere.push_back(Elem);
        }
      llvm::SmallVector<const FunctionDecl *, 2> Best;
      int BestRank = -1;
      for (const FunctionDecl *C : Found) {
        QualType Elem = listConstructorElement(C);
        int Worst = 0;
        for (Expr *Arg : Elems)
          if (!isa<InitListExpr>(Arg))
            Worst = conversionRank(Arg, Elem) < 0
                        ? -1
                        : std::max(Worst, conversionRank(Arg, Elem));
        if (Worst < 0)
          continue;
        if (Best.empty() || Worst < BestRank) {
          Best.assign({C});
          BestRank = Worst;
        } else if (Worst == BestRank) {
          Best.push_back(C);
        }
      }
      for (Expr *Arg : CheckedHere)
        forgetLiteralType(Arg);
      if (Best.size() != 1) {
        error(E->getLoc(),
              Best.empty() ? "no constructor of " + Name + " that takes a "
                             "'std::initializer_list' accepts these elements"
                           : "this list fits more than one constructor of " +
                                 Name + " that takes a "
                                 "'std::initializer_list' equally well",
              E->getRange());
        for (const FunctionDecl *C : Best.empty() ? Found : Best)
          note(C->getNameLoc(), "candidate: '" + describeFunction(C) + "'");
        return Fail();
      }
      Found.assign({Best[0]});
    }
    Info.Ctor = Found[0];
    if (std::string Why; !checkMemberConstraint(Info.Ctor, &Why)) {
      error(E->getLoc(),
            "the constructor of " + Name + " that takes a "
            "'std::initializer_list' cannot be called: its constraint is not "
            "satisfied: " + Why,
            E->getRange());
      note(Info.Ctor->getNameLoc(), "it is declared here");
      return Fail();
    }
    if (!checkMemberAccess(R, Info.Ctor, Info.Ctor->getAccess(), E->getLoc()))
      return Fail();
    Info.ListTy = Info.Ctor->getParams()[0]->getType().getNonReferenceType()
                      .withoutConst();
  }

  // The class is the library's, and the compiler fills in its members:
  // where the first element is, and how many there are.
  const RecordDecl *List = Info.ListTy->getRecordDecl();
  llvm::ArrayRef<TemplateArg> ListArgs = List->getTemplateArgs();
  llvm::ArrayRef<FieldDecl *> Fields = List->getFields();
  if (ListArgs.size() != 1 || Fields.size() != 2 || !Fields[0]->getType() ||
      !Fields[0]->getType()->isPointer() || !Fields[1]->getType() ||
      Fields[1]->getType().getType() !=
          Ctx.getBuiltinType(BuiltinTypeKind::Size).getType()) {
    error(E->getLoc(), "'std::initializer_list' is not the class this "
                       "compiler expects: a pointer to the first element and "
                       "a 'size_t' count",
          E->getRange());
    return Fail();
  }
  Info.ElemTy = ListArgs[0].Ty;

  // Each element is created as by "Elem e = value;", or from what it holds
  // for one written "{...}".
  for (Expr *Elem : Elems) {
    if (isUntypedList(Elem)) {
      Valid &=
          !checkNestedList(cast<InitListExpr>(Elem), Info.ElemTy).isNull();
      continue;
    }
    if (!checkExpr(Elem, Info.ElemTy) ||
        !convertTo(Elem, Info.ElemTy, ConversionSite::Initialization))
      Valid = false;
  }
  if (!Valid)
    return {};
  // "T(std::initializer_list<U> l, C c = C{})": the rest are defaults.
  if (Info.Ctor && !checkDefaultArgs(Info.Ctor, 1, E->getLoc()))
    return {};
  if (!checkDestroy(Info.ElemTy, E->getLoc(), E->getRange()))
    return {};
  markDestroyUsed(Info.ElemTy);
  if (Info.Ctor)
    markUsed(Info.Ctor);
  Body->setListInit(E, Info);
  setType(E, Info.Ctor ? Ty : Info.ListTy);
  if (Info.Ctor)
    checkImmediateCall(E, Info.Ctor, Ty);
  return typeOf(E);
}

/// Whether F takes one argument, an object of class R: "R(R&)", "R(const
/// R&)", "R(R&&)" or "R(R)".
static bool isOwnClassParam(const FunctionDecl *F, const RecordDecl *R) {
  if (!F->takesOneArgument() || !F->getParams()[0]->getType())
    return false;
  QualType P = F->getParams()[0]->getType().getNonReferenceType();
  return P->isRecord() && P->getRecordDecl() == R;
}

bool Sema::checkConstructorCall(InitListExpr *E, const RecordDecl *R) {
  llvm::ArrayRef<Expr *> Args = argsOf(E);
  if (!checkSettled(R, E->getLoc(), E->getRange()))
    return false;
  llvm::ArrayRef<FunctionDecl *> Ctors = R->getConstructors();
  llvm::ArrayRef<TemplateDecl *> Templates = R->getConstructorTemplates();

  CallSite Site;
  Site.Loc = E->getLoc();
  Site.Range = E->getRange();
  Site.Name = "'" + R->getName().str() + "'";
  Site.NoMatch =
      "no constructor of '" + R->getName().str() + "' accepts these arguments";
  Site.Ambiguous = "this call to a constructor of '" + R->getName().str() +
                   "' is ambiguous: more than one fits equally well";

  // Without templates, constructors with the wrong number of parameters
  // are set aside here, to say something more useful than "no overload".
  // With them, that is only known once each template has been tried.
  llvm::SmallVector<FunctionDecl *, 4> Candidates;
  bool AnyBroken = false;
  for (FunctionDecl *C : Ctors) {
    if (!C->getReturnType())
      AnyBroken = true;
    else if ((Args.size() >= C->getMinArgs() &&
              Args.size() <= C->getParams().size()) ||
             !Templates.empty())
      Candidates.push_back(C);
  }
  // "T{other}" copies or moves. The constructors the compiler declared
  // are not in the list above.
  if (Args.size() == 1)
    for (FunctionDecl *C : {R->getCopyConstructor(), R->getMoveConstructor()})
      if (C && C->isImplicit())
        Candidates.push_back(C);
  if (!Templates.empty()) {
    TemplateCall Call;
    Call.NameLoc = Call.Loc = E->getLoc();
    Call.NameRange = Call.Range = E->getRange();
    Call.Args = Args;
    llvm::SmallVector<FunctionDecl *, 4> Found;
    if (!chooseCallCandidates(Templates, Candidates, Call, Found, Site))
      return false;
    // Copying or moving an object of the class is what its copy and move
    // constructors do, also where a template would take the object: the
    // C++ rule that lets "template<typename U> T(U&&)" take a T& before
    // T(const T&) is not followed (spec §8.6).
    Candidates.clear();
    for (FunctionDecl *F : Found)
      if (!F->getTemplate() || !isOwnClassParam(F, R))
        Candidates.push_back(F);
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
      for (const FunctionDecl *C : Ctors)
        if (C->getReturnType() && !C->isImplicit())
          note(C->getNameLoc(), "candidate: '" + describeFunction(C) + "'");
      if (!Args.empty() && takesList(R->getType()))
        note(E->getLoc(), "for a '" + toString(R->getType()) +
                              "' of these elements write '" +
                              toString(R->getType()) + "{{...}}' or "
                              "'x = {...}'");
      // "Agg{base, 1}" where Agg would be an aggregate in C++ but for its
      // virtual base.
      if (R->hasVirtualBases() && llvm::none_of(Ctors, [](const FunctionDecl *C) {
            return !C->isImplicit();
          }))
        note(R->getNameLoc(),
             "'" + R->getName() + "' has a virtual base, so it is not an "
             "aggregate: its members are not given one by one, and only "
             "constructors make its objects (spec §5.7)");
    }
    for (Expr *Arg : Args)
      checkExpr(Arg);
    return false;
  }

  FunctionDecl *Best = resolveOverload(
      Candidates, Args,
      Site);
  if (!Best)
    return false;

  // A protected one is for making the R in an object of a derived class:
  // the initializer list of its constructor, not "R r{...}" in its body.
  if (!isAccessibleHere(R, Best->getAccess(), R) &&
      !(Best->getAccess() == AccessSpecifier::Protected && E == BaseInit)) {
    error(E->getLoc(),
          llvm::Twine("this constructor of '") + R->getName() + "' is " +
              (Best->getAccess() == AccessSpecifier::Private ? "private"
                                                             : "protected"),
          E->getRange());
    note(Best->getNameLoc(), "it is declared here");
    return false;
  }
  setTarget(E, Best);
  markUsed(Best);
  return true;
}

//===--- Members used before they are made --------------------------------===//

Sema::EarlyUseScope::EarlyUseScope(Sema &S, const RecordDecl *R,
                                   const FieldDecl *Made)
    : S(S), Made(Made), OuterClass(S.MakingClass), OuterFirst(S.FirstUnmade),
      OuterUses(std::move(S.EarlyUses)), OuterNotReads(std::move(S.NotReads)) {
  S.EarlyUses.clear();
  S.NotReads.clear();
  S.MakingClass = R;
  // A union has none of its members before it is given one; a base and
  // the constructor a delegating one hands the object to come before
  // every member.
  S.FirstUnmade = Made && !R->isUnion() && Made->getParent() == R &&
                          !Made->isBase()
                      ? Made->getIndex()
                      : 0;
}

Sema::EarlyUseScope::~EarlyUseScope() {
  llvm::SmallPtrSet<const FieldDecl *, 2> Reported;
  for (auto [E, F] : S.EarlyUses) {
    if (S.NotReads.count(E) || !Reported.insert(F).second)
      continue;
    std::string Name = "'" + F->getName().str() + "'";
    std::string Why;
    if (F == Made)
      Why = Name + " is read in its own initializer, before it has a value";
    else if (!Made)
      Why = Name + " is read before it has a value: the constructor the "
                   "object is handed to has not made it yet";
    else if (Made->isBase())
      Why = Name + " is read before it has a value: the " +
            S.describeField(Made) + " is made first, before every member";
    else if (S.MakingClass->isUnion())
      Why = Name + " is read, but the union does not hold it: it is being "
                   "given '" + Made->getName().str() + "'";
    else
      Why = Name + " is read before it has a value: members are made in the "
                   "order they are declared, and " + Name + " comes after '" +
            Made->getName().str() + "'";
    S.error(E->getLoc(), Why, E->getRange());
    if (F != Made)
      S.note(F->getLoc(), Name + " is declared here");
  }
  S.MakingClass = OuterClass;
  S.FirstUnmade = OuterFirst;
  S.EarlyUses = std::move(OuterUses);
  S.NotReads = std::move(OuterNotReads);
}

void Sema::noteMemberUse(const Expr *E, const FieldDecl *F) {
  if (!MakingClass || Unevaluated || F->getParent() != MakingClass ||
      F->getIndex() < FirstUnmade)
    return;
  EarlyUses.push_back({E, F});
}

void Sema::noteNotRead(const Expr *E) {
  if (!MakingClass || EarlyUses.empty())
    return;
  // "&m.part" takes the address of a part of m, which reads nothing.
  E = ignoreParens(const_cast<Expr *>(E));
  while (const auto *M = dyn_cast<MemberExpr>(E)) {
    if (M->isArrow() && isa<ThisExpr>(ignoreParens(M->getBase())))
      break; // "this->m" itself
    if (M->isArrow())
      return;
    E = ignoreParens(M->getBase());
  }
  NotReads.insert(E);
}
