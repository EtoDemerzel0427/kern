#ifndef KERN_SEMA_OPERAND_H
#define KERN_SEMA_OPERAND_H

#include "hir/Hir.h"

namespace kern {

/// The functions a name stands for, "f", and those that can be made for it,
/// "f<int32_t>".
struct FunctionNames {
  llvm::ArrayRef<FunctionDecl *> Functions;
  llvm::ArrayRef<const TemplateDecl *> Templates;
  /// "f<int32_t>": what is written for the parameters of a template.
  llvm::ArrayRef<TypeRepr *> Written;
};

/// A part of an expression that has been checked, before the code around it
/// has said what it is for. Most have a type of their own. The others get
/// theirs from that code (TypedChecker::adapt), and are not checked again for
/// it.
struct Operand {
  enum Kind : uint8_t {
    Invalid,
    Typed,     // E says all there is to say
    Number,    // made of integer literals: any integer type will do
    List,      // "{a, b}": what it makes depends on what is wanted
    Functions, // the name of several functions
  };
  /// A node that has no type yet, and what it was written as.
  struct OpenNode {
    hir::Expr *E;
    Expr *Syntax;
  };
  Kind K = Invalid;
  /// Written with nothing but integer literals, "-1" or "2 * 3", and not
  /// "1 << n". Only such a Number waits for the parameter it is passed to.
  bool Plain = false;
  hir::Expr *E = nullptr;
  /// Null for an object nobody wrote: *this, or what "p->" leads to.
  Expr *Syntax = nullptr;
  /// Number: the nodes that get the type, all the same one, operands before
  /// what is computed from them.
  llvm::ArrayRef<OpenNode> Open = {};
  /// Functions: what the name could be.
  const FunctionNames *Names = nullptr;

  explicit operator bool() const { return K != Invalid; }
  /// Null while it has none.
  QualType type() const { return K == Typed ? E->Ty : QualType(); }
  bool isRecord() const { return type() && type()->isRecord(); }
  bool isPlace() const { return K == Typed && E->isPlace(); }
  /// Names an object that stays in use.
  bool isLValue() const { return K == Typed && E->Cat == hir::Category::Place; }
  bool isXValue() const { return K == Typed && E->Cat == hir::Category::Given; }
  llvm::SMLoc loc() const {
    return Syntax ? Syntax->getLoc() : E ? E->Loc : llvm::SMLoc();
  }
  llvm::SMRange range() const {
    return Syntax ? Syntax->getRange() : llvm::SMRange();
  }
};
using Operands = llvm::SmallVector<Operand, 6>;

} // namespace kern

#endif
