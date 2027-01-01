#ifndef KERN_AST_ASTCONTEXT_H
#define KERN_AST_ASTCONTEXT_H

#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/SMLoc.h"
#include <functional>
#include <map>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace kern {

class Decl;
class FunctionDecl;
class RecordDecl;
class TemplateDecl;
namespace hir {
class Body;
}

/// Makes what is inside a class made from a template, when it is asked for
/// (RecordDecl::isMade): semantic analysis.
class ClassMaker {
public:
  virtual void makeClass(RecordDecl *R) = 0;

protected:
  ~ClassMaker() = default;
};

/// Where the classes that are not made yet find it: one for the program.
struct PendingClasses {
  ClassMaker *Maker = nullptr;
};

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

  /// How many bytes one vector instruction of the processor the program is
  /// for works on (vectorBytes in the back end).
  unsigned VectorBytes = 16;

  template <typename T, typename... Args> T *create(Args &&...A) {
    static_assert(std::is_trivially_destructible_v<T>,
                  "AST nodes are never destroyed");
    T *Node = new (Allocator.Allocate<T>()) T(std::forward<Args>(A)...);
    return Node;
  }
  /// Keeps Code, a typed tree that a declaration points to, as long as the
  /// syntax tree.
  void keep(std::shared_ptr<const hir::Body> Code) {
    Kept.push_back(std::move(Code));
  }
  /// Of a class made from a template: the typed tree of its default member
  /// initializers. One is added when something uses it, also in a module that
  /// is checked later.
  const std::shared_ptr<hir::Body> &getDefaultCode(const RecordDecl *R) const {
    return DefaultCode.find(R)->second;
  }
  void setDefaultCode(const RecordDecl *R, std::shared_ptr<hir::Body> Code) {
    DefaultCode[R] = std::move(Code);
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
  QualType getFunctionType(QualType Return, llvm::ArrayRef<QualType> Params,
                           bool IsVariadic = false);
  QualType getArrayType(QualType Element, uint64_t Size);
  /// Called once per class definition; the result is stored in the
  /// RecordDecl, which is what keeps record types unique.
  QualType createRecordType(const RecordDecl *D);
  /// The same for an "enum class".
  QualType createEnumType(const EnumDecl *D);

  QualType getVoidType() const { return getBuiltinType(BuiltinTypeKind::Void); }
  QualType getBoolType() const { return getBuiltinType(BuiltinTypeKind::Bool); }
  QualType getCharType() const { return getBuiltinType(BuiltinTypeKind::Char); }
  QualType getInt32Type() const { return getBuiltinType(BuiltinTypeKind::Int32); }
  QualType getDoubleType() const {
    return getBuiltinType(BuiltinTypeKind::Double);
  }

  /// "T Box<T>::get() {...}" outside the class, which has been reported:
  /// that Box::get has no body is no second mistake.
  void addRejectedDefinition(llvm::StringRef Class, llvm::StringRef Name) {
    RejectedDefinitions.insert((llvm::Twine(Class) + "::" + Name).str());
  }
  bool isDefinitionRejected(llvm::StringRef Class, llvm::StringRef Name) const {
    return RejectedDefinitions.contains(
        (llvm::Twine(Class) + "::" + Name).str());
  }

  /// The one TemplateValue for V, a value of type T.
  const TemplateValue *getTemplateValue(QualType T, const ConstValue *V);
  /// All of them so far.
  const std::map<std::pair<uintptr_t, std::string>, const TemplateValue *> &
  getTemplateValues() const {
    return TemplateValues;
  }

  //===--- Templates ------------------------------------------------------===//

  /// One class or function made from a template.
  struct Instantiation {
    llvm::SmallVector<TemplateArg, 2> Args;
    Decl *D;
  };
  /// Who makes the classes that are only named so far.
  PendingClasses Pending;
  /// The classes made from templates, and those declared inside them, in the
  /// order they were made.
  const std::vector<RecordDecl *> &getMadeClasses() const {
    return MadeClasses;
  }
  void addMadeClass(RecordDecl *R) { MadeClasses.push_back(R); }
  /// The instantiations of a template so far. The same template with the
  /// same arguments is one class or function for the whole program, no
  /// matter how many modules ask for it.
  llvm::ArrayRef<Instantiation> getInstantiations(const TemplateDecl *T) {
    return Instantiations[T];
  }
  /// Loc is the place in the source that first asked for it.
  void addInstantiation(const TemplateDecl *T,
                        llvm::ArrayRef<TemplateArg> Args,
                        Decl *D, llvm::SMLoc Loc) {
    Instantiations[T].push_back(
        {llvm::SmallVector<TemplateArg, 2>(Args.begin(), Args.end()), D});
    InstantiationLocs[D] = Loc;
  }
  /// Enters a class that is written out for these arguments (spec §8.3).
  /// Whoever asks for the template with them finds it like an
  /// instantiation made earlier.
  void addSpecialization(const TemplateDecl *T,
                         llvm::ArrayRef<TemplateArg> Args, Decl *D) {
    Instantiations[T].push_back(
        {llvm::SmallVector<TemplateArg, 2>(Args.begin(), Args.end()), D});
  }
  /// The partial specializations of a class template that are in effect
  /// (spec §8.3), in the order they were declared.
  void addPartialSpecialization(const TemplateDecl *Primary,
                                const TemplateDecl *T) {
    PartialSpecializations[Primary].push_back(T);
  }
  llvm::ArrayRef<const TemplateDecl *>
  getPartialSpecializations(const TemplateDecl *Primary) const {
    auto It = PartialSpecializations.find(Primary);
    return It == PartialSpecializations.end()
               ? llvm::ArrayRef<const TemplateDecl *>()
               : llvm::ArrayRef<const TemplateDecl *>(It->second);
  }
  void setInstantiationLoc(const Decl *D, llvm::SMLoc Loc) {
    InstantiationLocs[D] = Loc;
  }
  llvm::SMLoc getInstantiationLoc(const Decl *D) const {
    return InstantiationLocs.lookup(D);
  }
  /// Where a function made from a template was first used, and the
  /// function that code is in, if any. An error in its body is reported
  /// with the way that led to it.
  struct FirstUse {
    llvm::SMLoc Loc;
    const FunctionDecl *In = nullptr;
  };
  void setFirstUse(const FunctionDecl *F, FirstUse Use) {
    FirstUses.try_emplace(F, Use);
  }
  FirstUse getFirstUse(const FunctionDecl *F) const {
    return FirstUses.lookup(F);
  }

  /// The functions made from templates that the program was found to use
  /// and whose bodies are still to be checked. Semantic analysis of a
  /// module adds to the list and empties it before it is done. The list
  /// belongs to the program and not to one module because a module that
  /// is only read for its declarations can add to it as well, through
  /// its default member initializers.
  void addUsedInstantiation(FunctionDecl *F) {
    UsedInstantiations.push_back(F);
  }
  /// The next one in the order they were added, or null.
  FunctionDecl *takeUsedInstantiation() {
    if (NextUsedInstantiation == UsedInstantiations.size())
      return nullptr;
    return UsedInstantiations[NextUsedInstantiation++];
  }

private:
  llvm::DenseMap<const TemplateDecl *, std::vector<Instantiation>>
      Instantiations;
  std::vector<RecordDecl *> MadeClasses;
  std::vector<std::shared_ptr<const hir::Body>> Kept;
  llvm::DenseMap<const RecordDecl *, std::shared_ptr<hir::Body>> DefaultCode;
  std::vector<FunctionDecl *> UsedInstantiations;
  size_t NextUsedInstantiation = 0;
  llvm::DenseMap<const Decl *, llvm::SMLoc> InstantiationLocs;
  llvm::DenseMap<const FunctionDecl *, FirstUse> FirstUses;
  llvm::DenseMap<const TemplateDecl *,
                 llvm::SmallVector<const TemplateDecl *, 1>>
      PartialSpecializations;
  static constexpr unsigned NumBuiltinTypes =
      static_cast<unsigned>(BuiltinTypeKind::NullPtr) + 1;

  llvm::BumpPtrAllocator Allocator;
  const BuiltinType *Builtins[NumBuiltinTypes];
  llvm::DenseMap<uintptr_t, const PointerType *> PointerTypes;
  llvm::DenseMap<uintptr_t, const ReferenceType *> ReferenceTypes;
  std::map<std::vector<uintptr_t>, const FunctionType *> FunctionTypes;
  std::map<std::pair<uintptr_t, uint64_t>, const ArrayType *> ArrayTypes;
  std::map<std::pair<uintptr_t, std::string>, const TemplateValue *>
      TemplateValues;
  llvm::StringSet<> RejectedDefinitions;
};

} // namespace kern

#endif
