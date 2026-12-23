//===--- SemaLambda.cpp - Lambdas and their closure types -----------------===//
//
// A lambda is an object of a class made for it, the closure type (spec §6):
// a member for each captured variable, and an operator() whose body is the
// lambda's. The class is made each time the lambda expression is checked,
// which for a lambda in a function template is once per instantiation.
//
// What a lambda captures is settled before its body is checked: the parser
// records the names the body uses that are declared outside it
// (LambdaExpr::getUses), and here they are looked up where the lambda is
// written. That is also what a generic lambda needs, whose body is checked
// only when its operator() is called, with types that are known only then.
//
//===----------------------------------------------------------------------===//

#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

const ClosureInfo *Sema::currentClosure() const {
  const RecordDecl *Class = currentClass();
  return Class ? Class->getClosure() : nullptr;
}

QualType Sema::varType(const VarDecl *V) {
  if (V->isGlobal())
    return V->getType();
  // Only the static ones of an enclosing function are seen in a lambda's
  // body; it captured the others.
  if (V->isStaticLocal())
    if (const ClosureInfo *C = currentClosure()) {
      if (const StaticLocalRef *S = C->findStatic(V))
        return S->Ty;
      if (const BindingInfo *Bound = C->findStaticBinding(V))
        return Bound->Ty;
    }
  return Body->typeOf(V);
}

const FunctionDecl *Sema::outermostFunction() const {
  const FunctionDecl *F = CurFunction;
  while (F && F->isInClosure())
    F = F->getParent()->getClosure()->Enclosing;
  return F;
}

bool Sema::inStaticMember() const {
  const FunctionDecl *F = outermostFunction();
  return F && (F->isStatic() || F->isFriend() || F->isExplicitObject()) &&
         F->getParent();
}

llvm::StringRef Sema::noThisFunction() const {
  const FunctionDecl *F = outermostFunction();
  return F && F->isFriend() ? "a friend function"
         : F && F->isExplicitObject()
             ? "a member function with an explicit object parameter"
             : "a static member function";
}

bool Sema::hasThisOf(const RecordDecl *R) const {
  // 'this' of a derived class is also one of its base.
  if (const ClosureInfo *C = currentClosure())
    return (C->ThisField || (Unevaluated && C->OuterObject)) && C->Owner &&
           C->Owner->derivesFrom(R);
  // The object being created, in a default member initializer.
  if (!CurFunction && DefaultInitClass)
    return DefaultInitClass->derivesFrom(R);
  return CurFunction && CurFunction->isMethod() && currentClass() &&
         currentClass()->derivesFrom(R);
}

llvm::SmallVector<FunctionDecl *, 2>
Sema::staticMethods(const RecordDecl *R, llvm::StringRef Name,
                    bool ExplicitObject) {
  askMethods(R, Name);
  llvm::SmallVector<FunctionDecl *, 2> Found;
  for (FunctionDecl *M : R->getMethods())
    if (M->getName() == Name &&
        (M->isStatic() || (ExplicitObject && M->isExplicitObject())))
      Found.push_back(M);
  return Found;
}

const RecordDecl *Sema::implicitObjectClass() const {
  if (const ClosureInfo *C = currentClosure())
    return C->Owner;
  return currentClass();
}

QualType Sema::implicitObjectType() const {
  const ClosureInfo *C = currentClosure();
  if (!C) {
    const RecordDecl *R = currentClass();
    if (!R)
      return {};
    QualType T = R->getType();
    return CurFunction && CurFunction->isConst() ? T.withConst() : T;
  }
  // "sizeof(m)" captures nothing: it is about the object the enclosing
  // code has ([expr.prim.lambda.capture]/7).
  if (!C->ThisField)
    return Unevaluated ? C->OuterObject : QualType();
  // "[this]": the object the pointer points to, const as it was in the
  // enclosing member function. "[*this]": the copy, const unless the
  // lambda is mutable.
  QualType T = C->ThisField->getType();
  if (T->isPointer())
    return T->getPointee();
  return CurFunction->isConst() ? T.withConst() : T;
}

bool Sema::isInsideClass(const RecordDecl *R) const {
  // A class declared inside R is a member of it, and has the access the
  // members of R have (C++11).
  auto Within = [R](const RecordDecl *C) {
    for (; C; C = C->getParentClass())
      if (C == R)
        return true;
    return false;
  };
  if (Within(currentClass()))
    return true;
  const ClosureInfo *C = currentClosure();
  return C && Within(C->Owner);
}

bool Sema::requireCapturedThis(llvm::SMLoc Loc, llvm::SMRange Range,
                               const llvm::Twine &What) {
  const ClosureInfo *C = currentClosure();
  if (!C || C->ThisField || (Unevaluated && C->OuterObject))
    return true;
  if (C->Lambda->getDefault() == LambdaExpr::Default::Copy)
    error(Loc,
          What + ", and '[=]' does not capture 'this' (spec §6): it would "
                 "copy the pointer, not the object; write '[=, this]', or "
                 "'[=, *this]' for a copy of the object",
          Range);
  else
    error(Loc,
          What + ", and the lambda does not capture 'this'; add 'this' to "
                 "its capture list",
          Range);
  return false;
}

