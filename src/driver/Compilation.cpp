#include "Compilation.h"

#include "ast/ASTContext.h"
#include "ast/Interface.h"
#include "ast/Mangle.h"
#include "basic/Diagnostic.h"
#include "lex/Lexer.h"
#include "parse/Parser.h"
#include "sema/Sema.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/BLAKE3.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <tuple>

using namespace kern;

namespace {

/// Adds the time from its creation to its destruction to a total.
class Timed {
public:
  explicit Timed(Compilation::Times::Duration &Total)
      : Total(Total), Start(std::chrono::steady_clock::now()) {}
  ~Timed() { Total += std::chrono::steady_clock::now() - Start; }

private:
  Compilation::Times::Duration &Total;
  std::chrono::steady_clock::time_point Start;
};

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

/// Calls Fn with every variable a module declares at namespace scope or
/// as a static member of one of its classes, in the order written.
template <typename FnT> void forEachGlobal(const ModuleDecl &M, FnT Fn) {
  auto VisitClass = [&](auto &Self, const RecordDecl *R) -> void {
    for (const VarDecl *V : R->getStaticVars())
      Fn(V);
    for (const RecordDecl *N : R->getNested())
      if (N->isMade())
        Self(Self, N);
  };
  for (const TranslationUnit *TU : M.getFiles())
    for (const Decl *D : TU->getDecls()) {
      if (const auto *V = llvm::dyn_cast<VarDecl>(D))
        Fn(V);
      else if (const auto *R = llvm::dyn_cast<RecordDecl>(D))
        VisitClass(VisitClass, R);
    }
}

/// A short name for a piece of text: equal text, equal name.
class Hasher {
public:
  void add(llvm::StringRef Text) {
    // The length keeps "ab" + "c" apart from "a" + "bc".
    uint64_t Size = Text.size();
    H.update(llvm::ArrayRef<uint8_t>(reinterpret_cast<const uint8_t *>(&Size),
                                     sizeof(Size)));
    H.update(Text);
  }
  std::string result() {
    return llvm::toHex(H.final<16>(), /*LowerCase=*/true);
  }

private:
  llvm::BLAKE3 H;
};

/// Writes a file so that a reader sees the old content or the new, never
/// half of it: two builds may share a cache.
bool writeFileAtomically(llvm::StringRef Path, llvm::StringRef Content) {
  llvm::SmallString<128> Temp;
  int FD;
  if (llvm::sys::fs::createUniqueFile(Path + ".%%%%%%", FD, Temp))
    return false;
  {
    llvm::raw_fd_ostream OS(FD, /*shouldClose=*/true);
    OS << Content;
  }
  if (llvm::sys::fs::rename(Temp, Path)) {
    llvm::sys::fs::remove(Temp);
    return false;
  }
  return true;
}

} // namespace

Compilation::Compilation(llvm::SourceMgr &SM, DiagnosticEngine &Diags,
                         ASTContext &Ctx)
    : SM(SM), Diags(Diags), Ctx(Ctx), Lower(Ctx, SM) {}

std::string Compilation::moduleDir(llvm::StringRef Namespace) const {
  // The standard library comes with the compiler; every other module is
  // a directory of the program.
  bool IsStd = Namespace == "std" || Namespace.starts_with("std::");
  llvm::SmallString<128> Dir(IsStd ? StdDir : RootDir);
  if (IsStd)
    Namespace = Namespace.substr(Namespace.size() > 3 ? 5 : 3);
  for (llvm::StringRef Rest = Namespace; !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    llvm::sys::path::append(Dir, Part);
    Rest = Tail;
  }
  return std::string(Dir);
}

std::string Compilation::cachePath(llvm::StringRef Namespace,
                                   llvm::StringRef Extension) const {
  llvm::SmallString<128> Path(CacheDir);
  llvm::sys::path::append(Path, CacheConfig,
                          // No module can have this name.
                          (Namespace.empty() ? "+root" : dotted(Namespace)) +
                              Extension);
  return std::string(Path);
}

std::error_code Compilation::createCacheDir() {
  llvm::SmallString<128> Dir(CacheDir);
  llvm::sys::path::append(Dir, CacheConfig);
  std::error_code EC = llvm::sys::fs::create_directories(Dir);
  if (!EC)
    lockCache();
  return EC;
}

void Compilation::lockCache() {
  if (CacheLock != -1)
    return;
  llvm::SmallString<128> Path(CacheDir);
  llvm::sys::path::append(Path, CacheConfig, "lock");
  // A cache that cannot be written to is only read. The lock goes away
  // with the process, however it ends.
  if (llvm::sys::fs::openFileForReadWrite(Path, CacheLock,
                                          llvm::sys::fs::CD_OpenAlways,
                                          llvm::sys::fs::OF_None)) {
    CacheLock = -1;
    return;
  }
  if (!llvm::sys::fs::tryLockFile(CacheLock))
    return;
  llvm::errs() << "kernc: waiting for another build that uses '" << CacheDir
               << "'\n";
  // Some file systems have no locks: then the build goes on without.
  (void)llvm::sys::fs::lockFile(CacheLock);
}

bool Compilation::isSource(llvm::StringRef Path) const {
  for (unsigned ID = 1; ID <= SM.getNumBuffers(); ++ID)
    if (llvm::sys::fs::equivalent(
            Path, SM.getMemoryBuffer(ID)->getBufferIdentifier()))
      return true;
  return false;
}

void Compilation::notePlace(const Sema &S, llvm::SMLoc Loc) {
  unsigned Buffer = SM.FindBufferContainingLoc(Loc);
  for (auto &Entry : Modules) {
    ModuleState &State = Entry.second;
    if (!llvm::is_contained(State.Buffers, Buffer))
      continue;
    if (!State.Places)
      State.Places = std::make_unique<DeclIndex>(*State.Decl);
    S.noteName(State.Decl.get(), State.Places->nameOf(Loc));
    return;
  }
}

