#ifndef KERN_AST_DEPENDENCIES_H
#define KERN_AST_DEPENDENCIES_H

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/StringSaver.h"
#include <memory>
#include <utility>
#include <vector>

namespace kern {

class Decl;
class ModuleDecl;

/// What a piece of code turned out to depend on while it was checked.
///
/// Code refers to the rest of the program by name, and semantic analysis
/// resolves every such name by looking it up at the namespace scope of
/// some module. Each of those lookups is written down here: the module
/// and the name. A name that was looked up and not found is written down
/// as well, since declaring it later changes what the code means.
///
/// Code made from a template has a set of its own, because it does not
/// belong to the module that happens to check it first: every module that
/// uses "vector<int32_t>::push" depends on what the body of push looked
/// up. So a set also lists the instantiations its code uses, and what a
/// module depends on in total is found by following those.
struct UseSet {
  using Name = std::pair<const ModuleDecl *, llvm::StringRef>;

  void addName(const ModuleDecl *M, llvm::StringRef N) {
    if (Also)
      Also->addName(M, N);
    if (M != Self && Seen.insert({M, N}).second)
      Names.push_back({M, N});
  }
  void addInstance(const Decl *D) {
    if (Also)
      Also->addInstance(D);
    if (SeenInstances.insert(D).second)
      Instances.push_back(D);
  }

  /// In the order they were first looked up.
  llvm::SmallVector<Name, 4> Names;
  /// Classes and functions made from templates.
  llvm::SmallVector<const Decl *, 2> Instances;
  /// For the code a module wrote itself: that module. Its own names are
  /// not dependencies, a change to them changes its source.
  const ModuleDecl *Self = nullptr;
  /// A set that gets everything this one gets: the module of a body whose
  /// lookups are also kept apart (Dependencies::bodyOf).
  UseSet *Also = nullptr;

private:
  llvm::DenseSet<Name> Seen;
  llvm::DenseSet<const Decl *> SeenInstances;
};

/// The use sets of a program: one for each module, and one for each
/// class or function made from a template. The set of a class holds what
/// its member types, member function signatures and default member
/// initializers looked up; the body of each member function has the set
/// of that function.
class Dependencies {
public:
  UseSet &of(const ModuleDecl *M) {
    std::unique_ptr<UseSet> &Set = Modules[M];
    if (!Set) {
      Set = std::make_unique<UseSet>();
      Set->Self = M;
    }
    return *Set;
  }
  UseSet &of(const Decl *D) {
    std::unique_ptr<UseSet> &Set = Decls[D];
    if (!Set)
      Set = std::make_unique<UseSet>();
    return *Set;
  }
  /// Keeps a name that is not part of the source text, such as
  /// "operator+" put together for "a + b".
  llvm::StringRef save(llvm::StringRef Name) { return Saver.save(Name); }

  /// Null if nothing was written down for D.
  const UseSet *find(const Decl *D) const {
    auto It = Decls.find(D);
    return It == Decls.end() ? nullptr : It->second.get();
  }

  /// What the body of a constexpr function that is not made from a
  /// template looked up, names of its own module included. Another module
  /// that runs the function while it is compiled depends on all of it;
  /// one that only calls it, on its signature. The module of the function
  /// gets every name too (UseSet::Also).
  UseSet &bodyOf(const Decl *D) {
    std::unique_ptr<UseSet> &Set = Bodies[D];
    if (!Set)
      Set = std::make_unique<UseSet>();
    return *Set;
  }
  const UseSet *findBody(const Decl *D) const {
    auto It = Bodies.find(D);
    return It == Bodies.end() ? nullptr : It->second.get();
  }

  /// Every name the code of a module depends on, through any number of
  /// instantiations, without the names of the module itself.
  std::vector<UseSet::Name> getAllNames(const ModuleDecl *M) const {
    std::vector<UseSet::Name> Out;
    auto It = Modules.find(M);
    if (It == Modules.end())
      return Out;
    llvm::DenseSet<UseSet::Name> SeenNames;
    llvm::DenseSet<const Decl *> SeenInstances;
    llvm::SmallVector<const UseSet *, 16> Work = {It->second.get()};
    while (!Work.empty()) {
      const UseSet *Set = Work.pop_back_val();
      for (const UseSet::Name &N : Set->Names)
        if (N.first != M && SeenNames.insert(N).second)
          Out.push_back(N);
      for (const Decl *D : Set->Instances)
        if (SeenInstances.insert(D).second)
          if (const UseSet *Inner = find(D))
            Work.push_back(Inner);
    }
    return Out;
  }

private:
  llvm::DenseMap<const ModuleDecl *, std::unique_ptr<UseSet>> Modules;
  llvm::DenseMap<const Decl *, std::unique_ptr<UseSet>> Decls;
  llvm::DenseMap<const Decl *, std::unique_ptr<UseSet>> Bodies;
  llvm::BumpPtrAllocator Alloc;
  llvm::UniqueStringSaver Saver{Alloc};
};

} // namespace kern

#endif
