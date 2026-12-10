#ifndef KERN_KIR_INTERP_H
#define KERN_KIR_INTERP_H

#include "kir/KIR.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace kern {

class ASTContext;
struct ConstValue;

namespace kir {

/// What the interpreter needs from the rest of the compiler.
class InterpHost {
public:
  virtual ~InterpHost();
  /// The KIR of F, whose body is checked and lowered first if that has not
  /// happened yet. Null if there is none: F has no body here, or its body
  /// has errors, or it is being checked right now.
  virtual const Function *getFunction(const FunctionDecl *F) = 0;
  /// The value of local constexpr variable V of the code a constant
  /// expression is written in (Lowerer::lowerConstant), and its type.
  /// Null if unknown.
  virtual const ConstValue *getLocalConstant(const VarDecl *V,
                                             QualType &Type) = 0;
};

/// How far the interpreter goes before it gives up, as clang's
/// -fconstexpr-steps, -fconstexpr-depth and -fconstexpr-backtrace-limit.
struct InterpLimits {
  /// Blocks entered and functions called, in all.
  uint64_t Steps = 1048576;
  /// Calls inside calls.
  unsigned Depth = 512;
  /// How many of the calls a failure was in are listed; 0 for all. With
  /// more, the innermost and outermost are kept.
  unsigned BacktraceLimit = 10;
};

/// Why running a constant expression stopped (spec §10), for an error at
/// the place that needed the constant.
struct InterpFailure {
  /// What went wrong, to complete "computing it ...": "divides by zero".
  std::string Message;
  /// Where it went wrong. Invalid if nowhere in particular.
  llvm::SMLoc Loc;
  /// Then, the calls it happened in, innermost first: "in the call
  /// 'f(3)'", and anything else worth saying, such as where a variable is
  /// declared.
  std::vector<std::pair<llvm::SMLoc, std::string>> Notes;
};

/// Runs a constant expression (Function::isConstantExpr). Returns its
/// value, allocated in Ctx; or null, with Failure saying why. For a class
/// the value is that of the object it built.
const ConstValue *interpret(const Function &F, ASTContext &Ctx,
                            InterpHost &Host, const InterpLimits &Limits,
                            InterpFailure &Failure);

} // namespace kir
} // namespace kern

#endif