void Compilation::addDebugPlaces(const ModuleDecl &M, ModuleState &State) {
  // Taken from the KIR rather than noted while it is made, as other places
  // are: a function made from a template is made once, for the first module
  // that uses it, and any instruction in it can be from anywhere, such as
  // the default value of a member of a class of a third module.
  std::set<std::pair<std::string, llvm::StringRef>> Names;
  unsigned Buffer = 0;
  const char *Start = nullptr, *End = nullptr;
  const ModuleState *In = nullptr;
  auto Add = [&](llvm::SMLoc Loc) {
    if (!Loc.isValid())
      return;
    // Most are in the file of the one before.
    if (std::less<>()(Loc.getPointer(), Start) ||
        !std::less<>()(Loc.getPointer(), End) || !Start) {
      Buffer = SM.FindBufferContainingLoc(Loc);
      Start = SM.getMemoryBuffer(Buffer)->getBufferStart();
      End = SM.getMemoryBuffer(Buffer)->getBufferEnd();
      In = nullptr;
      for (auto &Entry : Modules)
        if (llvm::is_contained(Entry.second.Buffers, Buffer)) {
          In = &Entry.second;
          if (!Entry.second.Places)
            Entry.second.Places =
                std::make_unique<DeclIndex>(*Entry.second.Decl);
        }
    }
    if (In && In != &State)
      Names.insert({In->Decl->getNamespace().str(), In->Places->nameOf(Loc)});
  };
  for (const kir::Function *F : getKIR(M).Functions)
    if (const kir::DebugInfo *Info = F->getDebugInfo()) {
      for (const kir::DebugInfo::Scope &S : Info->Scopes)
        Add(S.Loc);
      llvm::SMLoc Last;
      for (const kir::DebugInfo::Place &P : Info->Places)
        if (P.Loc != Last)
          Add(Last = P.Loc);
      for (const kir::DebugInfo::Variable &V : Info->Variables)
        Add(V.Loc);
      if (const FunctionDecl *D = F->getDecl(); D && D->getBody())
        Add(D->getBody()->getLoc());
    }
  for (const auto &[Other, Name] : Names)
    if (!llvm::any_of(State.Uses, [&](const ModuleState::Use &U) {
          return U.Namespace == Other && U.Name == Name;
        }))
      State.Uses.push_back({Other, Name.str(), hashOf(Other, Name)});
}

std::string Compilation::otherSpelling(llvm::StringRef Namespace) const {
  // The last part first: "a.B" with a directory a/b.
  for (llvm::StringRef Rest = Namespace; !Rest.empty() && Rest != "std";) {
    auto [Outer, Part] = Rest.rsplit("::");
    if (Part.empty())
      std::swap(Outer, Part);
    std::string Parent = moduleDir(Outer);
    std::error_code EC;
    std::string Other;
    bool Same = false;
    for (llvm::sys::fs::directory_iterator
             It(Parent.empty() ? "." : Parent, EC),
         End;
         !EC && It != End && !Same; It.increment(EC)) {
      llvm::StringRef Name = llvm::sys::path::filename(It->path());
      Same = Name == Part;
      if (Name.equals_insensitive(Part))
        Other = Name.str();
    }
    // Nothing alike: it cannot be listed, or is called something else yet.
    if (!Same && !Other.empty())
      return Other;
    Rest = Outer;
  }
  return "";
}

std::string Compilation::ltoCacheDir() const {
  if (!UseCache)
    return std::string();
  llvm::SmallString<128> Dir(CacheDir);
  llvm::sys::path::append(Dir, CacheConfig, "lto");
  return std::string(Dir);
}

std::vector<Compilation::Unit> Compilation::getUnits() const {
  std::vector<Unit> Units;
  for (const std::string &Namespace : Order) {
    const ModuleState &State = Modules.find(Namespace)->second;
    Units.push_back({State.Decl.get(),
                     State.Cached ? cachePath(Namespace, ObjectExtension) : std::string(),
                     State.UpToDate});
  }
  return Units;
}

// The stamp of a module, one fact per line:
//
//   kern-stamp 4
//   compiler <id>
//   source <hash>
//   import <namespace>               for each module it imports
//   use <hash> <namespace> <name>    for each name of another module that
//                                    its code depends on
//   extern <convention> defined|declared <name>
//                                    for each extern "C" function it declares
//   name <hash> <name>               for each name it declares
bool Compilation::markBuilt(const ModuleDecl *M) {
  const ModuleState &State = Modules.find(M->getNamespace())->second;
  // The cache is not source: keep it out of version control without the
  // user having to know it exists.
  llvm::SmallString<128> Ignore(CacheDir);
  llvm::sys::path::append(Ignore, ".gitignore");
  if (!llvm::sys::fs::exists(Ignore))
    writeFileAtomically(Ignore, "*\n");
  std::string Stamp = "kern-stamp 4\ncompiler " + CompilerID + "\nsource " +
                      State.SourceHash + "\n";
  for (const std::string &Namespace : State.Imports)
    Stamp += "import " + Namespace + "\n";
  for (const ModuleState::Use &Use : State.Uses)
    Stamp += "use " + Use.Hash + " " + Use.Namespace + " " + Use.Name + "\n";
  for (const ModuleState::ExternC &F : State.Externs)
    Stamp += "extern " + F.Convention +
             (F.Defined ? " defined " : " declared ") + F.Name + "\n";
  std::vector<std::string> Names;
  for (const auto &Entry : State.NameHashes)
    Names.push_back("name " + Entry.second + " " + Entry.first().str() + "\n");
  std::sort(Names.begin(), Names.end());
  for (const std::string &Line : Names)
    Stamp += Line;
  // The interface is kept next to the stamp for people to read. The
  // compiler only ever compares the hashes.
  return writeFileAtomically(cachePath(M->getNamespace(), ".kni"),
                             State.InterfaceText) &&
         writeFileAtomically(cachePath(M->getNamespace(), ".stamp"), Stamp);
}

