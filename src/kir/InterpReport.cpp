#include "kir/InterpReport.h"
#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/raw_ostream.h"

using namespace kern;
using namespace kern::kir;

std::string kir::nameOf(const FunctionDecl *F) {
  std::string Name;
  if (const RecordDecl *R = F->getParent())
    Name = R->getName().str() + "::";
  if (F->isDestructor())
    Name += "~";
  return Name + F->getName().str();
}

/// Whether Fr runs code written in the module std: a function of it, a
/// member of one of its classes, or a function made from one of its
/// templates.
static bool inStd(const FrameInfo &Fr) {
  const FunctionDecl *D = Fr.F ? Fr.F->getDecl() : nullptr;
  if (!D)
    return false;
  const ModuleDecl *M =
      D->getTemplate() ? D->getTemplate()->getModule() : D->getOwningModule();
  return M && M->getNamespace() == "std";
}

//===----------------------------------------------------------------------===//
// Failing
//===----------------------------------------------------------------------===//

bool InterpReport::fail(const llvm::Twine &Message) {
  if (Failed)
    return false;
  Failed = true;
  Failure.Message = Message.str();
  Failure.Loc = Loc;
  listCalls();
  return false;
}

// The calls it happened in, innermost first: Stack[I] was called from code
// of Stack[I - 1]. When the standard library stopped the computation, the
// calls made inside the library say nothing the user can act on: only those
// from other code are listed, and the place it stopped is left out if it is
// in the library too. (std::panic called from the user's code stops there.)
void InterpReport::listCalls() {
  std::vector<const FrameInfo *> Shown;
  for (size_t I = Stack.size(); I-- > 1;)
    if (!LibraryStopping || !inStd(*Stack[I - 1]))
      Shown.push_back(Stack[I]);
  if (LibraryStopping && inStd(*Stack.back()))
    Failure.Loc = llvm::SMLoc();
  size_t Calls = Shown.size();
  size_t Limit = Limits.BacktraceLimit;
  for (size_t Depth = 0; Depth != Calls; ++Depth) { // 0: the innermost
    const FrameInfo &Fr = *Shown[Depth];
    if (Limit && Calls > Limit && Depth >= Limit / 2 &&
        Depth < Calls - (Limit - Limit / 2)) {
      if (Depth == Limit / 2)
        Failure.Notes.push_back(
            {Fr.CallLoc, "(" + std::to_string(Calls - Limit) +
                             " calls not shown; "
                             "-fconstexpr-backtrace-limit=0 shows all)"});
      continue;
    }
    Failure.Notes.push_back({Fr.CallLoc, "in the call '" + callText(Fr) + "'"});
  }
}

bool InterpReport::failOfErrors() {
  if (!Failed)
    Failure.OfErrors = Failed = true;
  return false;
}

bool InterpReport::checkSize(const Shape *S) {
  if (S->Cells <= Memory::MaxCells)
    return true;
  return fail("makes an object that holds " + llvm::Twine(S->Cells) +
              " values; the compiler allows at most " +
              llvm::Twine(Memory::MaxCells) + " in one object");
}

bool InterpReport::failOfType(const Pointer &P, QualType T) {
  return fail("reads a " + toString(Mem.locate(P).S->Ty) + " as a " +
              toString(T));
}

/// Whether D is a variable declared const, not constexpr: its type as
/// written, which is all a local variable has here (its type is recorded
/// with the function's body).
static bool isConstNotConstexpr(const Decl *D) {
  const auto *V = llvm::dyn_cast_or_null<VarDecl>(D);
  if (!V || V->isConstexpr() || V->isConstinit())
    return false;
  if (QualType T = V->getType())
    return T.isConst() && !T->isReference();
  const TypeRepr *R = V->getTypeRepr();
  return R && R->isConst() && R->getKind() != TypeRepr::K_Reference;
}

