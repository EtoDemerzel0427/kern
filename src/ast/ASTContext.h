#ifndef KERN_AST_ASTCONTEXT_H
#define KERN_AST_ASTCONTEXT_H

#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Allocator.h"
#include <memory>
#include <type_traits>
#include <utility>

namespace kern {

/// Owns the memory of every AST node and every type.
///
/// Nodes are carved out of a bump allocator and are never freed one by one:
/// the whole tree goes away when the ASTContext does. Nodes therefore point at
/// each other with plain pointers, and no destructor is ever run, which is why
/// a node may only hold trivially destructible members (an ArrayRef into the
/// arena rather than a std::vector, a StringRef rather than a std::string).
class ASTContext {
public:
  ASTContext();

  template <typename T, typename... Args> T *create(Args &&...A) {
    static_assert(std::is_trivially_destructible_v<T>,
                  "AST nodes are never destroyed");
    return new (Allocator.Allocate<T>()) T(std::forward<Args>(A)...);
  }

  /// Copies a temporary list (typically a SmallVector built while parsing)
  /// into the arena so that a node can keep it.
  template <typename T>
  llvm::MutableArrayRef<T> copyArray(llvm::ArrayRef<T> Elems) {
    static_assert(std::is_trivially_destructible_v<T>,
                  "AST nodes are never destroyed");
    if (Elems.empty())
      return {};
    T *Mem = Allocator.Allocate<T>(Elems.size());
    std::uninitialized_copy(Elems.begin(), Elems.end(), Mem);
    return llvm::MutableArrayRef<T>(Mem, Elems.size());
  }

  /// Copies a string into the arena, for text that is not a slice of the
  /// source buffer (a string literal with its escapes decoded, say).
  llvm::StringRef copyString(llvm::StringRef S) {
    if (S.empty())
      return {};
    char *Mem = Allocator.Allocate<char>(S.size());
    std::copy(S.begin(), S.end(), Mem);
    return llvm::StringRef(Mem, S.size());
  }

  //===--- Types ----------------------------------------------------------===//
  //
  // Each type is created once and then shared, so that "are these the same
  // type" is a pointer comparison.

  QualType getBuiltinType(BuiltinTypeKind BK) const;
  QualType getPointerType(QualType Pointee);
  QualType getReferenceType(QualType Referent, bool IsRValue = false);
  /// Called once per class definition; the result is stored in the
  /// RecordDecl, which is what keeps record types unique.
  QualType createRecordType(const RecordDecl *D);

  QualType getVoidType() const { return getBuiltinType(BuiltinTypeKind::Void); }
  QualType getBoolType() const { return getBuiltinType(BuiltinTypeKind::Bool); }
  QualType getCharType() const { return getBuiltinType(BuiltinTypeKind::Char); }
  QualType getInt32Type() const { return getBuiltinType(BuiltinTypeKind::Int32); }
  QualType getDoubleType() const {
    return getBuiltinType(BuiltinTypeKind::Double);
  }

private:
  static constexpr unsigned NumBuiltinTypes =
      static_cast<unsigned>(BuiltinTypeKind::NullPtr) + 1;

  llvm::BumpPtrAllocator Allocator;
  const BuiltinType *Builtins[NumBuiltinTypes];
  llvm::DenseMap<uintptr_t, const PointerType *> PointerTypes;
  llvm::DenseMap<uintptr_t, const ReferenceType *> ReferenceTypes;
};

} // namespace kern

#endif
