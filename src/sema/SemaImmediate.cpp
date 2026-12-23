//===--- SemaImmediate.cpp - consteval functions ----------------------------===//
//
// Immediate functions (spec §10): consteval functions, and those that
// become immediate because of what their body needs (C++23 P2564). They
// have no code in the program: every call of one outside an immediate
// function context is computed while compiling, and the program gets the
// value.
//
// Which call has to be computed is only known once the code around it is:
// "f(sq(x))" with f consteval computes f(...) as a whole, and sq(x) need
// not be a constant on its own; and in a function that can become
// immediate, a call that is not a constant makes it so. So a call that
// cannot be computed, or the name of an immediate function used as a
// value, waits (PendingImmediate) until the end of the body, default
// argument or default member initializer it is in.
//
//===----------------------------------------------------------------------===//

#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "ast/Expr.h"
#include "basic/Diagnostic.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;

bool Sema::inImmediateContext() const {
  // A default argument or default member initializer where it is
  // written: computed where it is used.
  if (DeferImmediates)
    return true;
  // What is never evaluated, what is only asked about, and code that only
  // runs while compiling: a constant's value, a static_assert, the first
  // branch of "if consteval", where an immediate invocation is part of
  // the computation around it (P2564 makes that part of an immediate
  // function context).
  if (Unevaluated || Trap || onlyWhileCompiling())
    return true;
  // The body of an immediate function: its calls run when it does.
  return CurFunction && CurFunction->isImmediate();
}

bool Sema::deferImmediate(UseComputation C) {
  if (!DeferImmediates)
    return false;
  // Not evaluated, or computed with what is around it.
  if (Unevaluated || Trap || onlyWhileCompiling())
    return true;
  if (C.TheKind != UseComputation::Default && C.TheKind != UseComputation::Builtin &&
      !isImmediateFunction(C.Fn))
    return true;
  C.Owner = DeferOwner;
  bool Covers = C.TheKind == UseComputation::Call ||
                C.TheKind == UseComputation::Conversion ||
                C.TheKind == UseComputation::Builtin ||
                C.TheKind == UseComputation::CopyOf;
  if (Covers)
    Body->coverPerUse(DeferOwner, C.E->getRange());
  if (!C.Loc.isValid() && C.E)
    C.Loc = C.E->getLoc();
  Body->addPerUse(C);
  DeferredImmediate = true;
  return true;
}

bool Sema::canEscalate(const FunctionDecl *F) {
  if (F->isConsteval() || F->getCanonical()->isConsteval())
    return false;
  if (F->isInClosure())
    return true;
  // A defaulted special member function ([expr.const]/17.2), unless its
  // class has virtual bases, which leave it no constexpr constructors.
  if (F->isDefaulted())
    return !F->getParent() || !F->getParent()->hasVirtualBases();
  return F->isInstantiated() &&
         (F->isConstexpr() || F->getCanonical()->isConstexpr());
}

bool Sema::isImmediateFunction(const FunctionDecl *F) {
  if (!F)
    return false;
  if (F->isImmediate() || F->getCanonical()->isImmediate())
    return true;
  if (!canEscalate(F))
    return false;
  // Its body says. One being checked now, that calls itself, is not
  // immediate yet, as in clang. It is used here, which its errors lead
  // back to (noteUses).
  markUsed(F);
  const FunctionDecl *Def = prepareBody(F);
  return Def && Def->isImmediate();
}

/// "'sq'", or for the operator() of a lambda "the lambda's 'operator()'".
static std::string nameOf(const FunctionDecl *F) {
  if (F->isInClosure())
    return "the lambda's '" + F->getName().str() + "'";
  return "'" + F->getName().str() + "'";
}

std::string Sema::describeImmediate(const FunctionDecl *F) {
  if (F->isConsteval() || F->getCanonical()->isConsteval())
    return "consteval " + nameOf(F);
  return nameOf(F) + ", an immediate function,";
}

