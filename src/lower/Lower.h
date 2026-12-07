#ifndef KERN_LOWER_LOWER_H
#define KERN_LOWER_LOWER_H

#include "kir/KIR.h"
#include <memory>

namespace kern {

class ASTContext;
class BodyInfo;
class FunctionDecl;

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
  explicit Lowerer(ASTContext &Ctx);
  ~Lowerer();

  /// F has a body, and Info is what checking that body found out.
  std::unique_ptr<kir::Function> lower(const FunctionDecl *F,
                                       const BodyInfo &Info);

private:
  class Impl;
  std::unique_ptr<Impl> P;
};

} // namespace kern

#endif
