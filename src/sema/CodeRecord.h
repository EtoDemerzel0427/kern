#ifndef KERN_SEMA_CODERECORD_H
#define KERN_SEMA_CODERECORD_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "hir/Hir.h"
#include "sema/Operand.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include <map>
#include <memory>
#include <vector>

namespace kern {

/// What semantic analysis finds out about a local variable.
struct VarInfo {
  /// The type; for "auto", the deduced one. Null if the declaration is
  /// ill-formed.
  QualType Ty;
  /// For a static local variable: its first value, if the compiler could
  /// work it out; then nothing is done when control first gets there.
  const ConstValue *StaticInit = nullptr;
  /// For a constexpr variable that is not static: its value, worked out
  /// while compiling. The code stores it rather than computing it again.
  const ConstValue *Constant = nullptr;
  /// For a static local variable: what its storage holds (see
  /// StaticLocalRef::Object). For any other reference: the temporary it keeps
  /// alive, or null.
  QualType StaticObject;
  /// For a reference that keeps a temporary alive (hir::wholeObject): the
  /// members and bases to go through, outermost first, from the temporary
  /// to the object the reference names.
  llvm::ArrayRef<const FieldDecl *> BoundPath;
  /// For a name of a structured binding: the member it stands for.
  const BindingInfo *Binding = nullptr;
};

/// The parameter packs being expanded, each with the element it stands for.
using PackPosition =
    llvm::SmallVector<std::pair<const PackDecl *, unsigned>, 4>;

/// What is known of one piece of code while it is checked: the body of a
/// function, the value of a constant, the default member initializers of a
/// class.
///
/// The syntax tree is only read by semantic analysis, and what an expression
/// means is a tree of its own (hir/Hir.h). So one syntax tree can be checked
/// more than once: a template is a single tree, and each instantiation gives
/// another typed tree of it. What is left to write down here is what later
/// code asks about by name: the variables, and a few facts about the
/// statements that say where control goes.
class CodeRecord {
public:
  /// NumLocals is the number of local variables declared in the code.
  explicit CodeRecord(unsigned NumLocals = 0) : Vars(NumLocals) {}
  /// For a further part of the code whose typed tree is Whole.
  explicit CodeRecord(std::shared_ptr<hir::Body> Whole)
      : Typed(std::move(Whole)) {}
  CodeRecord(const CodeRecord &) = delete;
  CodeRecord &operator=(const CodeRecord &) = delete;

  /// The typed tree of the code.
  hir::Body &typed() { return *share(); }
  /// The same, for whoever needs it longer than this record.
  const std::shared_ptr<hir::Body> &share() {
    if (!Typed)
      Typed = std::make_shared<hir::Body>();
    return Typed;
  }

  VarInfo &var(const VarDecl *V) { return Vars[V->getIndex()]; }
  const VarInfo &var(const VarDecl *V) const { return Vars[V->getIndex()]; }
  /// A constant at namespace scope is not a variable of this code: its
  /// type is kept with it.
  QualType typeOf(const VarDecl *V) const {
    return V->isGlobal() ? V->getType() : var(V).Ty;
  }

  /// What E makes a type for: the class of a lambda, or of "Box{3}" the
  /// class the template Box makes for it. The type is the same each time E is
  /// looked at, so it is worked out once for each element of the packs around
  /// E. Null before that.
  QualType madeFor(const Expr *E, const PackPosition &At) const {
    auto It = Made.find({E, At});
    return It == Made.end() ? QualType() : It->second;
  }
  void setMadeFor(const Expr *E, const PackPosition &At, QualType T) {
    Made[{E, At}] = T;
  }

  /// What decides where control goes from a statement, besides what is
  /// written: of an "if constexpr", that the first branch is taken; of a
  /// switch without 'default', that it has a case for every name; of an
  /// expression, that it calls a function that does not come back.
  bool isSo(const Stmt *S) const { return So.lookup(S); }
  void setSo(const Stmt *S, bool Value = true) { So[S] = Value; }

  /// A "return v;" of a local variable of the type the function returns.
  /// Whether v is moved or is the result already is known at the end of the
  /// body (Sema::settleReturns).
  struct LocalReturn {
    hir::Return *Typed;
    Operand Value;
  };
  std::vector<LocalReturn> Returns;
  /// There is a "try" in the code, which may return too.
  bool HasTry = false;

private:
  std::shared_ptr<hir::Body> Typed;
  std::vector<VarInfo> Vars;
  std::map<std::pair<const Expr *, PackPosition>, QualType> Made;
  llvm::DenseMap<const Stmt *, bool> So;
};

} // namespace kern

#endif