void Sema::noteImmediate(const FunctionDecl *F) {
  // Down the functions that made each other immediate, a few deep.
  for (unsigned Depth = 0; F && Depth != 4; ++Depth) {
    if (!F->isImmediate() && F->getCanonical()->isImmediate())
      F = F->getCanonical();
    if (F->isConsteval()) {
      note(F->getNameLoc(), nameOf(F) + " is declared consteval here");
      return;
    }
    if (!F->getEscalation().isValid())
      return;
    const FunctionDecl *By = F->getEscalatedBy();
    note(F->getEscalation(),
         nameOf(F) + " is an immediate function because of this: it needs " +
             (By ? nameOf(By) : std::string("'std::is_within_lifetime'")) +
             " with what is only known when it is called (C++23 P2564)");
    F = By;
  }
}

Sema::ConstantRun Sema::runDefault(const RecordDecl *R) {
  return RunConstant(typedDefault(R->getType()), R->getType(), typedBody(), CurFunction,
                     /*Destroy=*/false);
}

const ConstValue *Sema::runImmediate(const Expr *E, QualType T,
                                     const llvm::Twine &What,
                                     std::vector<HeldDiag> &Diags) {
  llvm::SaveAndRestore<std::vector<HeldDiag> *> Hold(Held, &Diags);
  // Its value is a temporary of the program, destroyed when the program
  // runs, not while compiling (hence "Constinit").
  return runConstant(E, T, What, /*Quiet=*/false, /*Constinit=*/true,
                     /*Cache=*/false, /*Immediate=*/true);
}

void Sema::coverImmediates(llvm::SMRange Range) {
  if (PendingImmediates.empty() || !Range.isValid())
    return;
  llvm::erase_if(PendingImmediates, [&](const PendingImmediate &P) {
    const char *At = P.Loc.getPointer();
    return Range.Start.getPointer() <= At && At <= Range.End.getPointer();
  });
}

const FunctionDecl *Sema::findImmediateAddress(const ConstValue *V) {
  if (!V)
    return nullptr;
  if (V->TheKind == ConstValue::Function && V->Fn &&
      (V->Fn->isImmediate() || V->Fn->getCanonical()->isImmediate()))
    return V->Fn;
  for (const ConstValue *M : V->Members)
    if (const FunctionDecl *F = findImmediateAddress(M))
      return F;
  return nullptr;
}

void Sema::checkImmediateCall(const Expr *E, const FunctionDecl *F,
                              QualType T) {
  if (!F || !T)
    return;
  UseComputation U;
  U.TheKind = UseComputation::Call;
  U.E = E;
  U.Fn = F;
  U.T = T;
  if (deferImmediate(U) || inImmediateContext() || !isImmediateFunction(F))
    return;
  coverImmediates(E->getRange());
  computeImmediateCall(E, F, T);
}

void Sema::computeImmediateCall(const Expr *E, const FunctionDecl *F,
                                QualType T) {
  std::vector<HeldDiag> Diags;
  const ConstValue *V = runImmediate(
      E, T, "the value of this call of " + describeImmediate(F), Diags);
  if (V) {
    if (const FunctionDecl *Fn = findImmediateAddress(V)) {
      PendingImmediate P{E->getLoc(), E->getRange(), F, {}};
      P.Diags.push_back(
          {HeldDiag::Error, E->getLoc(),
           "this call of " + describeImmediate(F) +
               " gives the address of '" + Fn->getName().str() +
               "', which is immediate: it has no code in the program, so "
               "its address cannot be used when the program runs",
           {E->getRange()}});
      PendingImmediates.push_back(std::move(P));
      return;
    }
    Body->setImmediate(E, V);
    return;
  }
  // Nothing to say: errors elsewhere left the code unable to run.
  if (Diags.empty())
    return;
  PendingImmediates.push_back({E->getLoc(), E->getRange(), F, std::move(Diags)});
}

void Sema::checkImmediateConversion(const Expr *E, const UserConversion &C) {
  // The value of the whole conversion: what the function gives, converted
  // further if it needs to be.
  QualType T = C.LValue ? Ctx.getReferenceType(C.Ty)
                        : (C.Converted ? C.Converted : C.Ty);
  UseComputation U;
  U.TheKind = UseComputation::Conversion;
  U.E = E;
  U.Fn = C.Fn;
  U.T = T;
  if (deferImmediate(U) || inImmediateContext() ||
      !isImmediateFunction(C.Fn))
    return;
  coverImmediates(E->getRange());
  computeImmediateConversion(E, C.Fn, T);
}

