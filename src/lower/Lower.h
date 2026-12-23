#ifndef KERN_LOWER_LOWER_H
#define KERN_LOWER_LOWER_H

#include "kir/KIR.h"
#include <memory>

namespace llvm {
class SourceMgr;
}

namespace kern {

class ASTContext;
class BodyInfo;
class RecordDecl;
class Expr;
class FunctionDecl;
namespace hir {
struct Expr;
}

/// Turns checked function bodies into KIR, one at a time.
///
/// This is where everything the language does implicitly is written out:
/// which objects are destroyed at the end of a scope and in which order,
/// where a temporary lives and when it dies, what a copy of a class does
/// member by member. After this step no part of the compiler has to know
/// those rules again.
///
/// A body is lowered right after semantic analysis has checked it, from
/// the syntax tree and the record of what was found out about it. The
/// record is not needed afterwards. The program must have had no errors
/// up to that point.
class Lowerer {
public:
  /// SM has the source files: std::source_location gives places in them.
  Lowerer(ASTContext &Ctx, const llvm::SourceMgr &SM);
  ~Lowerer();

  /// For the next lowerConstant or lowerDefault: the value is computed for
  /// a use of default code at Loc, in function Fn (or the constructor the
  /// compiler would write for class Implicit), which is what
  /// std::source_location reports inside it (Sema::useDefault).
  void setUseSite(llvm::SMLoc Loc, const FunctionDecl *Fn,
                  const RecordDecl *Implicit);

  /// F has a body, and Info is what checking that body found out.
  std::unique_ptr<kir::Function> lower(const FunctionDecl *F,
                                       const BodyInfo &Info);

  /// For a value the compiler has to work out (spec §10): a function that
  /// computes E, converted the way the code around it uses it, to a value
  /// of type T, and returns it. E was checked into Info, inside function
  /// Context if it is in one. A local constexpr variable that E names is
  /// read with Op::Global, whose value the interpreter knows.
  /// If E uses something that has no value while compiling, such as a
  /// parameter of Context or 'this', NotConstant is set to the innermost
  /// expression to blame; the function is then not to be run.
  std::unique_ptr<kir::Function> lowerConstant(const Expr *E,
                                               const hir::Expr *Typed,
                                               QualType T, const BodyInfo &Info,
                                               const FunctionDecl *Context,
                                               const Expr *&NotConstant);
  /// For the value of a constant of class T, which C++ destroys while
  /// compiling (kir::interpret): a constant expression of type T whose
  /// body destroys the object at its result address. Loc: where the
  /// constant is, for the call to the destructor.
  std::unique_ptr<kir::Function> lowerDestroy(QualType T,
                                              const FunctionDecl *Context,
                                              llvm::SMLoc Loc);
  /// For an object of class T made without a value by a consteval default
  /// constructor: a constant expression that makes one at its result
  /// address. Loc: where, for the call.
  std::unique_ptr<kir::Function> lowerDefault(QualType T,
                                              const FunctionDecl *Context,
                                              llvm::SMLoc Loc);
  /// What destroys constinit variable V, at namespace scope or of a class,
  /// when the program exits: V's object, or for a reference the temporary
  /// it is bound to. Null if there is nothing to destroy.
  std::unique_ptr<kir::Function> lowerGlobalExit(const VarDecl *V);

private:
  class Impl;
  std::unique_ptr<Impl> P;
};

} // namespace kern

#endif
