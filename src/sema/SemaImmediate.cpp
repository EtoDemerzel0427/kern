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

bool Sema::inImmediateContext() const {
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

bool Sema::canEscalate(const FunctionDecl *F) {
  if (F->isConsteval() || F->getCanonical()->isConsteval())
    return false;
  if (F->isInClosure())
    return true;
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

const ConstValue *Sema::runImmediate(const Expr *E, QualType T,
                                     const llvm::Twine &What,
                                     std::vector<HeldDiag> &Diags) {
  llvm::SaveAndRestore<std::vector<HeldDiag> *> Hold(Held, &Diags);
  // Its value is a temporary of the program, destroyed when the program
  // runs, not while compiling (hence "Constinit").
  return runConstant(E, T, What, /*Quiet=*/false, /*Constinit=*/true,
                     /*Cache=*/false);
}

void Sema::coverImmediates(llvm::SMRange Range) {
  if (PendingImmediates.empty() || !Range.isValid())
    return;
  llvm::erase_if(PendingImmediates, [&](const PendingImmediate &P) {
    const char *At = P.Loc.getPointer();
    return Range.Start.getPointer() <= At && At <= Range.End.getPointer();
  });
}

namespace {

/// Whether V is, or holds, the address of an immediate function, which
/// has none in the program.
const FunctionDecl *findImmediateAddress(const ConstValue *V) {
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

} // namespace

void Sema::checkImmediateCall(const Expr *E, const FunctionDecl *F,
                              QualType T) {
  if (!F || !T || inImmediateContext() || !isImmediateFunction(F))
    return;
  coverImmediates(E->getRange());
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
  if (inImmediateContext() || !isImmediateFunction(C.Fn))
    return;
  // The value of the whole conversion: what the function gives, converted
  // further if it needs to be.
  QualType T = C.LValue ? Ctx.getReferenceType(C.Ty)
                        : (C.Converted ? C.Converted : C.Ty);
  coverImmediates(E->getRange());
  std::vector<HeldDiag> Diags;
  const ConstValue *V =
      runImmediate(E, T,
                   "the value of this conversion by " +
                       describeImmediate(C.Fn),
                   Diags);
  if (V && !findImmediateAddress(V)) {
    Body->setConvertedImmediate(E, V);
    return;
  }
  if (V)
    Diags.push_back({HeldDiag::Error, E->getLoc(),
                     "this conversion by " + describeImmediate(C.Fn) +
                         " gives the address of an immediate function, "
                         "which has no code in the program",
                     {E->getRange()}});
  if (Diags.empty())
    return;
  PendingImmediates.push_back(
      {E->getLoc(), E->getRange(), C.Fn, std::move(Diags)});
}

void Sema::checkImmediateName(const Expr *E, const FunctionDecl *F) {
  if (!F || inImmediateContext() || !isImmediateFunction(F))
    return;
  // An error at the end, unless a call computed while compiling has it
  // as an argument, or the function it is in becomes immediate.
  PendingImmediates.push_back({E->getLoc(), E->getRange(), F, {}});
}

void Sema::checkImmediateBuiltin(const Expr *E) {
  if (inImmediateContext())
    return;
  coverImmediates(E->getRange());
  std::vector<HeldDiag> Diags;
  const ConstValue *V = runImmediate(
      E, Ctx.getBoolType(),
      "the value of this call of 'std::is_within_lifetime', which is "
      "consteval,",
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

void Sema::checkImmediateDefault(const RecordDecl *R) {
  if (inImmediateContext())
    return;
  // A constructor the compiler writes makes each member its own way; an
  // immediate one among those is asked about for that member.
  const FunctionDecl *Ctor = R->getDefaultConstructor();
  if (!Ctor || Ctor->isDefaulted() || !isImmediateFunction(Ctor))
    return;
  if (Body->defaultValueOf(R) || !RunConstant || !isWhole())
    return;
  // Made the same way each time: once for the code being checked.
  ConstantRun Run =
      RunConstant(nullptr, R->getType(), *Body, CurFunction, false);
  if (Run.Value) {
    Body->setDefaultValue(R, Run.Value);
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

bool Sema::checkImmediateCopyOf(const Expr *E, const FunctionDecl *Ctor,
                                QualType T) {
  if (Ctor->isDefaulted() || inImmediateContext() ||
      !isImmediateFunction(Ctor))
    return false;
  coverImmediates(E->getRange());
  std::vector<HeldDiag> Diags;
  const ConstValue *V = runImmediate(
      E, T, "the value of this copy by " + describeImmediate(Ctor), Diags);
  if (V)
    Body->setConvertedImmediate(E, V);
  else if (!Diags.empty())
    PendingImmediates.push_back(
        {E->getLoc(), E->getRange(), Ctor, std::move(Diags)});
  return true;
}

void Sema::checkImmediateCopy(const FunctionDecl *Fn, bool Assign) {
  if (CopyComputed && !Assign)
    return;
  if (inImmediateContext() || !isImmediateFunction(Fn))
    return;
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

void Sema::reportImmediate(PendingImmediate &P) {
  if (P.Diags.empty()) {
    // A name.
    error(P.Loc,
          nameOf(P.Callee) + " is " +
              (P.Callee->isConsteval() || P.Callee->getCanonical()->isConsteval()
                   ? "consteval"
                   : "an immediate function") +
              ": it has no code in the program, so outside code that runs "
              "while compiling it can only be called, and its address "
              "cannot be taken",
          P.Range);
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
  if (P.Diags.front().Loc != P.Loc)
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