void Sema::computeImmediateConversion(const Expr *E, const FunctionDecl *Fn,
                                      QualType T) {
  std::vector<HeldDiag> Diags;
  const ConstValue *V =
      runImmediate(E, T,
                   "the value of this conversion by " + describeImmediate(Fn),
                   Diags);
  if (V && !findImmediateAddress(V)) {
    Body->setConvertedImmediate(E, V);
    return;
  }
  if (V)
    Diags.push_back({HeldDiag::Error, E->getLoc(),
                     "this conversion by " + describeImmediate(Fn) +
                         " gives the address of an immediate function, "
                         "which has no code in the program",
                     {E->getRange()}});
  if (Diags.empty())
    return;
  PendingImmediates.push_back(
      {E->getLoc(), E->getRange(), Fn, std::move(Diags)});
}

void Sema::checkImmediateName(const Expr *E, const FunctionDecl *F) {
  if (!F)
    return;
  UseComputation U;
  U.TheKind = UseComputation::Name;
  U.E = E;
  U.Fn = F;
  if (deferImmediate(U) || inImmediateContext() || !isImmediateFunction(F))
    return;
  // An error at the end, unless a call computed while compiling has it
  // as an argument, or the function it is in becomes immediate.
  PendingImmediates.push_back({E->getLoc(), E->getRange(), F, {}});
}

void Sema::checkImmediateBuiltin(const Expr *E, QualType T,
                                 llvm::StringRef Name) {
  UseComputation U;
  U.TheKind = UseComputation::Builtin;
  U.E = E;
  U.T = T;
  U.BuiltinName = Name;
  if (deferImmediate(U) || inImmediateContext())
    return;
  coverImmediates(E->getRange());
  computeImmediateBuiltin(E, T, Name);
}

void Sema::computeImmediateBuiltin(const Expr *E, QualType T,
                                   llvm::StringRef Name) {
  std::vector<HeldDiag> Diags;
  const ConstValue *V = runImmediate(
      E, T, "the value of this call of '" + Name + "', which is consteval,",
      Diags);
  if (V) {
    Body->setImmediate(E, V);
    return;
  }
  if (Diags.empty())
    return;
  PendingImmediates.push_back(
      {E->getLoc(), E->getRange(), nullptr, std::move(Diags)});
}

void Sema::checkImmediateDefault(const RecordDecl *R, llvm::SMLoc Loc) {
  // A constructor the compiler writes makes each member its own way; an
  // immediate one among those is asked about for that member.
  // A defaulted one is immediate when what it does for the members is
  // ([expr.const]/17.2), and then makes the whole object.
  const FunctionDecl *Ctor = R->getDefaultConstructor();
  if (!Ctor || (Ctor->isDefaulted() && !isImmediateFunction(Ctor)))
    return;
  UseComputation U;
  U.TheKind = UseComputation::DefaultObject;
  U.Fn = Ctor;
  U.R = R;
  U.Loc = Loc;
  if (deferImmediate(U) || inImmediateContext() ||
      !isImmediateFunction(Ctor))
    return;
  computeImmediateDefault(R, Ctor, Loc);
}

void Sema::computeImmediateDefault(const RecordDecl *R,
                                   const FunctionDecl *Ctor,
                                   llvm::SMLoc UseLoc) {
  if (Body->defaultValueOf(R) || !RunConstant || !isWhole())
    return;
  // Made the same way each time: once for the code being checked.
  ConstantRun Run =
      runDefault(R);
  if (Run.Value) {
    setDefaultObject(R, Run.Value);
    return;
  }
  std::string What = "an object of '" + R->getName().str() +
                     "' made without a value is made by " +
                     describeImmediate(Ctor) +
                     " while compiling, and computing it ";
  PendingImmediate P{UseLoc, {}, Ctor, {}};
  P.Diags.push_back({HeldDiag::Error, UseLoc,
                     Run.NotConstant
                         ? What + "needs what is only known when the "
                                  "program runs"
                         : What + Run.Message,
                     {}});
  if (Run.Loc.isValid() && Run.Loc != UseLoc)
    P.Diags.push_back({HeldDiag::Note, Run.Loc, "the computation stops here",
                       {}});
  for (const auto &[Loc, Text] : Run.Notes)
    P.Diags.push_back({HeldDiag::Note, Loc, Text, {}});
  PendingImmediates.push_back(std::move(P));
}

