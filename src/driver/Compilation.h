#ifndef KERN_DRIVER_COMPILATION_H
#define KERN_DRIVER_COMPILATION_H

#include "ast/Decl.h"
#include "ast/Dependencies.h"
#include "ast/Interface.h"
#include "kir/Interp.h"
#include "kir/KIR.h"
#include "lex/Token.h"
#include "lower/Lower.h"
#include "sema/Sema.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/ErrorOr.h"
#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace llvm {
class SourceMgr;
}

namespace kern {

class ASTContext;
class DiagnosticEngine;
class Parser;
class Sema;

/// Finds the modules of a program on disk and runs the front end on them.
///
/// A module is a directory (spec §2.1), so an import says where its source
/// is: "import net.http;" is the directory net/http under the package root.
/// Loading starts at the root module and follows the imports. A module is
/// parsed and checked completely before the module importing it is parsed,
/// because the parser has to know which names of an imported module are
/// types (spec §3.4), and semantic analysis needs its declarations.
///
/// With a build cache, a module is only loaded as far as it has to be
/// (spec §2.4). The cache keeps, for every module, its object file and a
/// stamp: what the source was when the object file was made, and, for
/// every name of another module that the code depended on, what that name
/// stood for. A module whose stamp still holds is up to date.
/// It is not parsed at all unless a module that has to be compiled imports
/// it, and then only its declarations are read: function bodies are
/// skipped.
class Compilation {
public:
  Compilation(llvm::SourceMgr &SM, DiagnosticEngine &Diags, ASTContext &Ctx);

  /// Turns the build cache on. Dir is where it lives; empty means ".kern"
  /// under the package root. Config tells apart builds whose object files
  /// are not interchangeable (the optimization level); each gets its own
  /// subdirectory. CompilerID changes whenever the compiler does, which
  /// invalidates everything. Bitcode: each module is kept as LLVM bitcode
  /// for ThinLTO (a .bc file) rather than as an object file (.o).
  void enableCache(llvm::StringRef Dir, llvm::StringRef Config,
                   llvm::StringRef CompilerID, bool Bitcode) {
    UseCache = true;
    CacheDir = Dir.str();
    CacheConfig = Config.str();
    this->CompilerID = CompilerID.str();
    ObjectExtension = Bitcode ? ".bc" : ".o";
  }

  /// One module as the back end sees it.
  struct Unit {
    ModuleDecl *Module;
    /// The object file in the cache (bitcode, for ThinLTO); empty if the
    /// module is not cached.
    std::string Object;
    /// Whether Object is still good. The module may then have no syntax
    /// tree at all.
    bool UpToDate;
  };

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
  std::vector<Unit> getUnits() const;

  /// Prints the typed tree of each function of the root module once it has
  /// been checked, for --dump-typed-ast.
  void dumpTypedTrees(llvm::raw_ostream &OS) { TypedDump = &OS; }

  /// Lets the KIR say what a debugger wants to know (kernc -g).
  void keepDebugInfo() {
    KeepDebugInfo = true;
    Lower.keepDebugInfo();
  }

  /// kernc -fno-debug-assert.
  void leaveOutDebugAsserts() { Lower.leaveOutDebugAsserts(); }

  /// The KIR of a module: the functions it defines, then every function
  /// made from a template that they call, directly or through one
  /// another. Each body became KIR when it was checked; this only puts
  /// the module's part together. The program must have no errors.
  kir::Module getKIR(const ModuleDecl &M) const;
  /// Drops the KIR of the functions a module defines, once the module has
  /// been compiled. Functions made from templates stay: other modules may
  /// use them too.
  void discardKIR(const ModuleDecl &M);

  /// How long the stages of the front end took, added up over all
  /// modules, for --time-report.
  struct Times {
    using Duration = std::chrono::steady_clock::duration;
    Duration Read{}, Lex{}, Parse{}, Check{}, Lower{}, Evaluate{}, Interface{};
  };
  const Times &getTimes() const { return Timings; }

  /// Whether a file is one of the source files that were read.
  bool isSource(llvm::StringRef Path) const;

  /// Creates the directory the object file of a cached module goes to.
  /// The cache appears on disk only once there is something to put in it:
  /// compiling a single file leaves nothing behind.
  std::error_code createCacheDir();
  /// Where ThinLTO keeps the object file of each module between builds;
  /// empty if there is no cache.
  std::string ltoCacheDir() const;
  /// The directory of the standard library, the module std.
  void setStdDir(llvm::StringRef Dir) { StdDir = Dir.str(); }
  /// How far running code while compiling may go (spec §10).
  kir::InterpLimits &getInterpLimits() { return Limits; }

