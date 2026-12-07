#ifndef KERN_DRIVER_COMPILATION_H
#define KERN_DRIVER_COMPILATION_H

#include "ast/Decl.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include <memory>
#include <string>
#include <vector>

namespace llvm {
class SourceMgr;
}

namespace kern {

class ASTContext;
class DiagnosticEngine;

/// Finds the modules of a program on disk and runs the front end on them.
///
/// A module is a directory (spec §2.1), so an import says where its source
/// is: "import net.http;" is the directory net/http under the package root.
/// Loading starts at the root module and follows the imports. A module is
/// parsed and checked completely before the module importing it is parsed,
/// because the parser has to know which names of an imported module are
/// types (spec §3.4), and semantic analysis needs its declarations.
class Compilation {
public:
  Compilation(llvm::SourceMgr &SM, DiagnosticEngine &Diags, ASTContext &Ctx)
      : SM(SM), Diags(Diags), Ctx(Ctx) {}

  /// Loads the program whose root module is Input and returns that module.
  ///
  /// If Input is a directory, it is the package root and its .kn files are
  /// the root module. If Input is a file, the root module is that one file,
  /// and the directory it is in is the package root.
  ///
  /// With ParseOnlyRoot the root module is parsed but not checked; the
  /// modules it imports are checked either way. Returns null, after
  /// printing why, if the root module cannot be read.
  ModuleDecl *loadProgram(llvm::StringRef Input, bool ParseOnlyRoot);

  /// Every module of the program, each one after the modules it imports.
  /// The root module is last.
  llvm::ArrayRef<ModuleDecl *> getModules() const { return Order; }

private:
  struct ModuleState {
    std::unique_ptr<ModuleDecl> Decl;
    bool Loading = true;
    /// The names of all classes the module defines.
    llvm::StringSet<> TypeNames;
  };

  ModuleDecl *loadModule(llvm::StringRef Namespace,
                         llvm::ArrayRef<std::string> Files, bool ParseOnly);
  /// Finds and loads the module an import names. Returns null after
  /// reporting an error.
  const ModuleDecl *resolveImport(const ImportDecl &Import,
                                  llvm::StringRef Importer);
  /// The .kn files directly in Dir, sorted by name.
  static std::vector<std::string> listSources(llvm::StringRef Dir);

  llvm::SourceMgr &SM;
  DiagnosticEngine &Diags;
  ASTContext &Ctx;
  std::string RootDir;
  /// By namespace: "net::http". The root module is "".
  llvm::StringMap<ModuleState> Modules;
  std::vector<ModuleDecl *> Order;
  /// The modules being loaded, outermost first, to describe a cycle.
  std::vector<std::string> Stack;
};

} // namespace kern

#endif