void Sema::computeWholeObject(const RecordDecl *R, const InitListExpr *E,
                               size_t Before, llvm::SMLoc Loc) {
  if (PendingImmediates.size() <= Before || inImmediateContext() ||
      !RunConstant)
    return;
  // Only what needs the object: the rest cannot be computed with it
  // either, and is said best where it is.
  bool NeedsObject = false;
  for (size_t I = Before; I != PendingImmediates.size(); ++I)
    for (const HeldDiag &D : PendingImmediates[I].Diags)
      NeedsObject |= D.NoObject;
  if (!NeedsObject)
    return;
  // Made without an expression, the object can only be computed in a
  // program that can run; in one with errors, what the members would say
  // is beside the point, as the whole is what C++ computes.
  if (!E && !isWhole()) {
    PendingImmediates.resize(Before);
    return;
  }
  const FunctionDecl *Callee = PendingImmediates[Before].Callee;
  std::string Why =
      E ? "this initialization is an immediate invocation, computed while "
          "compiling as a whole: a default member value it uses needs " +
              (Callee ? describeImmediate(Callee) : std::string("an immediate "
                                                                "function")) +
              " with the object ([expr.const]/15)"
        : "the constructor the compiler writes for '" + R->getName().str() +
              "' is an immediate function, so the object is computed while "
              "compiling as a whole: a default member value needs " +
              (Callee ? describeImmediate(Callee) : std::string("an immediate "
                                                                "function")) +
              " with the object ([expr.const]/17.2)";
  std::vector<HeldDiag> Diags;
  const ConstValue *V = nullptr;
  if (E) {
    V = runImmediate(E, R->getType(), "the value of this initialization",
                     Diags);
  } else if (!Body->defaultValueOf(R)) {
    ConstantRun Run =
        runDefault(R);
    V = Run.Value;
    if (!V && (Run.NotConstant || !Run.Message.empty())) {
      Diags.push_back({HeldDiag::Error, Loc,
                       "an object of '" + R->getName().str() +
                           "' made without a value has to be a constant, "
                           "and computing it " +
                           (Run.NotConstant ? std::string("needs what is only "
                                                          "known when the "
                                                          "program runs")
                                            : Run.Message),
                       {}});
      if (Run.Loc.isValid() && Run.Loc != Loc)
        Diags.push_back(
            {HeldDiag::Note, Run.Loc, "the computation stops here", {}});
      for (const auto &[At, Text] : Run.Notes)
        Diags.push_back({HeldDiag::Note, At, Text, {}});
    }
  } else {
    V = Body->defaultValueOf(R);
  }
  if (V && findImmediateAddress(V))
    V = nullptr; // reported in their place below, by what made it
  if (V) {
    PendingImmediates.resize(Before);
    if (E)
      Body->setImmediate(E, V);
    else
      setDefaultObject(R, V);
    return;
  }
  // Errors elsewhere: what is pending says enough.
  if (Diags.empty())
    return;
  Diags.push_back({HeldDiag::Note, Loc, Why, {}});
  PendingImmediates.resize(Before);
  PendingImmediate P{Loc, E ? E->getRange() : llvm::SMRange(Loc, Loc), Callee,
                     std::move(Diags)};
  P.AtUse = true;
  PendingImmediates.push_back(std::move(P));
}

bool Sema::checkImmediateCopyOf(const Expr *E, const FunctionDecl *Ctor,
                                QualType T) {
  if (Ctor->isDefaulted())
    return false;
  UseComputation U;
  U.TheKind = UseComputation::CopyOf;
  U.E = E;
  U.Fn = Ctor;
  U.T = T;
  if (deferImmediate(U))
    return isImmediateFunction(Ctor);
  if (inImmediateContext() || !isImmediateFunction(Ctor))
    return false;
  coverImmediates(E->getRange());
  computeImmediateCopyOf(E, Ctor, T);
  return true;
}