QualType Sema::implicitMemberType(const FieldDecl *F, llvm::SMLoc Loc,
                                  llvm::SMRange Range) {
  const RecordDecl *Class = currentClass();
  const ClosureInfo *C = currentClosure();
  if (C && llvm::is_contained(Class->getFields(), F)) {
    // A captured variable. One captured by reference is the object the
    // member points to: the lambda's constness does not reach it.
    const ClosureCapture *Cap = C->find(F);
    if (Cap && Cap->TheKind == ClosureCapture::Ref)
      return F->getType()->getPointee();
    QualType Ty = F->getType();
    return Ty && CurFunction->isConst() ? Ty.withConst() : Ty;
  }
  // A pack that a lambda around this one captured, "sizeof(xs) + ...": what
  // it has there.
  if (const ClosureInfo *Other =
          F->getParent() ? F->getParent()->getClosure() : nullptr) {
    const ClosureCapture *Cap = Other->find(F);
    if (Cap && Cap->TheKind == ClosureCapture::Ref)
      return F->getType()->getPointee();
    return Other->Lambda->isMutable() ? F->getType() : F->getType().withConst();
  }
  // "sizeof(m)", "decltype(m)": no object is needed where nothing is
  // evaluated ([expr.prim.id.general]/3.3).
  if (inStaticMember() && Unevaluated)
    return askNamedField(F, Loc) ? F->getType() : QualType();
  if (inStaticMember()) {
    error(Loc,
          "'" + F->getName() + "' is a member of '" + Class->getName() +
              "' that each object has, and " + noThisFunction() +
              (outermostFunction()->isExplicitObject()
                   ? " has no 'this'; use it on that parameter, as in 'self."
                   : " has no object; use it on one, as in 'o.") +
              F->getName() + "'",
          Range);
    return {};
  }
  if (C && !requireCapturedThis(Loc, Range,
                                "'" + F->getName() + "' is a member of '" +
                                    C->Owner->getName() +
                                    "', used through 'this'"))
    return {};
  // A member named on its own inside a member function means
  // "this->member". In a const member function *this is const, and so
  // are its members, except the 'mutable' ones.
  if (!askNamedField(F, Loc))
    return {};
  // The storage of std::array names its first element.
  QualType Ty = getBaseElementType(F->getType());
  if (Ty && Ty->isReference()) // the object it is bound to, as it is
    return Ty->getReferent();
  if (Ty && !F->isMutable() && implicitObjectType().isConst())
    Ty = Ty.withConst();
  return Ty;
}

namespace {
/// A capture worked out before the closure type is made.
struct Wanted {
  ClosureCapture::Kind Kind;
  llvm::StringRef Name;
  llvm::SMRange Range;
  const Decl *Source = nullptr;
  const Expr *Init = nullptr;
  QualType FieldType = {};
  /// Of "xs..." or "...ys = e": which element of the pack this member is.
  int PackIndex = -1;
};
} // namespace

bool Sema::findCaptureSource(llvm::StringRef Name, const Decl *&Source,
                             QualType &Type) {
  return captureSourceOf(lookup(Name), Source, Type);
}

const PackDecl *Sema::localPack(llvm::StringRef Name) const {
  // Only the function's parameter packs are among its own scopes; the
  // packs of types are in the template's, in front of them.
  for (size_t I = Scopes.size(); I-- > FunctionScopeBase;)
    if (auto It = Scopes[I].find(Name); It != Scopes[I].end())
      return dyn_cast<PackDecl>(It->second);
  if (currentClosure())
    if (const RecordDecl *Closure = currentClass())
      return Closure->findFieldPack(Name);
  return nullptr;
}

bool Sema::captureSourceOf(Decl *D, const Decl *&Source, QualType &Type) {
  Source = nullptr;
  if (!D)
    return false;
  // A static local variable is one object for the whole program: the
  // lambda uses it as the function does, without capturing it.
  if (auto *V = dyn_cast<VarDecl>(D);
      V && !V->isGlobal() && !V->isStaticLocal()) {
    Source = V;
    Type = Body->typeOf(V).getNonReferenceType();
    return true;
  }
  if (auto *P = dyn_cast<ParamDecl>(D)) {
    Source = P;
    Type = P->getType().getNonReferenceType();
    return true;
  }
  // What an enclosing lambda captured.
  if (currentClosure())
    if (auto *F = dyn_cast<FieldDecl>(D);
        F && llvm::is_contained(currentClass()->getFields(), F)) {
      Source = F;
      Type = implicitMemberType(F, {}, {});
      return true;
    }
  return false;
}

