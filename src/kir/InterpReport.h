// What the constant interpreter says when it stops.
#ifndef KERN_KIR_INTERPREPORT_H
#define KERN_KIR_INTERPREPORT_H

#include "kir/Interp.h"
#include "kir/Memory.h"
#include "llvm/ADT/Twine.h"

namespace kern::kir {

/// A call being run, as far as a message has to know.
struct FrameInfo {
  const Function *F = nullptr;
  llvm::ArrayRef<Datum> Args;
  /// The call that made this frame, in the frame below, and the function
  /// it called; null for the code the computation starts in.
  llvm::SMLoc CallLoc;
  const FunctionDecl *Callee = nullptr;
};

/// "Base::name", "Base::~name".
std::string nameOf(const FunctionDecl *F);

/// Collects an InterpFailure. What reports one returns false, so that the
/// caller can return that.
class InterpReport {
public:
  InterpReport(const Memory &Mem, const InterpLimits &Limits,
               InterpFailure &Failure)
      : Mem(Mem), Limits(Limits), Failure(Failure) {}

  /// Where the computation is, and the calls it is in.
  llvm::SMLoc Loc;
  std::vector<const FrameInfo *> Stack;
  /// The standard library is stopping the computation: std::fail or
  /// std::panic was called.
  bool LibraryStopping = false;

  bool fail(const llvm::Twine &Message);
  /// It cannot go on because of an error that has been reported.
  bool failOfErrors();
  /// Why an object cannot be accessed; Verb says for what: "reads".
  bool fail(const Fault &Why, const llvm::Twine &Verb);
  /// The object at P, of a type of class or a value, is not what the code
  /// takes it for: a T.
  bool failOfType(const Pointer &P, QualType T);
  /// Whether an object is small enough to have here.
  bool checkSize(const Shape *S);

  /// A note about the failure, right after it; it comes before the calls.
  void noteAt(llvm::SMLoc Loc, const llvm::Twine &Text);
  /// Where the storage of A comes from.
  void noteOrigin(const Allocation &A);
  /// Where the variable the opaque allocation A is of is declared.
  void noteDeclared(const Allocation &A);

  std::string describe(const Pointer &P) const;
  std::string describe(const Datum &V, QualType T) const;
  /// For a message about an unknown object: why its value is not known,
  /// to follow its name (", a parameter, which only exists ...").
  static std::string whyUnknown(const UnknownRef &U);

private:
  /// The call that made Fr: "f(3)".
  std::string callText(const FrameInfo &Fr) const;
  void listCalls();
  void noteConstNotConstexpr(const Decl *D);

  const Memory &Mem;
  const InterpLimits &Limits;
  InterpFailure &Failure;
  size_t NotesEnd = 0;
  bool Failed = false;
};

} // namespace kern::kir

#endif
