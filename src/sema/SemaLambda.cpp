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

#include "sema/TypedChecker.h"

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
  // Only the static ones of an enclosing function are seen in the body of
  // a lambda, which captured the others, or in a class declared there.
  if (V->isStaticLocal()) {
    if (const StaticLocalRef *S = findStaticAround(V))
      return S->Ty;
    if (const BindingInfo *Bound = findBindingAround(V))
      return Bound->Ty;
  }
  return Body->typeOf(V);
}

const FunctionDecl *Sema::outermostFunction(const FunctionDecl *F) {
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

bool Sema::staticMethods(const RecordDecl *R, llvm::StringRef Name,
                         bool HasTemplateArgs, Named &N, bool ExplicitObject) {
  askMethods(R, Name);
  // Also those that a using-declaration brings from a base.
  llvm::SmallVector<FunctionDecl *, 4> Methods;
  llvm::SmallVector<TemplateDecl *, 2> Templates;
  memberOverloads(R, Name, HasTemplateArgs ? nullptr : &Methods, &Templates);
  auto Usable = [&](const FunctionDecl *M) {
    return M->isStatic() || (ExplicitObject && M->isExplicitObject());
  };
  llvm::copy_if(Methods, std::back_inserter(N.Functions), Usable);
  for (const TemplateDecl *T : Templates)
    if (Usable(cast<FunctionDecl>(T->getPattern())))
      N.Templates.push_back(T);
  return !N.Functions.empty() || !N.Templates.empty();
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
  // members of R have (C++11). One declared in a member function of R has
  // the access of that function.
  auto Within = [R](const RecordDecl *C) {
    for (; C; C = C->getClassAround())
      if (C == R)
        return true;
    return false;
  };
  if (Within(currentClass()) || Within(CurRecord) || Within(GrantedBy))
    return true;
  const ClosureInfo *C = currentClosure();
  return C && Within(C->Owner);
}

bool Sema::requireCapturedThis(llvm::SMLoc Loc, llvm::SMRange Range,
                               const llvm::Twine &What) {
  const ClosureInfo *C = currentClosure();
  if (!C || C->ThisField || (Unevaluated && C->OuterObject))
    return true;
  if (!outermostFunction()) // in the value of a static member, for one
    error(Loc,
          What + ", and a lambda outside every function has no object to use "
                 "it on",
          Range);
  else if (C->Lambda->getDefault() == LambdaExpr::Default::Copy)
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
  if (Unevaluated && (inStaticMember() || !hasThisOf(F->getOwner())))
    return askNamedField(F, Loc) ? F->getType() : QualType();
  if (inStaticMember()) {
    error(Loc,
          "'" + F->getName() + "' is a member of '" +
              (C ? C->Owner : Class)->getName() +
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
  for (const Scope &S : scopesWithin(CurScope, AroundPiece))
    if (const Decl *D = S.Names.lookup(Name))
      return dyn_cast<PackDecl>(D);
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
  if (auto *P = dyn_cast<ParamDecl>(D); P && !OutOfReach.contains(P)) {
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
  if (QualType Done = Body ? Body->madeFor(E, PackIndices) : QualType())
    return Done;
  // Outside every function: in the declaration of a constant or a
  // constinit variable, which names its closure type, or in code that
  // only runs while compiling: a static_assert, an enum's values (spec §6.1).
  bool OutsideFunctions = !CurFunction && Body && Body == LambdaBody;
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
  llvm::SmallVector<llvm::StringRef, 1> Rejected;
  // Also a pack with no elements, which has no member.
  auto Captured = [&](llvm::StringRef Name) -> bool {
    return llvm::is_contained(PackCaptures, Name) ||
           llvm::is_contained(Rejected, Name) ||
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
    if (!isAccessibleHere(R, Copy->getAccess(), R, R)) {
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
    if (isUnionMemberName(Source)) {
      Rejected.push_back(Name); // its uses are not errors too
      error(Range.Start,
            "'" + Name +
                "' is a member of a union without a name, which a "
                "lambda cannot capture, as in C++; capture a reference to it, "
                "'&" +
                Name + " = " + Name + "', or a copy, '" + Name + " = " + Name +
                "'",
            Range);
      return false;
    }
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
      }
      W.FieldType = Type;
    }
    Wants.push_back(W);
    return true;
  };

  // "x = e" and "&x = e": a member made from e, as "auto x = e;" and
  // "auto& x = e;" would make a variable.
  auto InitCapture = [&](llvm::StringRef Name, llvm::SMRange Range, Expr *Init,
                         bool ByRef) -> bool {
    TypedChecker C(*this, typedBody());
    Operand Value = C.settle(C.check(Init));
    if (!Value)
      return false;
    QualType T = Value.type();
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
      if (!Value.isLValue()) {
        error(Init->getLoc(),
              "'&" + Name + " = ...' refers to an object, and this is a "
              "temporary value; capture it by copy: '" + Name + " = ...'",
              Init->getRange());
        return false;
      }
      W.FieldType = Ctx.getPointerType(T);
    } else {
      W.FieldType = T.withoutConst();
      if (!C.initialize(Value, W.FieldType) ||
          !checkDestroy(W.FieldType, Init->getLoc(), Init->getRange()))
        return false;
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
        auto *Element = Ctx.create<PackElementExpr>(C.Init, Kept, K);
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
      else if (OutOfReach.contains(D))
        rejectOutOfReach(D, C.Range);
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
  StaticNames Statics;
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
    // "f(Is, Is...)" inside an expansion of the values Is: the body finds
    // the pack, and which element it is at (Surroundings::Expanding).
    if (Found && isa<ConstantDecl>(Found))
      if (const PackDecl *Pack = findPack(U.Name);
          Pack && currentElement(Pack) == Found)
        continue;
    if (auto *C = llvm::dyn_cast_or_null<ConstantDecl>(Found)) {
      // One an enclosing lambda has: the same constant here.
      Constants.push_back(C);
      Constant = true;
    } else if (auto *V = llvm::dyn_cast_or_null<VarDecl>(Found)) {
      if (ConstantDecl *C = localConstant(V)) {
        Constants.push_back(C);
        Constant = true;
      }
    }
    if (Captured(U.Name) || (Constant && !U.AddressTaken))
      continue;
    if (auto *V = llvm::dyn_cast_or_null<VarDecl>(lookup(U.Name));
        V && V->isStaticLocal()) {
      addStatic(V, Statics);
      continue;
    }
    // A pack the body expands: all of it, as "xs..." would. It may name the
    // element an expansion around the lambda is at as well.
    if (const PackDecl *Pack = localPack(U.Name);
        Pack && (U.Expanded || lookup(U.Name) == Pack)) {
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
      !inStaticMember() && (!Enclosing || Enclosing->ThisField)) {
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
    // "Base::f()", "Base::m".
    for (EnumeratorExpr *Q : E->getQualifiedUses())
      UsesThis = UsesThis || mayNameObjectMember(Q, E, Owner);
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
  llvm::SmallVector<unsigned, 2> Elements;
  for (const auto &[Pack, Element] : PackIndices)
    Elements.push_back(Element);
  Info->Elements = Ctx.copyArray<unsigned>(Elements);
  // For the body, also those around an enclosing lambda. A pack captured
  // whole is a pack of the closure type there (see below).
  llvm::SmallVector<std::pair<const PackDecl *, unsigned>, 4> Expanding;
  if (const ClosureInfo *C = currentClosure())
    Expanding.append(C->Expanding.begin(), C->Expanding.end());
  Expanding.append(PackIndices.begin(), PackIndices.end());
  Info->Variable = CurFunction ? nullptr : LambdaVariable;
  if (Owner && !inStaticMember()) {
    llvm::SaveAndRestore<bool> AnyObject(Unevaluated, true);
    Info->OuterObject = implicitObjectType();
  }
  Info->Captures = Ctx.copyArray<ClosureCapture>(Captures);
  // What the enclosing code's names mean that a body checked later still
  // sees: the template parameters, which are in the scopes in front of the
  // function's own.
  llvm::SmallVector<Decl *, 8> Outer;
  for (const Scope &S : scopesWithin(AroundPiece))
    for (auto &Entry : S.Names)
      Outer.push_back(Entry.second);
  // Where they are bound again the last one of a name counts.
  std::reverse(Outer.begin(), Outer.end());
  // The packs of the enclosing code the lambda does not capture: the body
  // can still say how many elements they have, "sizeof...(xs)", which does
  // not use them, as in C++. Every other use of one is a capture.
  llvm::StringMap<Decl *> Sizes;
  if (const ClosureInfo *C = currentClosure(); C && currentClass())
    for (PackDecl *P : currentClass()->getFieldPacks())
      Sizes[P->getName()] = P;
  llvm::StringSet<> Seen;
  for (const Scope &S : scopesWithin(CurScope, AroundPiece))
    for (auto &Entry : S.Names)
      if (isa<PackDecl>(Entry.second) && Seen.insert(Entry.first()).second)
        Sizes[Entry.first()] = Entry.second;
  llvm::SmallVector<Decl *, 2> SizeOnly;
  for (auto &Entry : Sizes)
    if (!Captured(Entry.first())) // "[xs]" in an expansion: an element
      SizeOnly.push_back(Entry.second);
  Outer.append(SizeOnly.begin(), SizeOnly.end());
  Outer.append(Constants.begin(), Constants.end());
  for (const StaticLocalRef &S : Statics.Vars)
    Outer.push_back(const_cast<VarDecl *>(S.Var));
  for (const BindingInfo *Bound : Statics.Bindings)
    Outer.push_back(const_cast<VarDecl *>(Bound->Name));
  Outer.append(TypeOnly.begin(), TypeOnly.end());
  Info->Outer = Ctx.copyArray<Decl *>(Outer);
  Info->StaticLocals = Ctx.copyArray<StaticLocalRef>(Statics.Vars);
  Info->StaticBindings = Ctx.copyArray<const BindingInfo *>(Statics.Bindings);
  rememberPlace(*Info);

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
  // of operator() is known. A generic one converts to a pointer to any
  // instance of its operator(): there the conversion is a template too.
  FunctionDecl *ToPointer = nullptr;
  auto *CallOperator =
      Generic ? cast<FunctionDecl>(Generic->getPattern()) : Call;
  if (Fields.empty() && !CallOperator->isExplicitObject()) {
    ToPointer = makeClosureConversion(CallOperator, CurModule, E->getLoc(),
                                      E->getRange());
    if (Call) {
      Call->setStatic();
      Methods.push_back(ToPointer);
    }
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
    llvm::SmallVector<TemplateDecl *, 2> Templates{Generic};
    if (ToPointer) {
      auto *Conversion = Ctx.create<TemplateDecl>(
          ToPointer->getName(), Generic->getNameLoc(), Generic->getParams(),
          ToPointer, Generic->getRange());
      Conversion->setModule(CurModule);
      Conversion->setFile(CurFile);
      Conversion->setOuterClass(R);
      Templates.push_back(Conversion);
    }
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
      bool Made = llvm::any_of(Wants, [&](const Wanted &W) {
        return W.Name == Name && W.Init; // "...xs = e": another pack
      });
      if (const PackDecl *Pack = Made ? nullptr : localPack(Name))
        if (std::optional<unsigned> At = currentIndex(Pack);
            At && *At < Elements.size())
          Expanding.push_back({FieldPacks.back(), *At});
    }
    R->setFieldPacks(Ctx.copyArray<PackDecl *>(FieldPacks));
  }
  Info->Expanding =
      Ctx.copyArray<std::pair<const PackDecl *, unsigned>>(Expanding);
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
  Body->setMadeFor(E, PackIndices, R->getType());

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
        Scope Params(CurScope);
        for (ParamDecl *P : Call->getParams())
          if (!P->getName().empty() && P->getType())
            CurScope->Names[P->getName()] = P;
        Holds = isSatisfied(Clause, &Why);
      }
      if (!Holds)
        UnsatisfiedClosureCalls[Call] = Why;
    }
    // The body sees what the enclosing function sees from outside it, and
    // the captures, as members of the closure type; not the enclosing
    // function's own scopes.
    {
      llvm::SaveAndRestore<Scope *> Outside(CurScope, AroundPiece);
      Scope Others(CurScope);
      Others.Lambda = Info;
      for (Decl *P : SizeOnly)
        Others.Names[P->getName()] = P;
      for (Decl *C : Constants)
        Others.Names[C->getName()] = C;
      for (const StaticLocalRef &S : Statics.Vars)
        Others.Names[S.Var->getName()] = const_cast<VarDecl *>(S.Var);
      for (const BindingInfo *Bound : Statics.Bindings)
        Others.Names[Bound->Name->getName()] =
            const_cast<VarDecl *>(Bound->Name);
      for (ParamDecl *P : TypeOnly)
        Others.Names[P->getName()] = P;
      llvm::SaveAndRestore<DiagTrap *> NoTrap(Trap, nullptr);
      llvm::SaveAndRestore<bool> Evaluated(Unevaluated, false);
      // Also where the enclosing function of another module is checked
      // only for its return type: the code that gets the closure object
      // calls this operator(), and it is this module's to make.
      llvm::SaveAndRestore<bool> MakeCode(OnlyForReturnType, false);
      checkFunctionBody(Call);
    }
    // "auto" that could not be worked out leaves no type to convert to.
    if (ToPointer && Call->getReturnType() &&
        !Call->hasPendingReturnType()) {
      if (QualType Fn = functionTypeOf(Call)) {
        ToPointer->setReturnType(Ctx.getPointerType(Fn));
        finishClosureConversion(ToPointer);
      }
    }
  }
  return R->getType();
}

FunctionDecl *Sema::makeClosureConversion(FunctionDecl *Call,
                                          const ModuleDecl *M, llvm::SMLoc Loc,
                                          llvm::SMRange Range) {
  auto *F = Ctx.create<FunctionDecl>(
      nullptr, "operator fn", Loc, llvm::ArrayRef<ParamDecl *>(), nullptr,
      /*IsExternC=*/false, /*IsVariadic=*/false, Range);
  F->setModule(M);
  F->setConst(true);
  F->setConversion();
  F->setConverting();
  F->setImplicit();
  F->setClosureCall(Call);
  return F;
}

void Sema::finishClosureConversion(FunctionDecl *F) {
  // The pointer is to operator(): of an immediate one, only code that runs
  // while compiling may have it.
  const FunctionDecl *Call = F->getClosureCall();
  if (Call->isConsteval())
    F->setConsteval();
  else if (Call->isImmediate())
    F->setEscalation(Call->getEscalation(), Call);
  if (!OnBodyChecked || !isBodySound(Call))
    return;
  CodeRecord Empty;
  OnBodyChecked(F, Empty.typed());
}

FunctionDecl *Sema::closureConversionTo(const RecordDecl *Closure, QualType To,
                                        llvm::SMLoc Loc) {
  if (!To->isFunctionPointer())
    return nullptr;
  const auto *Wanted = cast<FunctionType>(To->getPointee().getType());
  const TemplateDecl *Calls[] = {Closure->getMemberTemplates().front()};
  FunctionDecl *Call = chooseFunction({{}, Calls, {}}, Wanted, Loc, {});
  if (!Call)
    return nullptr;
  FunctionDecl *&F = ClosureConversions[Call];
  if (!F) {
    F = makeClosureConversion(Call, Call->getModule(), Closure->getNameLoc(),
                              Closure->getRange());
    F->setParent(Closure);
    F->setReturnType(Ctx.getPointerType(functionTypeOf(Call)));
    F->setKnown(Property::Type);
  }
  return F;
}

void Sema::useClosureConversion(FunctionDecl *F) {
  // That of a lambda that is not generic is finished with the lambda.
  FunctionDecl *Call = F->getClosureCall();
  if (!Call->isInstantiated() || !Call->getTemplate())
    return;
  markUsed(Call);
  if (!BodiesChecked.insert(F).second)
    return;
  prepareBody(Call);
  finishClosureConversion(F);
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