std::string Compilation::hashOf(llvm::StringRef Namespace,
                                llvm::StringRef Name) const {
  auto Module = Modules.find(Namespace);
  if (Module == Modules.end())
    return "(none)";
  auto Found = Module->second.NameHashes.find(Name);
  return Found == Module->second.NameHashes.end() ? "(none)" : Found->second;
}

bool Compilation::isUpToDate(llvm::StringRef Namespace) {
  ModuleState &State = Modules[Namespace];
  auto Stamp = llvm::MemoryBuffer::getFile(cachePath(Namespace, ".stamp"));
  if (!Stamp || !llvm::sys::fs::exists(cachePath(Namespace, ObjectExtension)))
    return false;

  llvm::SmallVector<llvm::StringRef, 16> Lines;
  (*Stamp)->getBuffer().split(Lines, '\n', -1, /*KeepEmpty=*/false);
  if (Lines.size() < 3 || Lines[0] != "kern-stamp 4" ||
      Lines[1] != "compiler " + CompilerID ||
      Lines[2] != "source " + State.SourceHash)
    return false;

  // The source is what it was. What is left is whether the names it uses
  // from other modules still stand for the same.
  //
  // A module the stamp mentions is loaded first, and brought up to date
  // if it is not. Anything wrong with it is reported where the import is
  // written, so this module is parsed after all.
  auto Load = [&](llvm::StringRef Other) {
    auto Found = Modules.find(Other);
    if (Found == Modules.end()) {
      std::string Dir = moduleDir(Other);
      llvm::ErrorOr<std::vector<std::string>> Files = listSources(Dir);
      if (!Files || Files->empty() || !otherSpelling(Other).empty())
        return false;
      loadModule(Other, *Files, /*ParseOnly=*/false);
      Found = Modules.find(Other);
    }
    return !Found->second.Loading;
  };
  std::vector<std::string> Imports;
  std::vector<ModuleState::Use> Uses;
  std::vector<ModuleState::ExternC> Externs;
  llvm::StringMap<std::string> Names;
  for (llvm::StringRef Line : llvm::ArrayRef(Lines).drop_front(3)) {
    if (Line.consume_front("import ")) {
      if (!Load(Line))
        return false;
      Imports.push_back(Line.str());
    } else if (Line.consume_front("use ")) {
      auto [Hash, Rest] = Line.split(' ');
      auto [Other, Name] = Rest.split(' ');
      if (!Load(Other) || hashOf(Other, Name) != Hash)
        return false;
      Uses.push_back({Other.str(), Name.str(), Hash.str()});
    } else if (Line.consume_front("extern ")) {
      auto [Convention, Rest] = Line.split(' ');
      auto [Defined, Name] = Rest.split(' ');
      Externs.push_back(
          {Name.str(), Convention.str(), Defined == "defined", {}});
    } else if (Line.consume_front("name ")) {
      auto [Hash, Name] = Line.split(' ');
      Names[Name] = Hash.str();
    } else {
      return false;
    }
  }
  // Loading another module may have moved the entries of the map.
  ModuleState &Now = Modules[Namespace];
  Now.NameHashes = std::move(Names);
  Now.Imports = std::move(Imports);
  Now.Uses = std::move(Uses);
  Now.Externs = std::move(Externs);
  return true;
}

/// What the C calling convention makes of a type. "const void*" and "const
/// char*" are passed alike, and a program may well declare a C function
/// with the one where the standard library has the other.
static std::string conventionOf(QualType T) {
  T = getRepresentation(T);
  if (T->isVoid())
    return "v";
  if (T->isFloating())
    return T->isBuiltin(BuiltinTypeKind::Float) ? "f" : "d";
  if (T->isBool() || T->isChar())
    return "i8";
  if (T->isInteger())
    return "i" + std::to_string(T->getIntegerWidth());
  return "p";
}

static std::string conventionOf(const FunctionDecl *F) {
  std::string Text = conventionOf(F->getReturnType()) + "(";
  for (const ParamDecl *P : F->getParams())
    Text +=
        (P == F->getParams().front() ? "" : ",") + conventionOf(P->getType());
  return Text + (F->isVariadic() ? ",...)" : ")");
}

void Compilation::checkExternC() {
  using ExternC = ModuleState::ExternC;
  // Calls Fn(A, module of A, B, module of B) for each two that differ.
  auto ForEachConflict = [&](auto Fn) {
    llvm::StringMap<std::pair<const ExternC *, llvm::StringRef>> Seen;
    for (const std::string &Namespace : Order)
      for (const ExternC &F : Modules.find(Namespace)->second.Externs) {
        auto [It, New] = Seen.try_emplace(F.Name, &F, Namespace);
        if (New)
          continue;
        auto [First, Where] = It->second;
        if (First->Convention != F.Convention ||
            (First->Defined && F.Defined && Namespace != Where))
          Fn(*First, Where, F, llvm::StringRef(Namespace));
        // A later definition is compared with the one there is.
        if (F.Defined && !First->Defined)
          It->second = {&F, Namespace};
      }
  };
  // A module that is up to date has not been parsed, so there is no place
  // to point at yet.
  llvm::StringSet<> Unparsed;
  ForEachConflict([&](const ExternC &, llvm::StringRef A, const ExternC &,
                      llvm::StringRef B) {
    for (llvm::StringRef Namespace : {A, B})
      if (!Modules.find(Namespace)->second.Parsed)
        Unparsed.insert(Namespace);
  });
  for (const auto &Entry : Unparsed)
    parseModule(Entry.first(), /*InterfaceOnly=*/true, /*ParseOnly=*/false);

  auto Shown = [](llvm::StringRef Namespace) {
    return Namespace.empty() ? std::string("the root module")
                             : "module '" + dotted(Namespace) + "'";
  };
  ForEachConflict([&](const ExternC &First, llvm::StringRef Where,
                      const ExternC &F, llvm::StringRef) {
    bool Differ = First.Convention != F.Convention;
    const char *What = Differ ? "declar" : "defin";
    Diags.error(F.Loc, "'" + F.Name + "' is " + What + "ed 'extern \"C\"' in " +
                           Shown(Where) + " too" +
                           (Differ ? ", with other types" : "") +
                           "; it is one function, known to the linker by its "
                           "name alone");
    Diags.note(First.Loc, llvm::Twine("the other ") + What +
                              (Differ ? "ation" : "ition") + " is here");
  });
}