QualType Sema::checkLambda(LambdaExpr *E) {
  if (QualType Done = typeOf(E))
    return Done;
  // Outside every function: in the declaration of a constant or a
  // constinit variable, which names its closure type, or in code that
  // only runs while compiling: a static_assert, an enum's values (spec §6.1).
  bool OutsideFunctions =
      !CurFunction && Body &&
      ((LambdaVariable && Body == LambdaVariable->getBodyInfo()) ||
       Body == CompileTimeBody);
  if (!OutsideFunctions &&
      (!CurFunction || !Body || SignatureOf == CurFunction)) {
    error(E->getLoc(),
          Unevaluated
              ? "a lambda in 'decltype' here is not implemented yet: its "
                "closure type would need a name of its own; write the "
                "lambda in a function or in the value of a constant, or use "
                "a named class"
              : "a lambda here is not implemented yet; one can be written "
                "in a function body, in the value of a constant or a "
                "constinit variable, in a static_assert, or in the value of "
                "a name of an enum");
    return {};
  }
  if (OutsideFunctions && E->getDefault() != LambdaExpr::Default::None) {
    // C++ rejects it as well.
    error(E->getDefaultLoc(),
          "a lambda outside every function has no local variables to "
          "capture, so it cannot have a default capture");
    return {};
  }
  const ClosureInfo *Enclosing = currentClosure();
  const RecordDecl *Owner = implicitObjectClass();
  LambdaExpr::Default Default = E->getDefault();
  llvm::SmallVector<Wanted, 4> Wants;
  bool Valid = true;

  // 'this', as the enclosing code has it: the pointer of a member
  // function, or what an enclosing lambda captured.
  auto ThisType = [&](llvm::SMLoc Loc, llvm::SMRange Range) -> QualType {
    if (OutsideFunctions) {
      error(Loc, "there is no 'this' to capture outside every function",
            Range);
      return {};
    }
    if (inStaticMember()) {
      error(Loc, noThisFunction() + " has no 'this' to capture", Range);
      return {};
    }
    if (!Owner) {
      error(Loc, "'this' can only be captured inside a member function",
            Range);
      return {};
    }
    if (Enclosing && !Enclosing->ThisField) {
      error(Loc, "the enclosing lambda does not capture 'this', so this one "
                 "cannot",
            Range);
      return {};
    }
    return implicitObjectType();
  };
  // The packs captured, "xs..." or "...ys = e", in order: each becomes a
  // member pack of the closure type.
  llvm::SmallVector<llvm::StringRef, 2> PackCaptures;
  // Also a pack with no elements, which has no member.
  auto Captured = [&](llvm::StringRef Name) -> bool {
    return llvm::is_contained(PackCaptures, Name) ||
           llvm::any_of(Wants, [&](const Wanted &W) { return W.Name == Name; });
  };
  auto CapturesThis = [&] {
    return llvm::any_of(Wants, [](const Wanted &W) {
      return W.Kind == ClosureCapture::This ||
             W.Kind == ClosureCapture::CopyThis;
    });
  };
  // Whether an object can be copied into the closure, and destroyed there,
  // by the code the lambda is in.
  auto CheckCapture = [&](QualType T, llvm::SMLoc Loc) -> bool {
    const RecordDecl *R = T->getRecordDecl();
    const FunctionDecl *Copy = R->getCopyConstructor();
    if (!isAccessibleHere(R, Copy->getAccess(), R)) {
      error(Loc, "an object of type '" + toString(T.withoutConst()) +
                     "' cannot be captured by copy: its copy constructor is " +
                     getSpelling(Copy->getAccess()));
      note(Copy->getNameLoc(), "it is declared here");
      return false;
    }
    return checkDestroy(T, Loc);
  };
  // A variable of the enclosing code, captured by copy or by reference.
  auto CaptureVariable = [&](ClosureCapture::Kind Kind, llvm::StringRef Name,
                             llvm::SMRange Range, const Decl *Source,
                             QualType Type) -> bool {
    if (!Type || rejectDefaultArgName(Source, Name, Range))
      return false;
    Wanted W{Kind, Name, Range, Source};
    if (Kind == ClosureCapture::Ref) {
      W.FieldType = Ctx.getPointerType(Type);
    } else {
      if (Type->isRecord()) {
        const RecordDecl *R = Type->getRecordDecl();
        completeClass(R);
        if (!R->getCopyConstructor()) {
          error(Range.Start,
                "'" + Name + "' is captured by copy, and an object of type '" +
                    toString(Type.withoutConst()) + "' cannot be copied; "
                    "capture it by reference, '&" + Name + "', or move it "
                    "into the lambda: '" + Name + " = std::move(" + Name +
                    ")'",
                Range);
          return false;
        }
        if (!CheckCapture(Type, Range.Start))
          return false;
        markCopyOrMoveUsed(R, /*IsMove=*/false);
      }
      markDestroyUsed(Type);
      W.FieldType = Type;
    }
    Wants.push_back(W);
    return true;
  };

  // "x = e" and "&x = e": a member made from e, as "auto x = e;" and
  // "auto& x = e;" would make a variable.
  auto InitCapture = [&](llvm::StringRef Name, llvm::SMRange Range,
                         Expr *Init, bool ByRef) -> bool {
    QualType T = checkExpr(Init);
    if (!T)
      return false;
    Wanted W{ByRef ? ClosureCapture::Ref : ClosureCapture::Copy, Name,
             Range};
    W.Init = Init;
    if (T->isVoid() || T->isNullPtr()) {
      error(Init->getLoc(),
            "cannot work out the type of '" + Name + "' from a value of "
            "type '" + toString(T) + "'",
            Init->getRange());
      return false;
    }
    if (ByRef) {
      if (!isLValue(Init)) {
        error(Init->getLoc(),
              "'&" + Name + " = ...' refers to an object, and this is a "
              "temporary value; capture it by copy: '" + Name + " = ...'",
              Init->getRange());
        return false;
      }
      W.FieldType = Ctx.getPointerType(T);
    } else {
      W.FieldType = T.withoutConst();
      if (!convertTo(Init, W.FieldType, ConversionSite::Initialization))
        return false;
      if (!checkDestroy(W.FieldType, Init->getLoc(), Init->getRange()))
        return false;
      markDestroyUsed(W.FieldType);
    }
    Wants.push_back(W);
    return true;
  };
  // Each element of the pack, as the variable it is.
  auto CapturePack = [&](ClosureCapture::Kind Kind, const PackDecl *Pack,
                         llvm::SMRange Range) -> bool {
    PackCaptures.push_back(Pack->getName());
    for (size_t K = 0; K != Pack->getElements().size(); ++K) {
      const Decl *Source;
      QualType Type;
      if (!captureSourceOf(Pack->getElements()[K], Source, Type) ||
          !CaptureVariable(Kind, Pack->getName(), Range, Source, Type))
        return false;
      Wants.back().PackIndex = int(K);
    }
    return true;
  };

  // A parameter cannot have the name of a capture, as in C++
  // ([expr.prim.lambda.capture]/5): in the body the name could mean
  // either.
  {
    const FunctionDecl *Call = nullptr;
    if (auto *F = dyn_cast<FunctionDecl>(E->getCall()))
      Call = F;
    else if (auto *T = dyn_cast<TemplateDecl>(E->getCall()))
      Call = dyn_cast<FunctionDecl>(T->getPattern());
    for (const LambdaCapture &C : E->getCaptures())
      for (const ParamDecl *P : Call ? Call->getParams()
                                     : llvm::ArrayRef<ParamDecl *>())
        if (!C.Name.empty() && P->getName() == C.Name) {
          error(P->getNameLoc(),
                "'" + C.Name + "' is both a capture and a parameter of the "
                "lambda; rename one of them");
          note(C.Range.Start, "it is captured here");
        }
  }

  // The capture list as written.
  for (const LambdaCapture &C : E->getCaptures()) {
    llvm::SMLoc Loc = C.Range.Start;
    if (C.TheKind == LambdaCapture::This ||
        C.TheKind == LambdaCapture::CopyThis) {
      bool Copy = C.TheKind == LambdaCapture::CopyThis;
      if (CapturesThis()) {
        error(Loc, "'this' is captured twice", C.Range);
        Valid = false;
        continue;
      }
      QualType Object = ThisType(Loc, C.Range);
      if (!Object) {
        Valid = false;
        continue;
      }
      Wanted W{Copy ? ClosureCapture::CopyThis : ClosureCapture::This, "this",
               C.Range};
      if (Copy) {
        // A copy of the object, made like any other.
        QualType T = Object.withoutConst();
        const RecordDecl *R = T->getRecordDecl();
        completeClass(R);
        if (!R->getCopyConstructor()) {
          error(Loc, "'*this' is a copy of the object, and an object of type '" +
                         toString(T) + "' cannot be copied",
                C.Range);
          Valid = false;
          continue;
        }
        if (!CheckCapture(T, Loc)) {
          Valid = false;
          continue;
        }
        markCopyOrMoveUsed(R, /*IsMove=*/false);
        markDestroyUsed(T);
        W.FieldType = T;
      } else {
        W.FieldType = Ctx.getPointerType(Object);
      }
      Wants.push_back(W);
      continue;
    }
    bool ByRef = C.TheKind == LambdaCapture::Ref;
    if (Captured(C.Name)) {
      error(Loc, "'" + C.Name + "' is captured twice", C.Range);
      Valid = false;
      continue;
    }
    if (C.Init && C.IsPack) {
      // "...ys = std::move(xs)": a member for each element, made from the
      // element of the expansion.
      llvm::SmallVector<const PackDecl *, 2> Packs;
      unsigned Size = 0;
      if (!findPacks(C.Packs, C.Candidates, Loc, Packs, Size)) {
        Valid = false;
        continue;
      }
      llvm::ArrayRef<const PackDecl *> Kept =
          Ctx.copyArray<const PackDecl *>(Packs);
      PackCaptures.push_back(C.Name);
      for (unsigned K = 0; K != Size; ++K) {
        auto *Element =
            Ctx.create<PackElementExpr>(C.Init, Kept, K, elementInfo());
        if (!InitCapture(C.Name, C.Range, Element, ByRef)) {
          Valid = false;
          break;
        }
        Wants.back().PackIndex = int(K);
      }
      continue;
    }
    if (C.Init) {
      if (!InitCapture(C.Name, C.Range, C.Init, ByRef))
        Valid = false;
      continue;
    }
    // "[=, x]" says twice that x is copied; C++ rejects it as well.
    if ((Default == LambdaExpr::Default::Copy && !ByRef) ||
        (Default == LambdaExpr::Default::Ref && ByRef)) {
      error(Loc,
            "'" + C.Name + "' is already captured " +
                (ByRef ? "by reference by '&'" : "by copy by '='") +
                " at the start of the capture list",
            C.Range);
      Valid = false;
      continue;
    }
    if (C.IsPack) {
      // "xs..." and "&xs...".
      const PackDecl *Pack = localPack(C.Name);
      if (!Pack) {
        const PackDecl *Other = findPack(C.Name);
        error(Loc,
              "'" + C.Name + "' is " +
                  (!Other ? "not a parameter pack of the enclosing code"
                   : currentClass() &&
                           currentClass()->findFieldPack(C.Name) == Other
                       ? "a member pack of the class, used through 'this'"
                       : "a pack of types") +
                  ", so it cannot be captured with '...'",
              C.Range);
        Valid = false;
        continue;
      }
      if (!CapturePack(ByRef ? ClosureCapture::Ref : ClosureCapture::Copy,
                       Pack, C.Range))
        Valid = false;
      continue;
    }
    const Decl *Source;
    QualType Type;
    if (!findCaptureSource(C.Name, Source, Type)) {
      Decl *D = lookup(C.Name);
      if (!D)
        error(Loc, "use of undeclared name '" + C.Name + "'", C.Range);
      else if (isa<PackDecl>(D) && localPack(C.Name) == D)
        error(Loc,
              "'" + C.Name + "' is a parameter pack; capture all of it "
              "with '" + (ByRef ? "&" : "") + C.Name + "...'",
              C.Range);
      else if (isa<FieldDecl>(D))
        error(Loc,
              "'" + C.Name + "' is a member; a lambda uses members through "
              "'this', so capture 'this', or copy the member: '" + C.Name +
                  " = " + C.Name + "'",
              C.Range);
      else if (auto *V = dyn_cast<VarDecl>(D); V && V->isGlobal())
        error(Loc,
              "'" + C.Name + "' is a " +
                  (V->isConstinit() ? "variable" : "constant") +
                  " outside every function; a lambda uses it without "
                  "capturing it",
              C.Range);
      else if (auto *V = dyn_cast<VarDecl>(D); V && V->isStaticLocal())
        error(Loc,
              "'" + C.Name + "' is a static variable, one object for the "
              "whole program; a lambda uses it without capturing it",
              C.Range);
      else
        error(Loc, "'" + C.Name + "' is not a variable", C.Range);
      Valid = false;
      continue;
    }
    if (!CaptureVariable(ByRef ? ClosureCapture::Ref : ClosureCapture::Copy,
                         C.Name, C.Range, Source, Type))
      Valid = false;
  }

  // The names the body uses from outside. With "[=]" or "[&]" the local
  // variables among them are captured; without, each has to be in the
  // capture list. A constexpr variable of a built-in type is a constant
  // the body can use as it is, as in C++ (where using its value is not an
  // "odr-use"), unless the body takes its address.
  llvm::SmallVector<Decl *, 2> Constants;
  // The static local variables of enclosing functions the body names.
  llvm::SmallVector<StaticLocalRef, 2> Statics;
  // The names of structured bindings among them.
  llvm::SmallVector<const BindingInfo *, 2> StaticBindings;
  // What stands for the variables the body only asks the type of. "[=]"
  // would hold a copy of such a variable, const unless the lambda is
  // mutable: "decltype((x))" is about that ([expr.prim.id.unqual]/3).
  llvm::SmallVector<ParamDecl *, 2> TypeOnly;
  for (const NameUse &U : E->getUses()) {
    // Also when the lambda captures it, for the uses of its value: only
    // "&n" is the member of the closure, as in C++, where only an odr-use
    // names the capture.
    bool Constant = false;
    Decl *Found = lookup(U.Name);
    if (auto *C = llvm::dyn_cast_or_null<ConstantDecl>(Found)) {
      // One an enclosing lambda has: the same constant here.
      Constants.push_back(C);
      Constant = true;
    } else if (auto *V = llvm::dyn_cast_or_null<VarDecl>(Found);
               V && !V->isGlobal() && V->isConstexpr() && varType(V)) {
      QualType T = varType(V);
      if (T->isInteger() || T->isBool() || T->isChar() || T->isEnum()) {
        if (std::optional<llvm::APSInt> Value =
                evaluate(V->getInitArgs()[0])) {
          Constants.push_back(Ctx.create<ConstantDecl>(
              V->getName(), V->getNameLoc(), T.withoutConst(),
              Value->getZExtValue()));
          Constant = true;
        }
      }
    }
    if (Captured(U.Name) || (Constant && !U.AddressTaken))
      continue;
    if (auto *V = llvm::dyn_cast_or_null<VarDecl>(lookup(U.Name));
        V && V->isStaticLocal()) {
      // Of the function the lambda is written in, or one further out
      // that an enclosing lambda already found.
      const ClosureInfo *C = currentClosure();
      if (const VarDecl *Object = V->getBoundTo()) {
        // "static auto [a, b] = e;": a is a member of a static variable.
        const BindingInfo *Bound = C ? C->findStaticBinding(V) : nullptr;
        if (!Bound)
          Bound = Body->var(V).Binding;
        if (!Bound)
          continue; // an error reported before
        if (!llvm::is_contained(StaticBindings, Bound))
          StaticBindings.push_back(Bound);
        V = const_cast<VarDecl *>(Object);
      }
      if (llvm::any_of(Statics,
                       [&](const StaticLocalRef &S) { return S.Var == V; }))
        continue;
      if (const StaticLocalRef *Outer = C ? C->findStatic(V) : nullptr) {
        Statics.push_back(*Outer);
      } else if (Body->typeOf(V)) {
        const VarInfo &Var = Body->var(V);
        Statics.push_back(
            {V, CurFunction, Var.Ty, Var.StaticObject, Var.StaticInit,
             Var.BoundPath});
      }
      continue;
    }
    // A pack the body expands: all of it, as "xs..." would.
    if (const PackDecl *Pack = localPack(U.Name);
        Pack && lookup(U.Name) == Pack) {
      // "sizeof(xs) + ...": the types of its elements, as "sizeof...(xs)"
      // needs their number; see SizeOnly.
      if (U.Unevaluated)
        continue;
      if (Default == LambdaExpr::Default::None) {
        error(U.Range.Start,
              "'" + U.Name + "' is a parameter pack of the enclosing code, "
              "and the lambda does not capture it; add '" + U.Name +
                  "...' to the capture list to copy it, or '&" + U.Name +
                  "...' to refer to it",
              U.Range);
        note(E->getLoc(), "the capture list is here");
        Valid = false;
      } else if (!CapturePack(Default == LambdaExpr::Default::Ref
                                  ? ClosureCapture::Ref
                                  : ClosureCapture::Copy,
                              Pack, U.Range)) {
        Valid = false;
      }
      continue;
    }
    const Decl *Source;
    QualType Type;
    // "&n" of a constexpr variable that an enclosing lambda captured: that
    // capture, not the constant.
    if (llvm::isa_and_present<ConstantDecl>(Found) && currentClosure())
      if (const FieldDecl *F = currentClass()->findField(U.Name))
        Found = const_cast<FieldDecl *>(F);
    if (!captureSourceOf(Found, Source, Type))
      continue; // a global, a function, a member, ...: not captured
    if (U.Unevaluated) {
      QualType Declared = Type;
      if (const auto *V = dyn_cast<VarDecl>(Source))
        Declared = varType(V);
      else if (const auto *P = dyn_cast<ParamDecl>(Source))
        Declared = P->getType();
      else if (const ClosureInfo *C = currentClosure())
        if (const ClosureCapture *Cap = C->find(cast<FieldDecl>(Source));
            Cap && Cap->Declared)
          Declared = Cap->Declared;
      auto *P = Ctx.create<ParamDecl>(nullptr, U.Name, U.Range.Start, U.Range);
      P->setType(Declared);
      if (Default == LambdaExpr::Default::Copy && !E->isMutable())
        ConstCopies.insert(P);
      TypeOnly.push_back(P);
      continue;
    }
    if (Default == LambdaExpr::Default::None) {
      error(U.Range.Start,
            "'" + U.Name + "' is a local variable of the enclosing code, and "
            "the lambda does not capture it; add '" + U.Name +
                "' to the capture list to copy it, or '&" + U.Name +
                "' to refer to it",
            U.Range);
      note(E->getLoc(), "the capture list is here");
      Valid = false;
      continue;
    }
    if (!CaptureVariable(Default == LambdaExpr::Default::Ref
                             ? ClosureCapture::Ref
                             : ClosureCapture::Copy,
                         U.Name, U.Range, Source, Type))
      Valid = false;
  }
  // "[&]" captures 'this' if the body uses it, or a member through it,
  // as in C++. "[=]" does not (spec §6): the body says so where it uses
  // it.
  if (Default == LambdaExpr::Default::Ref && !CapturesThis() && Owner &&
      (!Enclosing || Enclosing->ThisField)) {
    bool UsesThis = E->getThisUse().isValid();
    for (const NameUse &U : E->getUses()) {
      if (UsesThis)
        break;
      if (Captured(U.Name) || U.Unevaluated)
        continue;
      // A member of the class rather than a capture of an enclosing
      // lambda.
      Decl *D = lookup(U.Name);
      UsesThis = D && ((isa<PackDecl>(D) &&
                        memberScope(Owner, U.Name)->findFieldPack(U.Name) ==
                            D) ||
                       (isa<FieldDecl>(D) &&
                        !(Enclosing &&
                          llvm::is_contained(currentClass()->getFields(),
                                             cast<FieldDecl>(D)))) ||
                       (isa<FunctionDecl>(D) &&
                        (cast<FunctionDecl>(D)->isMethod() ||
                         cast<FunctionDecl>(D)->isExplicitObject())) ||
                       (isa<TemplateDecl>(D) &&
                        cast<TemplateDecl>(D)->getOuterClass()));
    }
    if (UsesThis)
      Wants.push_back({ClosureCapture::This, "this", E->getRange(), nullptr,
                       nullptr, Ctx.getPointerType(implicitObjectType())});
  }
  if (!Valid)
    return {};

  // The closure type.
  llvm::SmallVector<FieldDecl *, 4> Fields;
  llvm::SmallVector<ClosureCapture, 4> Captures;
  auto *Info = Ctx.create<ClosureInfo>();
  for (const Wanted &W : Wants) {
    auto *F = Ctx.create<FieldDecl>(nullptr, W.Name, W.Range.Start,
                                    AccessSpecifier::Private, nullptr,
                                    unsigned(Fields.size()), W.Range);
    F->setType(W.FieldType);
    if (W.PackIndex >= 0) {
      F->setPack(Ctx.copyArray<llvm::StringRef>({W.Name}));
      F->setPackIndex(unsigned(W.PackIndex));
    }
    Fields.push_back(F);
    QualType Declared;
    if (const auto *V = llvm::dyn_cast_if_present<VarDecl>(W.Source))
      Declared = varType(V);
    else if (const auto *P = llvm::dyn_cast_if_present<ParamDecl>(W.Source))
      Declared = P->getType();
    else if (const auto *Outer = llvm::dyn_cast_if_present<FieldDecl>(W.Source)) {
      // What an enclosing lambda captured: what it captured in turn.
      const ClosureInfo *C = currentClosure();
      const ClosureCapture *Cap = C ? C->find(Outer) : nullptr;
      Declared = Cap && Cap->Declared ? Cap->Declared : Outer->getType();
    } else if (W.Kind == ClosureCapture::Ref && W.FieldType &&
               W.FieldType->isPointer()) {
      Declared = Ctx.getReferenceType(W.FieldType->getPointee()); // "&r = e"
    } else {
      Declared = W.FieldType;
    }
    Captures.push_back({W.Kind, F, W.Source, W.Init, Declared});
    if (W.Kind == ClosureCapture::This || W.Kind == ClosureCapture::CopyThis)
      Info->ThisField = F;
  }
  Info->Lambda = E;
  Info->Enclosing = CurFunction;
  Info->Variable = CurFunction ? nullptr : LambdaVariable;
  Info->Owner = Owner;
  if (Owner && !inStaticMember()) {
    llvm::SaveAndRestore<bool> AnyObject(Unevaluated, true);
    Info->OuterObject = implicitObjectType();
  }
  Info->Captures = Ctx.copyArray<ClosureCapture>(Captures);
  // What the enclosing code's names mean that a body checked later still
  // sees: the template parameters, which are in the scopes in front of the
  // function's own.
  llvm::SmallVector<Decl *, 8> Outer;
  for (size_t I = 1; I < FunctionScopeBase && I < Scopes.size(); ++I)
    for (auto &Entry : Scopes[I])
      Outer.push_back(Entry.second);
  // The packs of the enclosing code the lambda does not capture: the body
  // can still say how many elements they have, "sizeof...(xs)", which does
  // not use them, as in C++. Every other use of one is a capture.
  llvm::StringMap<Decl *> Sizes;
  if (const ClosureInfo *C = currentClosure(); C && currentClass())
    for (PackDecl *P : currentClass()->getFieldPacks())
      Sizes[P->getName()] = P;
  for (size_t I = FunctionScopeBase; I < Scopes.size(); ++I)
    for (auto &Entry : Scopes[I])
      if (isa<PackDecl>(Entry.second))
        Sizes[Entry.first()] = Entry.second;
  llvm::SmallVector<Decl *, 2> SizeOnly;
  for (auto &Entry : Sizes)
    if (!Captured(Entry.first())) // "[xs]" in an expansion: an element
      SizeOnly.push_back(Entry.second);
  Outer.append(SizeOnly.begin(), SizeOnly.end());
  Outer.append(Constants.begin(), Constants.end());
  for (const StaticLocalRef &S : Statics)
    Outer.push_back(const_cast<VarDecl *>(S.Var));
  for (const BindingInfo *Bound : StaticBindings)
    Outer.push_back(const_cast<VarDecl *>(Bound->Name));
  Outer.append(TypeOnly.begin(), TypeOnly.end());
  Info->Outer = Ctx.copyArray<Decl *>(Outer);
  Info->StaticLocals = Ctx.copyArray<StaticLocalRef>(Statics);
  Info->StaticBindings = Ctx.copyArray<const BindingInfo *>(StaticBindings);

  FunctionDecl *Call = nullptr;
  TemplateDecl *Generic = nullptr;
  llvm::SmallVector<FunctionDecl *, 1> Methods;
  if (auto *T = dyn_cast<TemplateDecl>(E->getCall())) {
    Generic = Ctx.create<TemplateDecl>(T->getName(), T->getNameLoc(),
                                       T->getParams(), T->getPattern(),
                                       T->getRange());
    Generic->setRequiresClause(T->getRequiresClause());
    if (T->clauseNamesParams())
      Generic->setClauseNamesParams();
    Generic->setModule(CurModule);
    Generic->setFile(CurFile);
  } else {
    // "[](Args... args)" in a template: a parameter for each element of
    // a pack of the code around.
    const auto *Written = cast<FunctionDecl>(E->getCall());
    PackSizes Sizes;
    for (const ParamDecl *Pack : Written->getParams()) {
      if (!Pack->isPack())
        continue;
      llvm::SmallVector<const PackDecl *, 2> Packs;
      unsigned Size = 0;
      if (!findPacks(Pack->getPacks(), {}, Pack->getNameLoc(), Packs, Size))
        return {};
      for (llvm::StringRef Name : Pack->getPacks())
        Sizes.set(Name, Size);
    }
    Call = cast<FunctionDecl>(cloneSignature(Written, Ctx, Sizes));
    Call->setModule(CurModule);
    Methods.push_back(Call);
  }
  // A lambda that captures nothing converts to a pointer to a function
  // (spec §6.1). Its operator() is then static, so that the pointer can
  // be to it; the conversion operator gets its type once the return type
  // of operator() is known.
  FunctionDecl *ToPointer = nullptr;
  if (Call && Fields.empty() && !Call->isExplicitObject()) {
    Call->setStatic();
    ToPointer = Ctx.create<FunctionDecl>(
        nullptr, "operator fn", E->getLoc(), llvm::ArrayRef<ParamDecl *>(),
        nullptr, /*IsExternC=*/false, /*IsVariadic=*/false, E->getRange());
    ToPointer->setModule(CurModule);
    ToPointer->setConst(true);
    ToPointer->setConversion();
    ToPointer->setConverting();
    ToPointer->setImplicit();
    ToPointer->setClosureConversion();
    Methods.push_back(ToPointer);
  }
  auto *R = Ctx.create<RecordDecl>(
      "lambda", E->getLoc(), TagKind::Class,
      Ctx.copyArray<FieldDecl *>(Fields),
      Ctx.copyArray<FunctionDecl *>(Methods),
      llvm::ArrayRef<FunctionDecl *>(), nullptr, E->getRange());
  R->setModule(CurModule);
  R->setClosure(Info);
  R->setType(Ctx.createRecordType(R));
  if (Generic) {
    Generic->setOuterClass(R);
    TemplateDecl *Templates[] = {Generic};
    R->setMemberTemplates(Ctx.copyArray<TemplateDecl *>(Templates));
  }
  // "xs..." in the body: the members its elements became.
  if (!PackCaptures.empty()) {
    llvm::SmallVector<PackDecl *, 2> FieldPacks;
    for (llvm::StringRef Name : PackCaptures) {
      llvm::SmallVector<Decl *, 4> Elements;
      for (FieldDecl *F : Fields)
        if (F->isPack() && F->getName() == Name)
          Elements.push_back(F);
      FieldPacks.push_back(Ctx.create<PackDecl>(
          Name, E->getLoc(), Ctx.copyArray<Decl *>(Elements)));
    }
    R->setFieldPacks(Ctx.copyArray<PackDecl *>(FieldPacks));
  }
  // What is known of it is all there is.
  R->setKnown(Property::Members);
  R->setKnown(Property::Usings);
  for (FieldDecl *F : Fields)
    F->setKnown(Property::Type);
  for (FunctionDecl *M : Methods)
    M->setKnown(Property::Type);
  R->setKnown(Property::Value);
  R->setKnown(Property::FriendClasses);
  R->setKnown(Property::FriendFunctions);
  declareSpecialMembers(R);
  // A closure type that captures something cannot be assigned, as in C++.
  if (!Fields.empty()) {
    R->setCopyAssignment(nullptr);
    R->setMoveAssignment(nullptr);
  }
  setType(E, R->getType());

  if (ToPointer)
    ToPointer->setParent(R);
  if (Call) {
    Call->setParent(R);
    if (!resolveSignature(Call))
      return {};
    // "[v]() requires (sizeof(T) == 4)" in a template: the clause names
    // only the parameters of the code around, which are known here, so it
    // is decided once, where the closure type is made.
    if (Expr *Clause = Call->getRequiresClause()) {
      std::string Why;
      bool Holds;
      {
        llvm::SaveAndRestore<bool> NotEvaluated(Unevaluated, true);
        Scopes.emplace_back();
        for (ParamDecl *P : Call->getParams())
          if (!P->getName().empty() && P->getType())
            Scopes.back()[P->getName()] = P;
        Holds = isSatisfied(Clause, &Why);
        Scopes.pop_back();
      }
      if (!Holds)
        UnsatisfiedClosureCalls[Call] = Why;
    }
    // The body sees what the enclosing function sees from outside it, and
    // the captures, as members of the closure type; not the enclosing
    // function's own scopes.
    std::vector<llvm::StringMap<Decl *>> Hidden(
        std::make_move_iterator(Scopes.begin() + FunctionScopeBase),
        std::make_move_iterator(Scopes.end()));
    Scopes.resize(FunctionScopeBase);
    if (!Constants.empty() || !Statics.empty() || !SizeOnly.empty() ||
        !TypeOnly.empty()) {
      Scopes.emplace_back();
      for (Decl *P : SizeOnly)
        Scopes.back()[P->getName()] = P;
      for (Decl *C : Constants)
        Scopes.back()[C->getName()] = C;
      for (const StaticLocalRef &S : Statics)
        Scopes.back()[S.Var->getName()] = const_cast<VarDecl *>(S.Var);
      for (const BindingInfo *Bound : StaticBindings)
        Scopes.back()[Bound->Name->getName()] =
            const_cast<VarDecl *>(Bound->Name);
      for (ParamDecl *P : TypeOnly)
        Scopes.back()[P->getName()] = P;
    }
    {
      llvm::SaveAndRestore<DiagTrap *> NoTrap(Trap, nullptr);
      llvm::SaveAndRestore<bool> Evaluated(Unevaluated, false);
      // Also where the enclosing function of another module is checked
      // only for its return type: the code that gets the closure object
      // calls this operator(), and it is this module's to make.
      llvm::SaveAndRestore<bool> MakeCode(OnlyForReturnType, false);
      checkFunctionBody(Call);
    }
    Scopes.resize(FunctionScopeBase);
    for (auto &Scope : Hidden)
      Scopes.push_back(std::move(Scope));
    // "auto" that could not be worked out leaves no type to convert to.
    if (ToPointer && Call->getReturnType() &&
        !Call->hasPendingReturnType()) {
      if (QualType Fn = functionTypeOf(Call)) {
        ToPointer->setReturnType(Ctx.getPointerType(Fn));
        // The pointer is to operator(): of an immediate one, only code
        // that runs while compiling may have it.
        if (Call->isConsteval())
          ToPointer->setConsteval();
        else if (Call->isImmediate())
          ToPointer->setEscalation(Call->getEscalation(), Call);
        if (OnBodyChecked && isBodySound(Call))
          OnBodyChecked(ToPointer, *Body);
      }
    }
  }
  return R->getType();
}

