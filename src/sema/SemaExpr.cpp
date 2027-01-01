#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "basic/LibraryNames.h"
#include "lex/Lexer.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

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

bool Sema::isSameButForConst(QualType A, QualType B) {
  while (A->isPointer() && B->isPointer()) {
    A = A->getPointee();
    B = B->getPointee();
  }
  return A.getType() == B.getType();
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
    if (std::string Dropped =
            whyDropped(R, /*Assignment=*/false, Source == InitSource::Move);
        !Dropped.empty()) {
      Why = std::move(Dropped);
    } else if (R->hasUserSpecialMember()) {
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
    if (Source == InitSource::Copy && !T.isConst() && R->canMove() &&
        !llvm::StringRef(Why).contains("std::move("))
      Why += "; write 'std::move(...)' to give its value up";
    error(Loc,
          llvm::Twine("cannot ") + Action + " an object of type '" +
              toString(T.withoutConst()) + "' because " + Why,
          Range);
    return false;
  }
  if (!isAccessibleHere(R, Ctor->getAccess(), R, R)) {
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

llvm::StringRef Sema::nameInStd(const RecordDecl *R) {
  const Decl *D = R;
  if (const TemplateDecl *Template = R->getTemplate())
    D = Template;
  if (!D->getModule() || D->getModule()->getNamespace() != "std")
    return {};
  return R->getTemplate() ? R->getTemplate()->getName() : R->getName();
}

std::string Sema::insteadOfMember(const RecordDecl *R, llvm::StringRef Name) {
  llvm::StringRef Class = nameInStd(R);
  return Class.empty() ? std::string() : insteadOfStdMember(Class, Name);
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
  // An expected<void, E> has nothing to give but the error.
  bool Nothing = ValueRef->isVoid();
  if ((!ValueRef->isReference() && !Nothing) ||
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
    else if (Result && hasPlaceholder(Result))
      Msg +=
          "the return type cannot be left to be worked out: write " + Needed +
          (CurFunction->isInClosure() ? " after '->'" : " instead of 'auto'");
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
  }
  if (Broken)
    return false;
  Info.ResultTy = Result;
  Info.ValueTy = Nothing ? ValueRef : ValueRef->getReferent();
  Info.Moves = Move;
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
  for (const FunctionDecl *Ctor : R->getUsableConstructors()) {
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

bool Sema::rejectDeleted(const FunctionDecl *F, llvm::SMLoc Loc,
                         llvm::SMRange Range) {
  settleComparison(F);
  if (!F->isDeleted())
    return false;
  // "= default" that cannot be: hasComparison reports it where it stands.
  if (!Trap && !Held && F->isDefaultedComparison() &&
      !F->isImpliedComparison() && !F->getParent()->isTemplated()) {
    markBroken();
    return true;
  }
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
         (F->isImpliedComparison()
              ? llvm::Twine("it comes with this 'operator<=>', and the "
                            "compiler cannot write it ")
              : llvm::Twine("it is '= default' here, and the compiler cannot "
                            "write it ")) +
             (It == WhyDeleted.end() ? "for these template arguments"
                                     : "because " + It->second));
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
  if (Mod && !checkExported(Mod, T, E->getName(), E->getRange()))
    return nullptr;
  if (E->getQualifier().empty() &&
      (!isUsedNameUnambiguous(D, E->getName(), E->getRange()) ||
       !isMemberNameUnambiguous(D, E->getName(), E->getLoc()) ||
       !checkTypeNameAccess(T, E->getLoc())))
    return nullptr;
  return templateVariable(T, E);
}

template <typename ExprT>
VarDecl *Sema::templateVariable(const TemplateDecl *T, const ExprT *E) {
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

template VarDecl *Sema::templateVariable(const TemplateDecl *,
                                         const EnumeratorExpr *);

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
  N.Written = E->getTemplateArgs();
  // "f<int32_t>" is only ever made from a template.
  auto Take = [&](const FunctionSet &Fns) {
    if (!E->hasTemplateArgs())
      llvm::append_range(N.Functions, Fns.Functions);
    llvm::append_range(N.Templates, Fns.Templates);
    return !N.Functions.empty() || !N.Templates.empty();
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
      if (!checkExported(Mod, V, E->getName(), E->getRange()))
        return false;
      return checkGlobal(V, E->getLoc()) && N.is(V, V->getType());
    }
    FunctionSet Fns;
    findFunctions(Mod, E->getName(), /*All=*/true, Fns);
    return Take(Fns) ||
           lookupModuleFunctions(Mod, E->getName(), E->getRange(), N.Functions);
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
  if (!isUsedNameUnambiguous(D, E->getName(), E->getRange()))
    return false;
  if (!D) {
    reportUndeclared(E->getName(), E->getRange());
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
    return N.is(D,
                Name->isGuessed() ? QualType() : Name->getParent()->getType());
  if (auto *V = dyn_cast<VarDecl>(D); V && V->isGlobal())
    return checkGlobal(V, E->getLoc()) && N.is(D, V->getType());
  if (const auto *V = dyn_cast<VarDecl>(D)) {
    // The value of a constant is no use of the variable.
    if (!Unevaluated && DefaultArgOf && V->isStaticLocal() &&
        !currentClosure() && (E->isAddressOperand() || !localConstant(V))) {
      error(E->getLoc(),
            "'" + V->getName() +
                "' is a variable of the function around; a "
                "default argument cannot use one, as in C++. The body of the "
                "function it belongs to can",
            E->getRange());
      note(V->getNameLoc(), "it is declared here");
      return false;
    }
    return N.is(D, varType(V));
  }
  if (const auto *P = dyn_cast<ParamDecl>(D)) {
    if (!Unevaluated && rejectDefaultArgName(P, P->getName(), E->getRange()))
      return false;
    if (!Unevaluated && OutOfReach.contains(P)) {
      rejectOutOfReach(P, E->getRange());
      return false;
    }
    QualType Ty = P->getType();
    return N.is(D, Ty && ConstCopies.count(P)
                       ? Ty.getNonReferenceType().withConst()
                       : Ty);
  }
  if (const auto *F = dyn_cast<FieldDecl>(D)) {
    // In the type of a member, as in C++: the members before it.
    if (DeclaringField && !CurFunction && UnevaluatedClass &&
        llvm::is_contained(UnevaluatedClass->getFields(), DeclaringField) &&
        F->getOwner() == UnevaluatedClass &&
        F->getOutermost()->getIndex() >= DeclaringField->getIndex()) {
      error(E->getLoc(),
            "'" + F->getName() + "' is declared further down; 'decltype' "
            "can only ask about the members before it",
            E->getRange());
      return false;
    }
    // A member of a base, named on its own, may be private to it.
    if (F->getParent() && !F->getParent()->isClosure() &&
        !checkMemberAccess(F->getOwner(), F, F->getAccess(), E->getLoc(),
                           implicitObjectClass(), implicitObjectClass()))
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
  if (isa<UsingDecl>(D)) {
    error(E->getLoc(),
          "'std::" + E->getName() +
              "' is provided by the compiler; it can "
              "be called, but it is no value",
          E->getRange());
    return false;
  }
  const auto *F = dyn_cast<FunctionDecl>(D);
  const RecordDecl *Owner = F ? F->getParent() : nullptr;
  if (const auto *T = dyn_cast<TemplateDecl>(D);
      T && isa<FunctionDecl>(T->getPattern())) {
    F = cast<FunctionDecl>(T->getPattern());
    Owner = T->getOuterClass();
  }
  if (!F) {
    error(E->getLoc(),
          "'" + E->getName() + "' is a " +
              (isa<TemplateDecl>(D) ? "template" : "type") + ", not a value",
          E->getRange());
    return false;
  }
  // A static member function: a pointer to it, as to any function.
  if (F->isStatic() && Owner && !F->isInClosure()) {
    staticMethods(Owner, E->getName(), E->hasTemplateArgs(), N);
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
  FunctionSet Fns;
  findFunctionsHere(E->getName(), Fns);
  return Take(Fns);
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
  settleComparison(F);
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

bool Sema::usesOperatorFunction(BinaryOp Op, QualType L, QualType R) {
  if (Op == BinaryOp::LogicalAnd || Op == BinaryOp::LogicalOr)
    return false;
  if ((L && L->isRecord()) || (R && R->isRecord()))
    return true;
  if (!(L && L->isEnum()) && !(R && R->isEnum()))
    return false;
  // An enum has the comparisons with itself and nothing else.
  return Op < BinaryOp::Spaceship || Op > BinaryOp::NotEqual || !L || !R ||
         L.withoutConst() != R.withoutConst();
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
  } else if (std::string Dropped =
                 whyDropped(R, /*Assignment=*/true, /*Move=*/true);
             !Dropped.empty()) {
    Why = std::move(Dropped);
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

const RecordDecl *Sema::quietClassOf(EnumeratorExpr *E) {
  // If the type is wrong, checking the expression says so.
  DiagTrap Quiet;
  llvm::SaveAndRestore<DiagTrap *> Trapped(Trap, &Quiet);
  QualType T = resolveType(E->getTypeRepr());
  return T && T->isRecord() ? T->getRecordDecl() : nullptr;
}

bool Sema::namesMemberFunction(EnumeratorExpr *E) {
  const RecordDecl *R = quietClassOf(E);
  return R && hasMemberFunction(memberScope(R, E->getName()), E->getName());
}

bool Sema::namesObjectMember(EnumeratorExpr *E, const RecordDecl *Self) {
  const RecordDecl *R = quietClassOf(E);
  if (!R || (R != Self && !Self->derivesFrom(R)))
    return false;
  R = memberScope(R, E->getName());
  llvm::SmallVector<FunctionDecl *, 4> Functions;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(R, E->getName(), &Functions, &Templates);
  return R->findField(E->getName()) ||
         llvm::any_of(Functions,
                      [](const FunctionDecl *F) { return !F->isStatic(); }) ||
         llvm::any_of(Templates, [](const TemplateDecl *T) {
           return !cast<FunctionDecl>(T->getPattern())->isStatic();
         });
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

bool Sema::isAccessibleHere(const RecordDecl *R, AccessSpecifier Access,
                            const RecordDecl *Naming,
                            const RecordDecl *Object) const {
  // Private and protected members are for the class's own member
  // functions.
  if (Access == AccessSpecifier::Public || isInsideClass(R) ||
      isFriendHere(R))
    return true;
  // Protected: also for the classes derived from R, on objects of their
  // own kind, as in C++. A Circle can use the protected members of the
  // Shape in a Circle, not those of some other Shape.
  if (Access == AccessSpecifier::Protected) {
    auto Derives = [&](const RecordDecl *C) {
      for (; C; C = C->getClassAround())
        if (C != R && C->derivesFrom(R) && (!Object || Object->derivesFrom(C)))
          return true;
      return false;
    };
    const ClosureInfo *Closure = currentClosure();
    if (Derives(currentClass()) || Derives(CurRecord) ||
        (Closure && Derives(Closure->Owner)))
      return true;
    // And for the friends of such a class C, where the member is named in C
    // or a class derived from it ([class.access.base]/5): "d.m" and "D::m",
    // not "Shape::m".
    auto DerivesOfFriend = [&](auto &Self, const RecordDecl *C) -> bool {
      if (!C || C == R || !C->derivesFrom(R))
        return false;
      if (isFriendHere(C) && (!Object || Object->derivesFrom(C)))
        return true;
      return llvm::any_of(C->getBaseFields(), [&](const FieldDecl *F) {
        return Self(Self, RecordDecl::classOf(F));
      });
    };
    if (DerivesOfFriend(DerivesOfFriend, Naming))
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
  for (const RecordDecl *C = R; C; C = C->getClassAround())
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
    if (!Ctor || isAccessibleHere(R, Ctor->getAccess(), R, R))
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
  if (Dtor && !isAccessibleHere(R, Dtor->getAccess(), R, R)) {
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
                             const RecordDecl *Naming, const RecordDecl *Object,
                             const UsingMember *Via) {
  const auto *F = dyn_cast<FunctionDecl>(Member);
  bool PerObject = isa<FieldDecl>(Member) || (F && !F->isStatic());
  if (AnyAccess ||
      isAccessibleHere(R, Access, Naming, PerObject ? Object : nullptr))
    return true;
  // A friend can name private types in its own signature, and which
  // function a friend declaration means depends on the signatures.
  if (const auto *Of = llvm::dyn_cast_if_present<FunctionDecl>(Resolving);
      Of && !FriendsKnown && !Trap && !CurFunction && !Of->isInstantiated()) {
    LaterAccess.push_back(
        {Of, CurRecord, R, Member, Access, UseLoc, Naming, Object, Via});
    return true;
  }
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
                                             const RecordDecl *R,
                                             const RecordDecl *&Through) {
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
    Through = Named;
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
                         const RecordDecl *Naming, const RecordDecl *Object,
                         Named &N) {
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
    return checkMemberAccess(R, V, V->getAccess(), E->getNameLoc(), Naming) &&
           checkGlobal(V, E->getLoc()) && N.is(V, V->getType());
  // "o.size<char>"
  if (const TemplateDecl *T = F ? nullptr : R->findNestedTemplate(E->getName());
      isVariableTemplate(T)) {
    if (!checkMemberAccess(R, T, T->getAccess(), E->getNameLoc(), Naming))
      return false;
    VarDecl *V = templateVariable(T, E);
    return V && N.is(V, V->getType());
  }
  if (!F) {
    // checkCall handles "o.f(x)" itself, so a member function that gets
    // here is being used as a value: a static one is a function like any
    // other, and the object is evaluated all the same.
    askMethods(R, E->getName());
    Named Static;
    staticMethods(R, E->getName(), E->hasTemplateArgs(), Static);
    // Only one function can be meant ([over.over]/1 is about names, "S::h").
    if (!Static.Functions.empty() &&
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
    if (!Static.Functions.empty()) {
      N.Functions = std::move(Static.Functions);
      return true;
    }
    if (hasMemberFunction(R, E->getName()))
      error(E->getNameLoc(), "'" + E->getName() +
                                 "' is a member function; it can only be "
                                 "called");
    else
      error(E->getNameLoc(), "'" + R->getName() + "' has no member named '" +
                                 E->getName() + "'" +
                                 insteadOfMember(R, E->getName()));
    note(R->getNameLoc(), "'" + R->getName() + "' is defined here");
    return false;
  }
  if (!checkMemberAccess(R, F, F->getAccess(), E->getNameLoc(), Naming, Object))
    return false;
  // The storage of std::array: naming it gives only the first element,
  // which is how the library itself gets at the elements.
  if (F->isArray() && !maySeeElements(CurModule)) {
    error(E->getNameLoc(),
          "'" + E->getName() + "' is the storage of '" +
              toString(R->getType()) +
              (F->isLanes() ? "'; use '[]' and 'set', or 'to_array()'"
                            : "'; use 'data()', '[]' or a range-for"),
          E->getRange());
    return false;
  }
  return N.is(F, F->getType());
}

bool Sema::takesList(QualType T) {
  const RecordDecl *R = T && T->isRecord() ? T->getRecordDecl() : nullptr;
  if (!R)
    return false;
  if (!R->hasConstructors())
    return R->getArrayStorage() != nullptr;
  return llvm::any_of(R->getUsableConstructors(), [&](const FunctionDecl *C) {
    return !listConstructorElement(C).isNull();
  });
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
      if (F->isBase())
        continue;
      else if (const RecordDecl *Union = F->getAnonymousUnion())
        Member = Union->findField(D->getName()) ? F : Member;
      else if (F->getName() == D->getName())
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
    if (Member->getAnonymousUnion() && Index < Slots.size() && Slots[Index] &&
        Last->getName() != D->getName()) {
      error(D->getNameLoc(), "a union holds one member at a time, and '" +
                                 Last->getName() + "' is given a value here");
      return false;
    }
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
    // ".i = 1" of an anonymous union is "{.i = 1}" for the union.
    if (Member->getAnonymousUnion()) {
      auto *List = Ctx.create<InitListExpr>(
          nullptr, Ctx.copyArray<Expr *>(llvm::ArrayRef<Expr *>(Arg)),
          D->getRange());
      List->setBracedList();
      Slots[Index] = List;
    }
    Last = D;
  }
  return true;
}

bool Sema::isListable(QualType Ty, llvm::ArrayRef<Expr *> Args,
                      const Expr *E) {
  const RecordDecl *R = Ty->getRecordDecl();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  const FieldDecl *Elements = R->getArrayStorage();
  if (Elements && !Elements->getType())
    return false; // reported where the member is declared
  size_t Slots =
      Elements ? Elements->getType()->getArraySize() : Fields.size();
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
                       const Expr *E) {
  const RecordDecl *R = Ty->getRecordDecl();
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  const FieldDecl *Elements = R->getArrayStorage();
  // Code that runs asks when it is finished (leftOut). A question whether
  // this is valid is never finished, and gets the same answer.
  bool AskDefaults = Unevaluated && R->isInstantiated();
  if (AskDefaults) {
    askDefaultMemberInits(R);
    AskDefaults = R->getCode();
  }
  if (const FieldDecl *F = R->getDefaultUnionMember();
      F && AskDefaults && Args.empty())
    needDefault(R, const_cast<FieldDecl *>(F), E->getLoc());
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
    if (F->getDefaultInit() && AskDefaults)
      needDefault(R, const_cast<FieldDecl *>(F), E->getLoc());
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

bool Sema::winsTie(const FunctionDecl *A, const FunctionDecl *B, size_t GivenA,
                   size_t GivenB) {
  const TemplateDecl *TA = A->getTemplate(), *TB = B->getTemplate();
  if (TA && TB && TA != TB) {
    int Order = compareSpecialization(TA, TB, GivenA, GivenB);
    if (!Order && haveSameSignature(TA, TB))
      Order = compareConstraints(TA, TB);
    // Two ways of making an object, whose class is being worked out.
    if (!Order && TA->getGuideFor() && TB->getGuideFor())
      return TA->getGuideKind() > TB->getGuideKind();
    return Order < 0;
  }
  if (!TA && !TB)
    return haveSameParams(A, B) && A->isConst() == B->isConst() &&
           A->getRefQualifier() == B->getRefQualifier() &&
           compareConstraints(A, B) < 0;
  return TB && !TA;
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
  llvm::ArrayRef<Expr *> Written = List->getArgs();
  if (!expandArgs(Written))
    return {};
  TypedChecker C(*this, typedBody());
  QualType Elem;
  const Expr *First = nullptr;
  bool Valid = true;
  auto Take = [&](const Operand &O) {
    if (!O) {
      Valid = false;
      return;
    }
    QualType Ty = O.type().withoutConst();
    if (Elem && Ty != Elem) {
      error(O.loc(),
            "the elements of a loop over '{...}' have one type, and this one "
            "is of type '" +
                toString(Ty) + "', not '" + toString(Elem) + "'",
            O.range());
      note(First->getLoc(), "the first one is here");
      Valid = false;
    } else if (!Elem) {
      Elem = Ty;
      First = O.Syntax;
    }
  };
  // Numbers made of literals take the type of the others.
  Operands Numbers;
  for (Expr *E : Written) {
    Operand O = C.check(E);
    if (O.K == Operand::List) {
      error(E->getLoc(), "'{...}' does not say what it creates; write its "
                         "type in front of it, 'T{...}'",
            E->getRange());
      Valid = false;
    } else if (O.K == Operand::Number) {
      Numbers.push_back(O);
    } else {
      Take(C.settle(O));
    }
  }
  if (Valid && (!Elem || !Elem->isInteger())) {
    // Only literals, or nothing at all: the loop variable decides.
    const TypeRepr *Repr = LoopVar->getTypeRepr();
    while (const auto *Ref = dyn_cast<ReferenceTypeRepr>(Repr))
      Repr = Ref->getReferent();
    QualType Var;
    if (const auto *B = dyn_cast<BuiltinTypeRepr>(Repr);
        B && B->getBuiltinKind() != BuiltinTypeKind::Auto)
      Var = Ctx.getBuiltinType(B->getBuiltinKind());
    else if (isa<NamedTypeRepr>(Repr)) // "T", an alias
      Var = resolveType(const_cast<TypeRepr *>(Repr));
    if (Var)
      Var = Var.getNonReferenceType().withoutConst();
    if (Var && !Var->isInteger())
      Var = {};
    for (const Operand &O : Numbers)
      Take(C.settle(O, Var));
  }
  // What is wrong with the elements is said once: a list that can be made
  // is checked again as what the loop goes over.
  if (!Valid) {
    C.finish(nullptr);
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