llvm::ErrorOr<std::vector<std::string>>
Compilation::listSources(llvm::StringRef Dir) {
  std::vector<std::string> Files;
  std::error_code EC;
  for (llvm::sys::fs::directory_iterator It(Dir, EC), End; !EC && It != End;
       It.increment(EC))
    if (llvm::sys::path::extension(It->path()) == ".kn" &&
        !llvm::sys::fs::is_directory(It->path()))
      Files.push_back(It->path());
  // Going on with the files listed so far would compile another program.
  if (EC)
    return EC;
  // The order the file system lists them in must not show in the output.
  std::sort(Files.begin(), Files.end());
  return Files;
}

ModuleDecl *Compilation::loadProgram(llvm::StringRef Input,
                                     bool ParseOnlyRoot) {
  std::vector<std::string> Files;
  if (llvm::sys::fs::is_directory(Input)) {
    RootDir = Input.str();
    llvm::ErrorOr<std::vector<std::string>> Sources = listSources(Input);
    if (!Sources) {
      llvm::WithColor::error(llvm::errs(), "kernc")
          << "cannot read the directory '" << Input
          << "': " << Sources.getError().message() << '\n';
      return nullptr;
    }
    Files = std::move(*Sources);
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
    if (llvm::sys::path::extension(Input) != ".kn") {
      llvm::WithColor::error(llvm::errs(), "kernc")
          << Input
          << ": not a Kern source file; the name of one ends in "
             "'.kn'\n";
      return nullptr;
    }
    RootDir = llvm::sys::path::parent_path(Input).str();
    if (RootDir.empty())
      RootDir = ".";
    RootIsFile = true;
    Files.push_back(Input.str());
  }

  if (UseCache && CacheDir.empty()) {
    llvm::SmallString<128> Dir(RootDir);
    llvm::sys::path::append(Dir, ".kern");
    CacheDir = std::string(Dir);
  }
  if (UseCache) {
    // One that is not there yet is locked once it is created.
    llvm::SmallString<128> Dir(CacheDir);
    llvm::sys::path::append(Dir, CacheConfig);
    if (llvm::sys::fs::is_directory(Dir))
      lockCache();
  }
  ModuleDecl *Root = loadModule("", Files, ParseOnlyRoot)->Decl.get();
  if (!Diags.hasErrors())
    checkExternC();
  return Root;
}