void Sema::checkReturnedLambda(const Expr *Value) {
  while (const auto *P = dyn_cast<ParenExpr>(Value))
    Value = P->getInner();
  const auto *L = dyn_cast<LambdaExpr>(Value);
  // The closure itself, also when it is converted: kept in a
  // std::function it refers to the same variables.
  QualType Closure = L ? Body->ownTypeOf(L) : QualType();
  if (!Closure || !Closure->isRecord() ||
      !Closure->getRecordDecl()->isClosure())
    return;
  // "return [&] { ... };" refers to variables that die as the function
  // returns: whatever calls the lambda reads a dead object (spec §6).
  // A reference variable refers to something else, which may live on.
  for (const ClosureCapture &C :
       Closure->getRecordDecl()->getClosure()->Captures) {
    if (C.TheKind != ClosureCapture::Ref || !C.Source || !isInFrame(C.Source))
      continue;
    error(C.Field->getNameLoc(),
          "the lambda refers to '" + C.Field->getName() +
              "', which is destroyed when the function returns, and is "
              "returned; capture it by copy",
          C.Field->getRange());
    return;
  }
}

bool Sema::isInFrame(const Decl *D) const {
  QualType T;
  if (const auto *V = llvm::dyn_cast_or_null<VarDecl>(D)) {
    // A static one lives on, and so does one outside every function.
    if (V->isStaticLocal() || V->isGlobal())
      return false;
    // "auto& [a, b] = e;": a is where e is.
    if (V->getBoundTo() && !isInFrame(V->getBoundTo()))
      return false;
    T = Body->typeOf(V);
  } else if (const auto *P = llvm::dyn_cast_or_null<ParamDecl>(D)) {
    T = P->getType();
  }
  return T && !T->isReference();
}