void Sema::computeImmediateCopyOf(const Expr *E, const FunctionDecl *Ctor,
                                  QualType T) {
  std::vector<HeldDiag> Diags;
  const ConstValue *V = runImmediate(
      E, T, "the value of this copy by " + describeImmediate(Ctor), Diags);
  if (V)
    Body->setConvertedImmediate(E, V);
  else if (!Diags.empty())
    PendingImmediates.push_back(
        {E->getLoc(), E->getRange(), Ctor, std::move(Diags)});
}

void Sema::checkImmediateCopy(const FunctionDecl *Fn, bool Assign) {
  if (CopyComputed && !Assign)
    return;
  UseComputation U;
  U.TheKind = UseComputation::Copy;
  U.Fn = Fn;
  U.Assign = Assign;
  U.Loc = UseLoc;
  if (deferImmediate(U) || inImmediateContext() || !isImmediateFunction(Fn))
    return;
  pendImmediateCopy(Fn, Assign, UseLoc);
}

void Sema::pendImmediateCopy(const FunctionDecl *Fn, bool Assign,
                             llvm::SMLoc UseLoc) {
  // What is copied is an object of the program, whose value the compiler
  // does not have; "T{x}" with x a constant is a call of the constructor,
  // and computed as one.
  PendingImmediate P{UseLoc, {}, Fn, {}};
  P.Diags.push_back(
      {HeldDiag::Error, UseLoc,
       std::string(Assign ? "assigning" : "copying or moving") +
           " an object of '" + Fn->getParent()->getName().str() +
           "' here runs " + describeImmediate(Fn) +
           " when the program runs, but an immediate function has no code "
           "in the program",
       {}});
  PendingImmediates.push_back(std::move(P));
}

std::string Sema::immediateNameMessage(const FunctionDecl *F) {
  return nameOf(F) + " is " +
         (F->isConsteval() || F->getCanonical()->isConsteval()
              ? "consteval"
              : "an immediate function") +
         ": it has no code in the program, so outside code that runs "
         "while compiling it can only be called, and its address cannot be "
         "taken";
}

void Sema::reportImmediate(PendingImmediate &P) {
  if (P.Diags.empty()) {
    // A name.
    error(P.Loc, immediateNameMessage(P.Callee), P.Range);
    noteImmediate(P.Callee);
    return;
  }
  for (HeldDiag &D : P.Diags)
    switch (D.TheKind) {
    case HeldDiag::Error: {
      llvm::SaveAndRestore<bool> Value(ValueOnly, D.Harmless);
      llvm::SaveAndRestore<bool> Reporting(ReportingValue, D.Harmless);
      error(D.Loc, D.Msg, D.Ranges);
      break;
    }
    case HeldDiag::Warning:
      warning(D.Loc, D.Msg, D.Ranges);
      break;
    case HeldDiag::Note:
      note(D.Loc, D.Msg);
      break;
    }
  // What is to blame is somewhere in the call: say which call.
  if (!P.AtUse && P.Diags.front().Loc != P.Loc)
    note(P.Loc, "in this call, which is computed while compiling");
  if (P.Callee && !P.Callee->isConsteval() &&
      !P.Callee->getCanonical()->isConsteval())
    noteImmediate(P.Callee);
}

void Sema::finishImmediates(FunctionDecl *F) {
  std::vector<PendingImmediate> Pending = std::move(PendingImmediates);
  PendingImmediates.clear();
  if (Pending.empty())
    return;
  // It becomes immediate: what it does is then computed where it is
  // called, with what is known there.
  if (F && canEscalate(F) && !F->isImmediate()) {
    F->setEscalation(Pending.front().Loc, Pending.front().Callee);
    return;
  }
  for (PendingImmediate &P : Pending)
    reportImmediate(P);
}

//===----------------------------------------------------------------------===//
// Default code, computed where it is used
//===----------------------------------------------------------------------===//

