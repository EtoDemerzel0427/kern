#ifndef KERN_AST_ASTCONTEXT_H
#define KERN_AST_ASTCONTEXT_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/Support/Allocator.h"
#include <memory>
#include <type_traits>
#include <utility>

namespace kern {

/// Owns the memory of every AST node.
///
/// Nodes are carved out of a bump allocator and are never freed one by one:
/// the whole tree goes away when the ASTContext does. Nodes therefore point at
/// each other with plain pointers, and no destructor is ever run, which is why
/// a node may only hold trivially destructible members (an ArrayRef into the
/// arena rather than a std::vector, a StringRef rather than a std::string).
class ASTContext {
public:
  template <typename T, typename... Args> T *create(Args &&...A) {
    static_assert(std::is_trivially_destructible_v<T>,
                  "AST nodes are never destroyed");
    return new (Allocator.Allocate<T>()) T(std::forward<Args>(A)...);
  }

  /// Copies a temporary list (typically a SmallVector built while parsing)
  /// into the arena so that a node can keep it.
  template <typename T> llvm::ArrayRef<T> copyArray(llvm::ArrayRef<T> Elems) {
    static_assert(std::is_trivially_destructible_v<T>,
                  "AST nodes are never destroyed");
    if (Elems.empty())
      return {};
    T *Mem = Allocator.Allocate<T>(Elems.size());
    std::uninitialized_copy(Elems.begin(), Elems.end(), Mem);
    return llvm::ArrayRef<T>(Mem, Elems.size());
  }

private:
  llvm::BumpPtrAllocator Allocator;
};

} // namespace kern

#endif
