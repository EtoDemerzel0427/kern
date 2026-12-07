#include "Compilation.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "lex/Lexer.h"
#include "parse/Parser.h"
#include "sema/Sema.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/WithColor.h"
#include <algorithm>

using namespace kern;

namespace {

/// "net::http" as it is written in an import: "net.http".
std::string dotted(llvm::StringRef Namespace) {
  std::string Name;
  for (llvm::StringRef Rest = Namespace; !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    Name += (Name.empty() ? "" : ".") + Part.str();
    Rest = Tail;
  }
  return Name;
}

} // namespace

std::vector<std::string> Compilation::listSources(llvm::StringRef Dir) {
  std::vector<std::string> Files;
  std::error_code EC;
  for (llvm::sys::fs::directory_iterator It(Dir, EC), End; !EC && It != End;
       It.increment(EC))
    if (llvm::sys::path::extension(It->path()) == ".kn" &&
        !llvm::sys::fs::is_directory(It->path()))
      Files.push_back(It->path());
  // The order the file system lists them in must not show in the output.
  std::sort(Files.begin(), Files.end());
  return Files;
}

ModuleDecl *Compilation::loadProgram(llvm::StringRef Input,
                                     bool ParseOnlyRoot) {
  std::vector<std::string> Files;
  if (llvm::sys::fs::is_directory(Input)) {
    RootDir = Input.str();
    Files = listSources(Input);
    if (Files.empty()) {
      llvm::WithColor::error(llvm::errs(), "kernc")
          << Input << ": the directory has no .kn files\n";
      return nullptr;
    }
  } else {
    if (!llvm::sys::fs::exists(Input)) {
      llvm::WithColor::error(llvm::errs(), "kernc")
          << Input << ": "
          << std::make_error_code(std::errc::no_such_file_or_directory)
                 .message()
          << "\n";
      return nullptr;
    }
    RootDir = llvm::sys::path::parent_path(Input).str();
    if (RootDir.empty())
      RootDir = ".";
    Files.push_back(Input.str());
  }
  return loadModule("", Files, ParseOnlyRoot);
}

const ModuleDecl *Compilation::resolveImport(const ImportDecl &Import,
                                             llvm::StringRef Importer) {
  llvm::StringRef Namespace = Import.Namespace;
  // The standard library does not exist yet. Importing it is accepted so
  // that programs can be written the way they will look; the one name it
  // provides, std::move, is built into the compiler.
  if (Namespace == "std")
    return nullptr;
  if (Namespace == Importer) {
    Diags.error(Import.Range.Start, "a module cannot import itself",
                Import.Range);
    return nullptr;
  }

  auto Found = Modules.find(Namespace);
  if (Found != Modules.end()) {
    if (!Found->second.Loading)
      return Found->second.Decl.get();
    // Still being loaded: this import closes a cycle.
    std::string Cycle;
    bool InCycle = false;
    for (const std::string &Name : Stack) {
      InCycle |= Name == Namespace;
      if (InCycle)
        Cycle += (Name.empty() ? "the root module" : dotted(Name)) + " -> ";
    }
    Diags.error(Import.Range.Start,
                "modules cannot import each other in a cycle: " + Cycle +
                    dotted(Namespace),
                Import.Range);
    return nullptr;
  }

  llvm::SmallString<128> Dir(RootDir);
  for (llvm::StringRef Rest = Namespace; !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    llvm::sys::path::append(Dir, Part);
    Rest = Tail;
  }
  if (!llvm::sys::fs::is_directory(Dir)) {
    Diags.error(Import.Range.Start,
                "module '" + dotted(Namespace) +
                    "' not found: there is no directory '" + Dir + "'",
                Import.Range);
    return nullptr;
  }
  std::vector<std::string> Files = listSources(Dir);
  if (Files.empty()) {
    Diags.error(Import.Range.Start,
                "module '" + dotted(Namespace) + "' has no source files: '" +
                    Dir + "' contains no .kn file",
                Import.Range);
    return nullptr;
  }
  return loadModule(Namespace, Files, /*ParseOnly=*/false);
}

ModuleDecl *Compilation::loadModule(llvm::StringRef Namespace,
                                    llvm::ArrayRef<std::string> Files,
                                    bool ParseOnly) {
  ModuleState &State = Modules[Namespace];
  State.Decl = std::make_unique<ModuleDecl>(Namespace.str());
  ModuleDecl *M = State.Decl.get();
  Stack.push_back(Namespace.str());

  // Step 1: read and tokenize every file. The class names of the whole
  // module have to be known before any of its files is parsed, since a
  // file may use a class that another file defines.
  std::vector<std::vector<Token>> Tokens;
  for (const std::string &Path : Files) {
    auto Buffer = llvm::MemoryBuffer::getFile(Path);
    if (!Buffer) {
      llvm::WithColor::error(llvm::errs(), "kernc")
          << Path << ": " << Buffer.getError().message() << "\n";
      Diags.countError();
      continue;
    }
    // SourceMgr owns the text. Every SMLoc is a pointer into it.
    unsigned ID = SM.AddNewSourceBuffer(std::move(*Buffer), llvm::SMLoc());
    Tokens.push_back(Lexer(*SM.getMemoryBuffer(ID), Diags).lexAll());
    Parser::collectTypeNames(Tokens.back(), State.TypeNames);
  }

  // Step 2: the imports of every file, and the modules they name. Those
  // are loaded to the end before this module goes on.
  std::vector<std::unique_ptr<Parser>> Parsers;
  for (const std::vector<Token> &FileTokens : Tokens) {
    Parsers.push_back(std::make_unique<Parser>(FileTokens, Ctx, Diags));
    for (ImportDecl &Import : Parsers.back()->parseImports())
      Import.Target = resolveImport(Import, Namespace);
  }

  // Step 3: parse. Loading other modules may have grown the map, so the
  // state is looked up again rather than kept across step 2.
  ModuleState &Self = Modules[Namespace];
  for (std::unique_ptr<Parser> &P : Parsers) {
    P->addTypeNames(Self.TypeNames);
    if (!Namespace.empty())
      P->addModuleTypeNames(Namespace, &Self.TypeNames);
    for (const ImportDecl &Import : P->parseImports())
      // All class names, exported or not: the parser only needs to know
      // that a name is a type. Using one that is not exported is an
      // error semantic analysis reports with a better message.
      P->addModuleTypeNames(Import.Namespace,
                            Import.Target ? &Modules[Import.Namespace].TypeNames
                                          : nullptr);
    M->addFile(P->parseTranslationUnit());
  }

  // Step 4: semantic analysis of the module as a whole. It runs after
  // syntax errors too: the parser drops what it could not parse, so the
  // tree is always well-formed, and the type errors in the rest are worth
  // reporting in the same run.
  if (!ParseOnly)
    Sema(Ctx, Diags).checkModule(*M);

  Self.Loading = false;
  Stack.pop_back();
  Order.push_back(M);
  return M;
}