  /// Records that the object file of a module has been written, so that
  /// the next build can use it. Returns false if the cache cannot be
  /// written to.
  bool markBuilt(const ModuleDecl *M);

private:
  struct ModuleState {
    std::unique_ptr<ModuleDecl> Decl;
    bool Loading = true;
    /// The names of all classes the module defines, and of its templates.
    llvm::StringSet<> TypeNames;
    llvm::StringSet<> TemplateNames;
    /// The source files, as buffers of the SourceMgr.
    std::vector<unsigned> Buffers;
    /// Which declaration a place is in, made when first asked for.
    std::unique_ptr<DeclIndex> Places;
    /// Whether the module has a syntax tree yet.
    bool Parsed = false;
    bool Cached = false;
    bool UpToDate = false;
    /// Identifies the text of all source files.
    std::string SourceHash;
    /// The interface (ast/Interface.h): a hash for every name the module
    /// declares at namespace scope. Empty if the module has errors.
    llvm::StringMap<std::string> NameHashes;
    std::string InterfaceText;
    /// The modules imported, by namespace.
    std::vector<std::string> Imports;
    /// A name of another module that the code of this one depends on,
    /// with the hash it had when this module was compiled.
    struct Use {
      std::string Namespace, Name, Hash;
    };
    std::vector<Use> Uses;
    /// An extern "C" function the module declares. The linker has nothing
    /// but the name to go by, so every module has to mean the same by it.
    struct ExternC {
      std::string Name;
      /// How a call passes the arguments and gets the result.
      std::string Convention;
      /// Whether the module has the code of it.
      bool Defined;
      /// Invalid if the module has not been parsed.
      llvm::SMLoc Loc;
    };
    std::vector<ExternC> Externs;
  };

  /// The modules a file can use because modules it imports, Imports, say
  /// "export import".
  static std::vector<ImportDecl>
  getImpliedImports(llvm::ArrayRef<ImportDecl> Imports);

  ModuleState *loadModule(llvm::StringRef Namespace,
                          llvm::ArrayRef<std::string> Files, bool ParseOnly);
  /// Lexes, parses and checks a module whose source has been read. With
  /// InterfaceOnly the function bodies are skipped.
  void parseModule(llvm::StringRef Namespace, bool InterfaceOnly,
                   bool ParseOnly);
  /// Reports the extern "C" functions that two modules declare in ways that
  /// cannot both be right.
  void checkExternC();
  /// Writes down that the code being checked has a place in the source in
  /// it: what the module of that place moves around matters to it.
  void notePlace(const Sema &S, llvm::SMLoc Loc);
  /// With -g: the lines of all code that goes into the object file of M are
  /// what M depends on, also those written in another module.
  void addDebugPlaces(const ModuleDecl &M, ModuleState &State);
  bool KeepDebugInfo = false;
  /// Waits until no other build uses the cache, and keeps others out until
  /// this one is done. Without that, one could write the object file and
  /// the other the stamp next to it, or link the object files of two
  /// versions of the program.
  void lockCache();
  /// Decides whether the cached object file of a module can be used
  /// again, loading the modules its stamp says it imports on the way.
  bool isUpToDate(llvm::StringRef Namespace);
  /// Finds and loads the module an import names, and makes sure it has a
  /// syntax tree. Returns null after reporting an error.
  const ModuleDecl *resolveImport(const ImportDecl &Import,
                                  llvm::StringRef Importer);
  /// The hash of a name of a module that has been loaded; "(none)" if
  /// the module declares no such name.
  std::string hashOf(llvm::StringRef Namespace, llvm::StringRef Name) const;
  /// The directory of a module and the .kn files in it.
  std::string moduleDir(llvm::StringRef Namespace) const;
  /// "<cache>/<config>/<module>" + Extension.
  std::string cachePath(llvm::StringRef Namespace,
                        llvm::StringRef Extension) const;
  /// How the directory of a module is really written, if only in capital
  /// and small letters it is not as in the import: a file system that does
  /// not tell them apart finds "geom" for "Geom". Empty if it is the same.
  std::string otherSpelling(llvm::StringRef Namespace) const;
  /// The .kn files directly in Dir, sorted by name.
  static llvm::ErrorOr<std::vector<std::string>>
  listSources(llvm::StringRef Dir);

  llvm::SourceMgr &SM;
  DiagnosticEngine &Diags;
  ASTContext &Ctx;
  /// The KIR of every function body checked so far.
  llvm::DenseMap<const FunctionDecl *, std::unique_ptr<kir::Function>> KIR;
  /// What destroys each constinit variable that needs it at exit
  /// (Lowerer::lowerGlobalExit), made once its module has been checked.
  llvm::DenseMap<const VarDecl *, std::unique_ptr<kir::Function>> GlobalExits;
  /// How many of ASTContext::getMadeClasses have had the exit
  /// functions of their static members made.
  size_t ClassesWithExits = 0;
  kir::InterpLimits Limits;
  /// Runs a constant expression for semantic analysis (Sema::RunConstant).
  Sema::ConstantRun runConstant(Sema &S, const hir::Expr *E, QualType T,
                                const hir::Body &Code,
                                const FunctionDecl *Context,
                                const VarDecl *Result, bool Destroy);
  Lowerer Lower;
  Times Timings;
  /// Which names each module, and each instantiation, looked up.
  Dependencies Deps;
  llvm::raw_ostream *TypedDump = nullptr;
  std::string RootDir;
  /// Where the module std and the modules below it are.
  std::string StdDir;
  bool UseCache = false;
  /// Whether the root module is a single file rather than a directory.
  /// Such a root is not cached: a directory may hold many of them.
  bool RootIsFile = false;
  std::string CacheDir, CacheConfig, CompilerID;
  /// The file that is locked while the cache is in use; -1 if it is not.
  int CacheLock = -1;
  /// What a module's compiled form is called in the cache.
  const char *ObjectExtension = ".o";
  /// By namespace: "net::http". The root module is "".
  llvm::StringMap<ModuleState> Modules;
  /// By namespace, each module after the modules it imports.
  std::vector<std::string> Order;
  /// The modules being loaded, outermost first, to describe a cycle.
  std::vector<std::string> Stack;
};

} // namespace kern

#endif