const ModuleDecl *Compilation::resolveImport(const ImportDecl &Import,
                                             llvm::StringRef Importer) {
  llvm::StringRef Namespace = Import.Namespace;
  if (Namespace == Importer) {
    Diags.error(Import.Range.Start, "a module cannot import itself",
                Import.Range);
    return nullptr;
  }

  auto Found = Modules.find(Namespace);
  if (Found != Modules.end() && Found->second.Loading) {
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

  ModuleState *State;
  if (Found != Modules.end()) {
    State = &Found->second;
  } else {
    std::string Dir = moduleDir(Namespace);
    if (std::string Other = otherSpelling(Namespace); !Other.empty()) {
      Diags.error(Import.Range.Start,
                  "module '" + dotted(Namespace) +
                      "' not found: the directory is called '" + Other +
                      "', and capital and small letters differ",
                  Import.Range);
      return nullptr;
    }
    if (!llvm::sys::fs::is_directory(Dir)) {
      Diags.error(Import.Range.Start,
                  "module '" + dotted(Namespace) +
                      "' not found: there is no directory '" + Dir + "'",
                  Import.Range);
      return nullptr;
    }
    llvm::ErrorOr<std::vector<std::string>> Files = listSources(Dir);
    if (!Files) {
      Diags.error(Import.Range.Start,
                  "cannot read the directory '" + Dir + "' of module '" +
                      dotted(Namespace) + "': " + Files.getError().message(),
                  Import.Range);
      return nullptr;
    }
    if (Files->empty()) {
      Diags.error(Import.Range.Start,
                  "module '" + dotted(Namespace) +
                      "' has no source files: '" + Dir +
                      "' contains no .kn file",
                  Import.Range);
      return nullptr;
    }
    State = loadModule(Namespace, *Files, /*ParseOnly=*/false);
  }

  // An up-to-date module has not been parsed so far. Now that a module
  // being compiled needs its declarations, it is, without the bodies.
  if (!State->Parsed)
    parseModule(Namespace, /*InterfaceOnly=*/true, /*ParseOnly=*/false);
  return State->Decl.get();
}

std::vector<ImportDecl>
Compilation::getImpliedImports(llvm::ArrayRef<ImportDecl> Imports) {
  std::vector<ImportDecl> Implied;
  auto IsThere = [&](llvm::StringRef Namespace) {
    auto Names = [&](const ImportDecl &I) { return I.Namespace == Namespace; };
    return llvm::any_of(Imports, Names) || llvm::any_of(Implied, Names);
  };
  for (const ImportDecl &Import : Imports) {
    if (!Import.Target)
      continue;
    // Those the module itself gets this way are among its imports already.
    for (const TranslationUnit *TU : Import.Target->getFiles())
      for (const ImportDecl &Passed : TU->getImports())
        if (Passed.Exported && !IsThere(Passed.Namespace)) {
          Implied.push_back(Import);
          Implied.back().Namespace = Passed.Namespace;
          Implied.back().Target = Passed.Target;
          Implied.back().Implied = true;
        }
  }
  return Implied;
}

Compilation::ModuleState *
Compilation::loadModule(llvm::StringRef Namespace,
                        llvm::ArrayRef<std::string> Files, bool ParseOnly) {
  ModuleState &State = Modules[Namespace];
  State.Decl = std::make_unique<ModuleDecl>(Namespace.str());
  Stack.push_back(Namespace.str());

  // Read every file. SourceMgr owns the text; every SMLoc is a pointer
  // into it.
  Hasher Source;
  std::optional<Timed> Reading(std::in_place, Timings.Read);
  for (const std::string &Path : Files) {
    auto Buffer = llvm::MemoryBuffer::getFile(Path);
    if (!Buffer) {
      llvm::WithColor::error(llvm::errs(), "kernc")
          << Path << ": " << Buffer.getError().message() << "\n";
      Diags.countError();
      continue;
    }
    // The whole path, as std::source_location gives it to the program.
    Source.add(Path);
    Source.add((*Buffer)->getBuffer());
    State.Buffers.push_back(
        SM.AddNewSourceBuffer(std::move(*Buffer), llvm::SMLoc()));
  }
  State.SourceHash = Source.result();
  Reading.reset();

  State.Cached = UseCache && !(Namespace.empty() && RootIsFile);
  State.UpToDate = State.Cached && isUpToDate(Namespace);
  if (!State.UpToDate)
    parseModule(Namespace, /*InterfaceOnly=*/false, ParseOnly);

  State.Loading = false;
  Stack.pop_back();
  Order.push_back(Namespace.str());
  return &State;
}

void Compilation::parseModule(llvm::StringRef Namespace, bool InterfaceOnly,
                              bool ParseOnly) {
  ModuleState &State = Modules[Namespace];
  ModuleDecl *M = State.Decl.get();
  State.Parsed = true;

  // Step 1: tokenize every file. The class names of the whole module have
  // to be known before any of its files is parsed, since a file may use a
  // class that another file defines.
  std::vector<std::vector<Token>> Tokens;
  std::vector<Parser::DeclSkeleton> Skeletons;
  Parser::DeclSkeleton Skeleton;
  for (unsigned ID : State.Buffers) {
    Timed T(Timings.Lex);
    Tokens.push_back(Lexer(*SM.getMemoryBuffer(ID), Diags).lexAll());
    Skeletons.emplace_back();
    Parser::skimDeclarations(Tokens.back(), Skeletons.back());
    Skeleton.append(Skeletons.back());
  }

  // Step 2: the imports of every file, and the modules they name. Those
  // are loaded to the end before this module goes on.
  std::vector<std::unique_ptr<Parser>> Parsers;
  for (std::vector<Token> &FileTokens : Tokens) {
    Parsers.push_back(std::make_unique<Parser>(FileTokens, Ctx, Diags));
    Parsers.back()->setSkipBodies(InterfaceOnly);
    llvm::MutableArrayRef<ImportDecl> Imports = Parsers.back()->parseImports();
    for (ImportDecl &Import : Imports)
      Import.Target = resolveImport(Import, Namespace);
    Parsers.back()->addImpliedImports(getImpliedImports(Imports));
  }

  // Step 3: what the names of this module and of the imported ones are, as
  // far as the parser has to know.
  for (std::unique_ptr<Parser> &P : Parsers) {
    // "::Point" in the root module: its own names, from the global
    // namespace. No other module can see the root's.
    llvm::StringRef Own = Namespace.empty() ? "::" : Namespace;
    P->addModuleTypeNames(Own, &State.TypeNames);
    P->addModuleTemplateNames(Own, &State.TemplateNames);
    for (const ImportDecl &Import : P->parseImports()) {
      // All class names, exported or not: the parser only needs to know
      // that a name is a type. Using one that is not exported is an
      // error semantic analysis reports with a better message.
      ModuleState *Imported =
          Import.Target ? &Modules[Import.Namespace] : nullptr;
      P->addModuleTypeNames(Import.Namespace,
                            Imported ? &Imported->TypeNames : nullptr);
      P->addModuleTemplateNames(Import.Namespace,
                                Imported ? &Imported->TemplateNames : nullptr);
    }
  }
  // Once all files are read: a class gets the member types of a base that
  // another file declares, or another module.
  for (bool Changed = true; Changed;) {
    // Again from what is declared: namesOf has to know what is a copy.
    State.TypeNames.clear();
    Parser::namesOf(Skeleton, State.TypeNames, State.TemplateNames);
    Changed = false;
    for (size_t I = 0; I != Parsers.size(); ++I)
      Changed |= Parsers[I]->addImportedNames(Skeletons[I], State.TypeNames,
                                              State.TemplateNames, Skeleton);
  }
  llvm::StringSet<> UsedStdNames;
  for (size_t I = 0; I != Parsers.size(); ++I)
    Parsers[I]->addUsedStdNames(Skeletons[I], UsedStdNames);

  // Step 4: parse.
  for (std::unique_ptr<Parser> &P : Parsers) {
    P->addTypeNames(State.TypeNames);
    P->addTemplateNames(State.TemplateNames);
    P->setStdNames(&UsedStdNames);
    Timed T(Timings.Parse);
    M->addFile(P->parseTranslationUnit());
  }

  // Step 5: semantic analysis of the module as a whole. It runs after
  // syntax errors too: the parser drops what it could not parse, so the
  // tree is always well-formed, and the type errors in the rest are worth
  // reporting in the same run.
  if (ParseOnly)
    return;
  Sema S(Ctx, Diags);
  S.Deps = &Deps;
  // Each body becomes KIR as soon as it has been checked.
  S.OnBodyChecked = [this](const FunctionDecl *F, const hir::Body &Code) {
    if (TypedDump && F->getOwningModule()->isRoot()) {
      const RecordDecl *R = F->getParent();
      *TypedDump << "Function " << (R ? R->getQualifiedName() + "::" : "")
                 << (F->isConstructor()  ? "constructor"
                     : F->isDestructor() ? "destructor"
                                         : F->getName())
                 << '\n';
      hir::dump(Code, *TypedDump, 1);
    }
    Timed T(Timings.Lower);
    KIR[F] = Lower.lower(F, Code);
  };
  Lower.OnPlace = [this, &S](llvm::SMLoc Loc) { notePlace(S, Loc); };
  S.RunConstant = [this, &S](const hir::Expr *E, QualType T,
                             const hir::Body &Code, const FunctionDecl *Context,
                             const VarDecl *Result, bool Destroy) {
    return runConstant(S, E, T, Code, Context, Result, Destroy);
  };
  {
    // Lowering, and running code for constants, happen inside checking;
    // their shares are taken out again.
    Times::Duration Before = Timings.Lower + Timings.Evaluate;
    Timed T(Timings.Check);
    S.checkModule(*M, InterfaceOnly);
    Timings.Check -= Timings.Lower + Timings.Evaluate - Before;
  }

  // Step 6: what the module looks like from outside. An up-to-date module
  // has this in its stamp.
  // What destroys the constinit variables at exit: the module's, and the
  // static members of the classes made from templates meanwhile, which
  // belong to every module that uses them.
  if (!Diags.hasErrors()) {
    auto MakeExit = [&](const VarDecl *V) {
      if (!GlobalExits.count(V))
        if (auto Exit = Lower.lowerGlobalExit(V))
          GlobalExits[V] = std::move(Exit);
    };
    if (!InterfaceOnly)
      forEachGlobal(*M, MakeExit);
    const std::vector<RecordDecl *> &Made = Ctx.getMadeClasses();
    for (; ClassesWithExits != Made.size(); ++ClassesWithExits)
      for (const VarDecl *V : Made[ClassesWithExits]->getStaticVars())
        MakeExit(V);
  }
  if (Diags.hasErrors())
    return;
  State.Externs.clear();
  for (const TranslationUnit *TU : M->getFiles())
    for (const Decl *D : TU->getDecls())
      if (const auto *F = llvm::dyn_cast<FunctionDecl>(D);
          F && F->isExternC() && F->getReturnType())
        State.Externs.push_back({F->getName().str(), conventionOf(F),
                                 F->getDefinition() != nullptr,
                                 F->getNameLoc()});
  if (InterfaceOnly)
    return;
  for (const TranslationUnit *TU : M->getFiles())
    for (const ImportDecl &Import : TU->getImports())
      if (Import.Target && // not "import std;"
          std::find(State.Imports.begin(), State.Imports.end(),
                    Import.Namespace) == State.Imports.end())
        State.Imports.push_back(Import.Namespace.str());

  // What is not made by now is not needed: a mistake to ask for it.
  Ctx.Pending.Maker = nullptr;
  Timed InterfaceTime(Timings.Interface);
  Interface I = getInterface(
      *M, Deps,
      [&](const ModuleDecl &Other, llvm::StringRef Name) {
        return hashOf(Other.getNamespace(), Name);
      },
      [&](const FunctionDecl *F, std::string &Text,
          std::vector<const FunctionDecl *> &Callees) {
        auto It = KIR.find(F);
        if (It == KIR.end())
          return false;
        llvm::raw_string_ostream OS(Text);
        It->second->print(OS);
        Callees.assign(It->second->getCallees().begin(),
                       It->second->getCallees().end());
        return true;
      },
      [&](llvm::SMLoc Loc) {
        unsigned Buffer = SM.FindBufferContainingLoc(Loc);
        auto [Line, Column] = SM.getLineAndColumn(Loc, Buffer);
        return (SM.getMemoryBuffer(Buffer)->getBufferIdentifier() + ":" +
                llvm::Twine(Line) + ":" + llvm::Twine(Column))
            .str();
      });
  State.InterfaceText = std::move(I.Text);
  for (auto &[Name, Hash] : I.Hashes)
    State.NameHashes[Name] = std::move(Hash);

  // What this module was compiled against: every name of another module
  // that its code looked up, or that the code of an instantiation it uses
  // did.
  for (const UseSet::Name &Name : Deps.getAllNames(M)) {
    llvm::StringRef Other = Name.first->getNamespace();
    State.Uses.push_back(
        {Other.str(), Name.second.str(), hashOf(Other, Name.second)});
  }
  if (KeepDebugInfo)
    addDebugPlaces(*M, State);
  // Which imports the imported modules pass on says what a qualified name
  // of this one means, or whether it is ambiguous.
  for (const std::string &Imported : State.Imports)
    State.Uses.push_back({Imported, "import:", hashOf(Imported, "import:")});
  std::sort(State.Uses.begin(), State.Uses.end(),
            [](const ModuleState::Use &A, const ModuleState::Use &B) {
              return std::tie(A.Namespace, A.Name) <
                     std::tie(B.Namespace, B.Name);
            });
}

/// Calls Fn with every function a module defines that has a body, in the
/// order they are written. A member function is either defined inside its
/// class or by a separate top-level "T C::f() {...}".
template <typename FnT> static void forEachDefinition(const ModuleDecl &M, FnT Fn) {
  auto Visit = [&](const FunctionDecl *F) {
    // A comparison that is "= default" and cannot be made has a body all
    // the same.
    if (F && (F->getBody() || F->isSynthesized()) && !F->isDeleted())
      Fn(F);
  };
  // A class's own members, then those of the classes declared inside it.
  auto VisitClass = [&](auto &Self, const RecordDecl *R) -> void {
    // The copy and move constructors of a class with virtual bases are
    // functions even when the compiler makes them (spec §5.7).
    for (const FunctionDecl *F :
         R->getMemberFunctions(/*WithCompilerCopies=*/true))
      Visit(F);
    for (const RecordDecl *N : R->getNested())
      if (N->isMade())
        Self(Self, N);
  };
  for (const TranslationUnit *TU : M.getFiles())
    for (const Decl *D : TU->getDecls()) {
      if (const auto *F = llvm::dyn_cast<FunctionDecl>(D))
        Visit(F);
      else if (const auto *R = llvm::dyn_cast<RecordDecl>(D))
        VisitClass(VisitClass, R);
    }
}

kir::Module Compilation::getKIR(const ModuleDecl &M) const {
  kir::Module Out;
  Out.Decl = &M;
  const kir::Function *User = nullptr;
  auto Add = [&](const FunctionDecl *F) {
    // An immediate function has no code in the program: its calls were
    // computed while compiling (Sema::checkImmediateCall).
    if (F->isImmediate() || F->getCanonical()->isImmediate())
      return;
    auto It = KIR.find(F);
    // Every body the program uses was checked, and lowered right after.
    // Going on without one would fail at link time, far from the cause.
    if (It == KIR.end())
      llvm::report_fatal_error(
          llvm::Twine("kernc: internal error: '") + getSymbolName(F) +
          "' is used" +
          (User && User->getDecl()
               ? " by '" + getSymbolName(User->getDecl()) + "'"
               : std::string()) +
          " but its body was never checked");
    Out.Functions.push_back(It->second.get());
    if (const kir::Function *Base = It->second->getBaseVariant())
      Out.Functions.push_back(Base);
    // What destroys its static local variables goes with it.
    for (const auto &Exit : It->second->getExitFunctions())
      Out.Functions.push_back(Exit.get());
  };
  forEachDefinition(M, Add);

  // What the module registers to run at exit (kir::Module::ExitSymbol).
  Out.ExitSymbol = getExitSymbol(&M);
  for (const TranslationUnit *TU : M.getFiles())
    for (const ImportDecl &Import : TU->getImports())
      if (Import.Target) {
        std::string Symbol = getExitSymbol(Import.Target);
        if (!llvm::is_contained(Out.ImportedExits, Symbol))
          Out.ImportedExits.push_back(std::move(Symbol));
      }
  // The module's constinit variables that need destruction, and (found
  // below) the static members of classes made from templates that it uses.
  llvm::SmallVector<const VarDecl *, 8> Destroyed;
  forEachGlobal(M, [&](const VarDecl *V) {
    Out.Variables.push_back(V);
    if (GlobalExits.count(V))
      Destroyed.push_back(V);
  });
  for (const VarDecl *V : Destroyed)
    Out.Functions.push_back(GlobalExits.find(V)->second.get());
  llvm::SmallVector<const VarDecl *, 4> Shared;
  auto UseShared = [&](const VarDecl *V) {
    const RecordDecl *R = V->getParentClass();
    if (R && R->isInstantiated() && GlobalExits.count(V) &&
        !llvm::is_contained(Shared, V)) {
      Shared.push_back(V);
      Out.Functions.push_back(GlobalExits.find(V)->second.get());
    }
  };

  // An instantiation belongs to no module in particular: every module that
  // uses one has it (spec §8.1). One instantiation can call for more, so
  // the list grows while it is walked.
  llvm::DenseSet<const FunctionDecl *> Seen;
  auto Use = [&](const FunctionDecl *Callee, const kir::Function *By) {
    if ((Callee->isInstantiated() || Callee->isInLocalType() ||
         Callee->getInheritedFrom()) &&
        (Callee->getBody() || Callee->isClosureConversion() ||
         Callee->isSynthesized()) &&
        Seen.insert(Callee).second) {
      User = By;
      Add(Callee);
    }
  };
  // A constant the code names is copied into this module with its value,
  // and a pointer to a function in it needs the function, as a call does.
  // The address of another constant copies that one too.
  llvm::DenseSet<const ConstValue *> SeenValues;
  std::function<void(const ConstValue *, const kir::Function *)> UseValue =
      [&](const ConstValue *V, const kir::Function *By) {
        if (!V || !SeenValues.insert(V).second)
          return;
        if (V->TheKind == ConstValue::Function)
          Use(V->Fn, By);
        if (V->TheKind == ConstValue::Address && V->Static)
          UseValue(V->Static->Init, By);
        else if (V->TheKind == ConstValue::Address && V->Var) {
          UseShared(V->Var);
          UseValue(V->Temporary ? V->Var->getTemporaryValue()
                                : V->Var->getValue(),
                   By);
        }
        for (const ConstValue *M : V->Members)
          UseValue(M, By);
      };
  for (size_t I = 0; I != Out.Functions.size(); ++I) {
    const kir::Function *F = Out.Functions[I];
    for (const FunctionDecl *Callee : F->getCallees())
      Use(Callee, F);
    for (size_t G = 0; G != F->getNumGlobals(); ++G)
      if (F->getGlobal(G)->isGlobal()) {
        UseShared(F->getGlobal(G));
        UseValue(F->getGlobal(G)->getValue(), F);
      }
    for (size_t S = 0; S != F->getNumStatics(); ++S)
      UseValue(F->getStatic(S).Init, F);
    for (size_t C = 0; C != F->getNumConstants(); ++C)
      UseValue(F->getConstant(C).Init, F);
  }
  // A variable is registered after the ones its value points to, through
  // any number of others, so that it is destroyed before them; otherwise
  // in the order written, so that the one written last is destroyed
  // first. The static members of classes made from templates come first:
  // what the module writes may point to them.
  Destroyed.insert(Destroyed.begin(), Shared.begin(), Shared.end());
  llvm::DenseMap<const VarDecl *, llvm::SmallVector<const VarDecl *, 2>>
      PointsTo;
  for (const VarDecl *V : Destroyed) {
    llvm::DenseSet<const ConstValue *> Seen;
    std::function<void(const ConstValue *)> Walk = [&](const ConstValue *C) {
      if (!C || !Seen.insert(C).second)
        return;
      if (C->TheKind == ConstValue::Address && C->Static) {
        Walk(C->Static->Init);
      } else if (C->TheKind == ConstValue::Address && C->Var) {
        // A variable of another module: that module's registration
        // orders it.
        if (C->Var != V && llvm::is_contained(Destroyed, C->Var) &&
            !llvm::is_contained(PointsTo[V], C->Var))
          PointsTo[V].push_back(C->Var);
        Walk(C->Temporary ? C->Var->getTemporaryValue()
                          : C->Var->getValue());
      }
      for (const ConstValue *Member : C->Members)
        Walk(Member);
    };
    Walk(V->getValue());
    Walk(V->getTemporaryValue());
  }
  llvm::DenseSet<const VarDecl *> Registered;
  std::function<void(const VarDecl *)> Register = [&](const VarDecl *V) {
    if (!Registered.insert(V).second)
      return;
    // In the order written: PointsTo follows the value, not the source.
    llvm::SmallVector<const VarDecl *, 2> Targets = PointsTo.lookup(V);
    llvm::sort(Targets, [&](const VarDecl *A, const VarDecl *B) {
      return llvm::find(Destroyed, A) < llvm::find(Destroyed, B);
    });
    for (const VarDecl *Target : Targets)
      Register(Target);
    Out.Exits.push_back({GlobalExits.find(V)->second.get(),
                         llvm::is_contained(Shared, V)});
  };
  for (const VarDecl *V : Destroyed)
    Register(V);

  // Semantic analysis decided which functions no other module can call
  // (Sema::computeLinkage). If it was wrong the linker would say so, with
  // a symbol name and nothing else.
  for (size_t I = 0; I != Out.Functions.size(); ++I)
    for (const FunctionDecl *Callee : Out.Functions[I]->getCallees()) {
      if (!Callee->isInternal() || Callee->isInstantiated())
        continue;
      const FunctionDecl *C = Callee->getCanonical();
      const ModuleDecl *Home =
          C->getParent() ? C->getParent()->getModule() : C->getModule();
      if (Home && Home != &M)
        llvm::report_fatal_error(
            llvm::Twine("kernc: internal error: '") + C->getName() +
            "' of module '" + Home->getName() +
            "' has internal linkage but is called from module '" +
            M.getName() + "'");
    }
  return Out;
}

void Compilation::discardKIR(const ModuleDecl &M) {
  // A constexpr function stays: the modules compiled later may run it.
  forEachDefinition(M, [&](const FunctionDecl *F) {
    if (!F->isConstexpr() && !F->getCanonical()->isConstexpr() &&
        !F->isInLocalType() && !F->isSynthesized())
      KIR.erase(F);
  });
  forEachGlobal(M, [&](const VarDecl *V) { GlobalExits.erase(V); });
}

namespace {
/// What the interpreter asks of a compilation.
class Host : public kir::InterpHost {
public:
  Host(
      Sema &S,
      llvm::DenseMap<const FunctionDecl *, std::unique_ptr<kir::Function>> &KIR,
      const VarDecl *Result, Compilation::Times &Timings)
      : S(S), KIR(KIR), Result(Result), Timings(Timings) {}

  const kir::Function *getFunction(const FunctionDecl *F,
                                   Missing &Why) override {
    S.noteRun(F);
    // The compiler writes the code of some functions itself: a special
    // member function, and a lambda's conversion to a function pointer.
    const FunctionDecl *Def = F->getDefinition();
    if (!Def && (F->isSynthesized() || F->isClosureConversion()))
      Def = F;
    if (Def)
      if (auto It = KIR.find(Def); It != KIR.end())
        return It->second.get();
    // Not checked yet: a function declared further down, of a module that
    // was only read for its declarations, or made from a template.
    // Checking it is no part of the computation that needs it.
    Compilation::Times::Duration Preparing{};
    {
      Timed Time(Preparing);
      Def = S.prepareBody(F);
    }
    Timings.Evaluate -= Preparing;
    if (!Def) {
      Why = Missing::NoBody;
      return nullptr;
    }
    if (auto It = KIR.find(Def); It != KIR.end())
      return It->second.get();
    // Checked, and still none: checking it found errors, or something it
    // uses has them, or it is the body being checked now.
    Why = S.isBodySound(Def) ? Missing::BeingChecked : Missing::Errors;
    return nullptr;
  }

  const ConstValue *getLocalConstant(const VarDecl *V,
                                     QualType &T) override {
    return S.getLocalConstant(V, T);
  }
  const VarDecl *getResultVariable() override { return Result; }

private:
  Sema &S;
  llvm::DenseMap<const FunctionDecl *, std::unique_ptr<kir::Function>> &KIR;
  const VarDecl *Result;
  Compilation::Times &Timings;
};
} // namespace

Sema::ConstantRun Compilation::runConstant(Sema &S, const hir::Expr *E,
                                           QualType T, const hir::Body &Code,
                                           const FunctionDecl *Context,
                                           const VarDecl *Result,
                                           bool Destroy) {
  Sema::ConstantRun Run;
  std::unique_ptr<kir::Function> F, D;
  {
    Timed Time(Timings.Lower);
    // Inside a use of default code: what std::source_location says.
    Lower.setUseSite(S.useSiteLoc(), S.useSiteFunction(),
                     S.useSiteImplicit());
    F = Lower.lowerConstant(E, T, Code, Context, Run.NotConstant);
    if (Destroy)
      D = Lower.lowerDestroy(T, Context, E->Loc);
  }
  if (Run.NotConstant)
    return Run;
  Host H(S, KIR, Result, Timings);
  kir::InterpFailure Failure;
  {
    Timed Time(Timings.Evaluate);
    Run.Value = kir::interpret(*F, Ctx, H, Limits, Failure, D.get());
  }
  if (!Run.Value) {
    Run.OfErrors = Failure.OfErrors;
    Run.Message = std::move(Failure.Message);
    Run.Loc = Failure.Loc;
    Run.Notes = std::move(Failure.Notes);
    Run.Destroying = Failure.Destroying;
  }
  return Run;
}