std::string Sema::describeUse(const UseComputation &U) {
  if (const auto *P = dyn_cast<ParamDecl>(U.Used))
    return "in the default argument of '" + P->getName().str() + "' of '" +
           U.Fn->getName().str() + "', which this call uses";
  std::string Member =
      "in the default value of member '" + U.Used->getName().str() + "'";
  if (U.R)
    return Member + ", which the constructor the compiler writes for '" +
           U.R->getName().str() + "' uses";
  if (U.Fresh)
    return Member + ", which this constructor uses";
  return Member + ", which this initialization uses";
}

void Sema::computeForUse(const UseComputation &C) {
  switch (C.TheKind) {
  case UseComputation::Call:
    return computeImmediateCall(C.E, C.Fn, C.T);
  case UseComputation::Conversion:
    return computeImmediateConversion(C.E, C.Fn, C.T);
  case UseComputation::Builtin:
    return computeImmediateBuiltin(C.E, C.T, C.BuiltinName);
  case UseComputation::CopyOf:
    return computeImmediateCopyOf(C.E, C.Fn, C.T);
  case UseComputation::DefaultObject:
    return computeImmediateDefault(C.R, C.Fn, C.Loc);
  case UseComputation::Copy:
    return pendImmediateCopy(C.Fn, C.Assign, C.Loc);
  case UseComputation::Name:
    PendingImmediates.push_back({C.E->getLoc(), C.E->getRange(), C.Fn, {}});
    return;
  case UseComputation::Default:
    return useDefault(C.Used, C.Fn, C.Loc, C.Fresh, C.R);
  }
}

void Sema::inDefaultCode(const Decl *D, const FunctionDecl *F, BodyInfo *Info,
                         llvm::function_ref<void()> Check) {
  if (const auto *P = dyn_cast<ParamDecl>(D))
    return asDefaultArg(F->getCanonical(), P, Info, Check);
  const RecordDecl *R = cast<FieldDecl>(D)->getParent();
  auto InClass = [&] {
    PieceSwitch Own(*this);
    llvm::SaveAndRestore<const RecordDecl *> In(CurRecord, R);
    DefaultInitClass = R;
    Body = Info;
    AroundPiece = CurScope;
    beginStatement();
    Check();
  };
  if (R->isInstantiated())
    return inClassOf(R, InClass);
  ContextSwitch Switch(*this);
  CurModule = const_cast<ModuleDecl *>(R->getModule());
  CurFile = Switch.outer().CurFile;
  InstantiationDepth = Switch.outer().InstantiationDepth;
  inClassOf(R, InClass);
}