void Sema::checkReturnedReferences(const Expr *Value) {
  while (const auto *P = dyn_cast<ParenExpr>(Value))
    Value = P->getInner();
  // Only a list that binds the members itself: what a constructor does
  // with its arguments cannot be seen from here.
  const auto *List = dyn_cast<InitListExpr>(Value);
  QualType T = List ? Body->ownTypeOf(List) : QualType();
  if (!T || !T->isRecord() || Body->isCopy(List) ||
      Body->constructorOf(List))
    return;
  const RecordDecl *R = T->getRecordDecl();
  if (R->isUnion() || R->hasConstructors())
    return;
  llvm::ArrayRef<Expr *> Args = argsOf(List);
  for (const FieldDecl *F : R->getFields()) {
    if (F->isArray() || F->getIndex() >= Args.size() || !F->getType() ||
        !Args[F->getIndex()])
      continue;
    const Expr *Arg = Args[F->getIndex()];
    if (!F->getType()->isReference()) {
      checkReturnedReferences(Arg);
      continue;
    }
    if (const Expr *Temp = Body->anyExtendedTemporary(Arg)) {
      error(Temp->getLoc(),
            "reference member '" + F->getName() + "' of the object returned "
            "is bound to a temporary value, which is destroyed when the "
            "function returns",
            Temp->getRange());
      continue;
    }
    const Expr *Named = Arg;
    while (true) {
      if (const auto *P = dyn_cast<ParenExpr>(Named))
        Named = P->getInner();
      else if (const auto *M = dyn_cast<MoveExpr>(Named))
        Named = M->getOperand();
      else
        break;
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(Named);
    if (!Ref || Body->userConversionOf(Named))
      continue;
    if (isInFrame(declOf(Ref)))
      error(Arg->getLoc(),
            "reference member '" + F->getName() + "' of the object returned "
            "is bound to '" + Ref->getName() +
                "', which is destroyed when the function returns",
            Arg->getRange());
  }
}