bool InterpReport::fail(const Fault &Why, const llvm::Twine &Verb) {
  if (Why.Why == Fault::Null)
    return fail(Verb + " through a null pointer");
  if (Why.Why == Fault::Function)
    return fail(Verb + " a function as if it were an object");
  const Allocation &A = Mem[Why.At.Alloc];
  std::string Name = A.Name.str();
  switch (Why.Why) {
  case Fault::Null:
  case Fault::Function:
    break;
  case Fault::Unknown:
    fail(Verb + " " + describe(Why.At) + whyUnknown(*A.From->Unknown));
    noteDeclared(A);
    break;
  case Fault::NotConstant: {
    const VarDecl *V = A.From->NotConstant;
    if (A.From->BoundTemporary ||
        (A.From->Static && A.From->Static->Ty->isReference() &&
         A.From->Static->Object && V->isConstexpr())) {
      // The temporary it keeps alive (Sema::referenceValue).
      fail(Verb + " the temporary that '" + V->getName() +
           "' is bound to, which is not const: the reference is bound to a "
           "part of it, so only its address is a constant");
      noteAt(V->getNameLoc(), "'" + V->getName() + "' is declared here");
      break;
    }
    fail("uses '" + V->getName() + "', whose value is not a constant" +
         (isConstNotConstexpr(V) ? "" : ": the program can change it"));
    noteAt(V->getNameLoc(), "'" + V->getName() + "' is declared here");
    noteConstNotConstexpr(V);
    break;
  }
  case Fault::Pending:
    fail(Verb + " " + Name + ", whose value depends on itself");
    noteOrigin(A);
    break;
  case Fault::ReadOnly:
    fail("modifies " + Name + ", which is a constant");
    break;
  case Fault::Gone:
    if (A.Kind == Allocation::Heap)
      fail(Verb + " memory after it was freed");
    else
      fail(Verb + " " + Name + " after its lifetime ended");
    noteOrigin(A);
    break;
  case Fault::Ended:
    fail(Verb + (Why.Whole ? " " : " a part of ") + Name +
         " after its lifetime ended");
    noteOrigin(A);
    break;
  case Fault::NotCreated:
    fail(Verb + (Why.Whole ? " " : " a part of ") + Name +
         ", where no object has been created ('std::construct_at' creates "
         "one)");
    noteOrigin(A);
    break;
  case Fault::PastArray:
    fail(Verb + " past the end of an array");
    break;
  case Fault::PastObject:
    fail(Verb + " past the end of an object");
    break;
  case Fault::Inactive:
    fail(Verb + " member '" + Why.Member->getName() + "' of a union " +
         (Why.Active ? "whose active member is '" +
                           Why.Active->getName().str() + "'"
                     : std::string("that holds no member")));
    break;
  case Fault::Mutable:
    fail("reads mutable member '" + Why.Member->getName() + "' of " + Name +
         "; the program can change it, so it is not a part of the constant");
    noteAt(A.Loc, Name + " is declared here");
    break;
  }
  return false;
}

//===----------------------------------------------------------------------===//
// Notes
//===----------------------------------------------------------------------===//

void InterpReport::noteAt(llvm::SMLoc Loc, const llvm::Twine &Text) {
  Failure.Notes.insert(Failure.Notes.begin() + NotesEnd++, {Loc, Text.str()});
}

void InterpReport::noteOrigin(const Allocation &A) {
  if (A.Loc.isValid())
    noteAt(A.Loc, A.Kind == Allocation::Heap        ? "it was allocated here"
                  : A.Kind == Allocation::Temporary ? "it is created here"
                                                    : "it is declared here");
}

void InterpReport::noteDeclared(const Allocation &A) {
  const Decl *D = A.From->NotConstant;
  if (A.From->Unknown)
    D = A.From->Unknown->D;
  if (!D)
    return;
  noteAt(D->getNameLoc(), "'" + D->getName() + "' is declared here");
  noteConstNotConstexpr(D);
}

void InterpReport::noteConstNotConstexpr(const Decl *D) {
  // C++ uses the value of a const integer variable with a constant
  // initializer; Kern only that of a constexpr one (spec §10).
  if (isConstNotConstexpr(D))
    noteAt(D->getNameLoc(), "'" + D->getName() +
                                "' is const, not constexpr: only a constexpr "
                                "variable has its value while compiling");
}