void Sema::useDefault(const Decl *D, const FunctionDecl *F, llvm::SMLoc Loc,
                      bool Fresh, const RecordDecl *Implicit) {
  if (DefaultUsesElsewhere)
    return;
  const BodyInfo *Written;
  if (const auto *P = dyn_cast<ParamDecl>(D)) {
    if (!P->isComputedPerUse())
      return;
    Written = P->getBodyInfo();
  } else {
    const auto *M = cast<FieldDecl>(D);
    if (!M->isComputedPerUse())
      return;
    Written = M->getParent()->getBodyInfo();
  }
  if (!Written)
    return;
  UseComputation U;
  U.TheKind = UseComputation::Default;
  U.Used = D;
  U.Fn = F;
  U.R = Implicit;
  U.Loc = Loc;
  U.Fresh = Fresh;
  // Default code used by default code: part of the use of that.
  if (deferImmediate(U) || inImmediateContext())
    return;
  UseSite Outer = CurrentSite;
  if (Fresh || !CurrentSite.Loc.isValid())
    CurrentSite = {Loc, Fresh ? F : CurFunction, Implicit, Body->whole()};
  BodyInfo *Root = CurrentSite.Root;
  // Once for each use: the code using it may be checked more than once
  // (an argument against each candidate), and it is the same use.
  if (!Root->usedDefaultOf(CurrentSite.Loc, D)) {
    BodyInfo *Use = Ctx.createBodyInfo();
    *Use = *Written;
    Use->clearPerUse();
    Use->Typed = std::make_shared<hir::Body>();
    Root->setUsedDefault(CurrentSite.Loc, D, Use);
    size_t Before = PendingImmediates.size();
    // Where it is written, but as part of the same question and use.
    QuestionContext Asked = *this;
    UseSite Site = CurrentSite;
    inDefaultCode(D, F, Use, [&] {
      static_cast<QuestionContext &>(*this) = Asked;
      CurrentSite = Site;
      for (const UseComputation &C : Written->perUse())
        if (C.Owner == D)
          computeForUse(C);
      if (const auto *P = dyn_cast<ParamDecl>(D))
        buildTypedDefault(P, P->getDefaultArg(), P->getType());
      else
        buildTypedDefault(D, cast<FieldDecl>(D)->getDefaultInit(),
                          cast<FieldDecl>(D)->getType());
    });
    if (!Root->Typed)
      Root->Typed = std::make_shared<hir::Body>();
    Root->Typed->setUsedDefault(CurrentSite.Loc, D, Use->Typed.get());
    // What cannot be computed is reported where the code is used, which
    // is what C++ computes it for, unless that is computed as a whole.
    for (size_t I = Before; I < PendingImmediates.size(); ++I) {
      PendingImmediate &P = PendingImmediates[I];
      if (!P.AtUse) {
        if (P.Diags.empty())
          P.Diags.push_back({HeldDiag::Error, P.Loc,
                             immediateNameMessage(P.Callee),
                             {P.Range}});
        else if (P.Diags.front().Loc != P.Loc)
          P.Diags.push_back({HeldDiag::Note, P.Loc,
                             "in this call, which is computed while compiling",
                             {}});
        P.AtUse = true;
      }
      P.Diags.push_back({HeldDiag::Note, Loc, describeUse(U), {}});
      P.Loc = Loc;
      P.Range = llvm::SMRange(Loc, Loc);
    }
  }
  CurrentSite = Outer;
}

bool Sema::checkDefaultCircle(const RecordDecl *R, llvm::SMLoc Loc,
                              llvm::ArrayRef<bool> Given) {
  if (!DefaultOf || Unevaluated)
    return true;
  for (const FieldDecl *M : R->getFields()) {
    if (!M->getDefaultInit() ||
        (M->getIndex() < Given.size() && Given[M->getIndex()]) ||
        (R->isUnion() && M != R->getDefaultUnionMember()))
      continue;
    DefaultUses[DefaultOf].insert(M);
    // Whether M leads back to the member this is the value of.
    llvm::SmallSetVector<const FieldDecl *, 8> Reached;
    Reached.insert(M);
    for (size_t I = 0; I != Reached.size(); ++I)
      if (auto It = DefaultUses.find(Reached[I]); It != DefaultUses.end())
        Reached.insert(It->second.begin(), It->second.end());
    if (!Reached.count(DefaultOf))
      continue;
    error(Loc, "the default value of member '" + DefaultOf->getName() +
                   "' makes an object that needs the default value of '" +
                   DefaultOf->getName() + "' again, without end");
    note(M->getNameLoc(),
         "it uses the default value of member '" + M->getName() + "'");
    return false;
  }
  return true;
}

void Sema::useMemberDefaults(const RecordDecl *R, llvm::SMLoc Loc, bool Fresh,
                             const FunctionDecl *Ctor,
                             llvm::ArrayRef<bool> Given) {
  // They are checked once the class is complete, usually after the code
  // that first names it: that has to be now, to know what they compute.
  askDefaultMemberInits(R);
  if (!R->getBodyInfo())
    return;
  if (!Ctor && !checkDefaultCircle(R, Loc, Given))
    return;
  const RecordDecl *Implicit = Fresh && !Ctor ? R : nullptr;
  for (const FieldDecl *M : R->getFields()) {
    if (!M->getDefaultInit() ||
        (M->getIndex() < Given.size() && Given[M->getIndex()]))
      continue;
    // A union holds one member: the one with a default value.
    if (R->isUnion() && M != R->getDefaultUnionMember())
      continue;
    useDefault(M, Ctor, Loc, Fresh, Implicit);
  }
}