//===----------------------------------------------------------------------===//
// Describing
//===----------------------------------------------------------------------===//

std::string InterpReport::whyUnknown(const UnknownRef &U) {
  bool Param = llvm::isa_and_present<ParamDecl>(U.D);
  switch (U.TheKind) {
  case UnknownRef::Object:
    return Param ? ", a parameter, which only exists when the function is "
                   "called"
                 : ", a variable of the program, which only exists when it "
                   "runs";
  case UnknownRef::Reference:
    return Param ? ", which is only known when the function is called"
                 : ", which is only known when the program runs";
  case UnknownRef::This:
    break;
  }
  return ", which is only known when the function is called";
}

std::string InterpReport::describe(const Pointer &P) const {
  if (const FunctionDecl *F = P.getFunction())
    return "'" + F->getName().str() + "'";
  if (P.isNull())
    return "nullptr";
  std::string Name = Mem[P.Alloc].Name.str();
  return P.Depth || P.End ? "a part of " + Name : Name;
}

/// Into a string literal: the literal, as it is written, and how far into
/// it: 'fail_index(c"std::vector", 5, 3)'.
static std::string describeText(const Allocation &A, uint64_t From) {
  std::string Text;
  llvm::raw_string_ostream OS(Text);
  OS << "c\"";
  for (uint64_t I = 0; A.Values[I].Bits != 0; ++I) {
    if (I == 40) {
      OS << "...";
      break;
    }
    char Byte = static_cast<char>(A.Values[I].Bits);
    OS.write_escaped(llvm::StringRef(&Byte, 1));
  }
  OS << '"';
  if (From != 0)
    OS << " + " << From;
  return Text;
}

std::string InterpReport::describe(const Datum &V, QualType T) const {
  Format F = Format::of(T);
  switch (F.K) {
  case Format::None:
    break;
  case Format::Int:
    if (F.Width == 1)
      return V.Bits ? "true" : "false";
    if (getRepresentation(T)->isChar() && V.Bits >= 32 && V.Bits < 127)
      return "'" + std::string(1, char(V.Bits)) + "'";
    return F.Signed ? std::to_string(scalar::toSigned(V.Bits, F))
                    : std::to_string(V.Bits);
  case Format::Float: {
    llvm::SmallString<32> S;
    scalar::toFloat(V.Bits, F).toString(S);
    return S.str().str();
  }
  case Format::Address: {
    const Pointer &P = V.Ptr;
    if (P.isNull())
      return "nullptr";
    if (P.isObject() && Mem[P.Alloc].Kind == Allocation::String &&
        P.Depth == 1 && !P.End)
      return describeText(Mem[P.Alloc], P.Cell);
    return "&" + describe(P);
  }
  }
  return "...";
}

std::string InterpReport::callText(const FrameInfo &Fr) const {
  if (!Fr.Callee)
    return "";
  std::string Text = nameOf(Fr.Callee) + "(";
  // The parameters after the address of the result and 'this'.
  size_t First = Convention::of(Fr.Callee, Fr.F->isBaseVariant()).firstParam();
  llvm::ArrayRef<ParamDecl *> Params = Fr.Callee->getParams();
  // A std::source_location is the caller's place, which the note is at:
  // "vector::operator[](5)", as written.
  auto IsPlace = [](QualType T) {
    const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
    const ModuleDecl *M = R ? R->getModule() : nullptr;
    return M && M->getNamespace() == "std" &&
           R->getName() == "source_location";
  };
  bool Comma = false;
  for (size_t I = 0; I != Params.size(); ++I) {
    QualType PT = Params[I]->getType();
    if (IsPlace(PT))
      continue;
    if (Comma)
      Text += ", ";
    Comma = true;
    if (First + I >= Fr.Args.size() || PT->isRecord())
      Text += "...";
    else if (PT->isReference())
      Text += describe(Fr.Args[First + I].Ptr);
    else
      Text += describe(Fr.Args[First + I], PT);
  }
  return Text + ")";
}
