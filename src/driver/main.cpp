// kernc: the command-line entry point of the Kern compiler.
//
// The pipeline, each stage feeding the next:
//
//   source text --Lexer--> tokens --Parser--> syntax tree --Sema--> typed
//   tree --CodeGen--> LLVM IR --LLVM--> object file --system linker-->
//   executable
//
// A program is made of modules, one per directory. The front end runs on a
// module after the modules it imports; when it is done with all of them,
// the back end runs on the modules separately, several at a time, and the
// linker joins the object files. From -O1 on, the back end stops at
// bitcode, and ThinLTO makes the object files: each module first imports
// the functions of other modules worth inlining into it (spec §15).
//
// A --dump-* or --emit-* option stops the pipeline early and prints what
// that stage produced.

#include "hir/Hir.h"
#include "ast/ASTContext.h"
#include "ast/ASTDumper.h"
#include "ast/Decl.h"
#include "basic/Diagnostic.h"
#include "basic/Target.h"
#include "Compilation.h"
#include "codegen/CodeGen.h"
#include "kir/KIR.h"
#include "lex/Lexer.h"
#include "lower/Lower.h"
#include "parse/Parser.h"
#include "sema/Sema.h"
#include "llvm/Config/llvm-config.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/PrettyStackTrace.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/ThreadPool.h"
#include "llvm/Support/Threading.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include <chrono>
#include <mutex>

namespace {

// What --help lists. LLVM registers hundreds of options of its own, which
// still work but are not Kern's.
llvm::cl::OptionCategory KernOptions("Kern options");

llvm::cl::opt<std::string>
    InputFile(llvm::cl::Positional, llvm::cl::cat(KernOptions),
              llvm::cl::desc("<input.kn or package directory>"),
              llvm::cl::Required);

llvm::cl::opt<bool>
    DumpTokens("dump-tokens", llvm::cl::cat(KernOptions),
               llvm::cl::desc("Print the token stream and stop"));

llvm::cl::opt<bool> DumpAST("dump-ast", llvm::cl::cat(KernOptions),
                            llvm::cl::desc("Print the syntax tree and stop"));

llvm::cl::opt<bool> DumpTypedAST(
    "dump-typed-ast", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Print the typed tree of each function and stop"));

// On by default in a compiler built with assertions, which is the one the
// tests run.
llvm::cl::opt<bool> VerifyKIR(
    "verify-kir", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Check the KIR the compiler produces against the rules "
                   "of KIR"),
#ifdef NDEBUG
    llvm::cl::init(false)
#else
    llvm::cl::init(true)
#endif
);

llvm::cl::opt<bool> DumpKIR(
    "dump-kir", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Print Kern's intermediate representation and stop"));

llvm::cl::opt<bool> EmitLLVM("emit-llvm", llvm::cl::cat(KernOptions),
                             llvm::cl::desc("Print LLVM IR and stop"));

llvm::cl::opt<bool>
    CompileOnly("c", llvm::cl::cat(KernOptions),
                llvm::cl::desc("Write an object file; do not link"));

llvm::cl::opt<std::string> OutputFile("o", llvm::cl::cat(KernOptions),
                                      llvm::cl::desc("Output file"),
                                      llvm::cl::value_desc("file"));

llvm::cl::opt<unsigned> OptLevel("O", llvm::cl::Prefix,
                                 llvm::cl::cat(KernOptions),
                                 llvm::cl::desc("Optimization level, 0 to 3"),
                                 llvm::cl::init(0));

llvm::cl::opt<bool>
    DebugInfo("g", llvm::cl::cat(KernOptions),
              llvm::cl::desc("Keep what a debugger wants to know: lines, "
                             "functions, variables and types"));

// How far running code while compiling may go (spec §10). The names and
// defaults are clang's.
llvm::cl::opt<uint64_t> ConstexprSteps(
    "fconstexpr-steps", llvm::cl::cat(KernOptions),
    llvm::cl::desc("How many steps a computation while compiling may take"),
    llvm::cl::init(1048576));
llvm::cl::opt<unsigned>
    ConstexprDepth("fconstexpr-depth", llvm::cl::cat(KernOptions),
                   llvm::cl::desc("How deep calls while compiling may nest"),
                   llvm::cl::init(512));
llvm::cl::opt<unsigned> ConstexprBacktraceLimit(
    "fconstexpr-backtrace-limit", llvm::cl::cat(KernOptions),
    llvm::cl::desc("How many calls an error while compiling shows; 0 for "
                   "all"),
    llvm::cl::init(10));
llvm::cl::opt<unsigned> TemplateBacktraceLimit(
    "ftemplate-backtrace-limit", llvm::cl::cat(KernOptions),
    llvm::cl::desc("How many of the templates that led to an error are "
                   "shown; 0 for all"),
    llvm::cl::init(10));

llvm::cl::opt<bool>
    NoLTO("fno-lto", llvm::cl::cat(KernOptions),
          llvm::cl::desc("Optimize each module alone: no function of one "
                         "module is inlined into another"));
llvm::cl::opt<bool> NoStrictAliasing(
    "fno-strict-aliasing", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Do not optimize on the rule that an object is only "
                   "accessed as its own type"));

llvm::cl::opt<bool> NoDebugAssert(
    "fno-debug-assert", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Leave out the checks of std::debug_assert; those of "
                   "std::assert stay"));

llvm::cl::opt<std::string> CPUName(
    "mcpu", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Make code for this processor and later ones like it, "
                   "which may not run on others: a name as clang has it, or "
                   "'native' for this machine"),
    llvm::cl::value_desc("name"));

// For testing the compiler: shows reads of an object's storage after its
// end (CodeGenOptions::PoisonEnded).
llvm::cl::opt<bool> PoisonEnded(
    "fpoison-ended-objects", llvm::cl::Hidden, llvm::cl::cat(KernOptions),
    llvm::cl::desc("Fill the storage of an object with 0xAA where it ends"));

llvm::cl::opt<std::string> StdDir(
    "std-dir", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Where the standard library is (default: lib/kern/std "
                   "next to the directory of the compiler)"),
    llvm::cl::value_desc("dir"));

llvm::cl::opt<bool> NoCache(
    "no-cache", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Compile every module again; do not keep object files"));

llvm::cl::opt<std::string> CacheDir(
    "cache-dir", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Where object files are kept between builds (default: "
                   ".kern in the package root)"),
    llvm::cl::value_desc("dir"));

llvm::cl::opt<bool> Verbose("v", llvm::cl::cat(KernOptions),
                            llvm::cl::desc("Say which modules are compiled"));

llvm::cl::opt<bool> TimeReport(
    "time-report", llvm::cl::cat(KernOptions),
    llvm::cl::desc("Print how long each stage of the compiler took"));

llvm::cl::opt<unsigned> NumJobs(
    "j", llvm::cl::Prefix, llvm::cl::cat(KernOptions),
    llvm::cl::desc("How many modules to compile at the same time (default: "
                   "one per processor core)"),
    llvm::cl::init(0));

void printVersion(llvm::raw_ostream &OS) {
  OS << "kernc " KERN_VERSION " (LLVM " LLVM_VERSION_STRING ")\n";
  OS << "default target: " << kern::targetTriple().str() << "\n";
}

// One token per line: kind 'text' <line:column>
void dumpTokens(const std::vector<kern::Token> &Tokens,
                const llvm::SourceMgr &SM, unsigned BufferID) {
  for (const kern::Token &Tok : Tokens) {
    auto [Line, Col] = SM.getLineAndColumn(Tok.getLocation(), BufferID);
    llvm::outs() << kern::tok::getTokenName(Tok.getKind()) << " '"
                 << Tok.getText() << "' <" << Line << ":" << Col << ">\n";
  }
}

int fail(const llvm::Twine &Msg) {
  llvm::WithColor::error(llvm::errs(), "kernc") << Msg << "\n";
  return 1;
}

// Linking is left to the system C compiler driver. It knows where the C
// library and the startup code live on this machine, which is exactly the
// knowledge kernc would otherwise have to duplicate per platform.
int linkExecutable(llvm::ArrayRef<std::string> Objects,
                   llvm::StringRef Output) {
  llvm::ErrorOr<std::string> CC = llvm::sys::findProgramByName("cc");
  if (!CC)
    return fail("cannot find 'cc' to link the program: install gcc or clang, "
                "or use -c to stop at the object file");
  llvm::SmallVector<llvm::StringRef, 8> Args = {*CC};
  Args.append(Objects.begin(), Objects.end());
  // Functions and data nothing uses are left out of the program: an
  // exported function every caller inlined, or the parts of std a program
  // does not call, such as to_chars's tables. A program to debug keeps
  // them: the debugger can call any of them.
  const llvm::Triple &Host = kern::targetTriple();
  if (OptLevel > 0 || !DebugInfo) {
    if (Host.isOSDarwin())
      Args.push_back("-Wl,-dead_strip");
    else if (Host.isOSBinFormatELF())
      Args.push_back("-Wl,--gc-sections");
  }
  // What std::sin and the like call is in a library of its own on Linux.
  // So are the threads, before glibc 2.34.
  if (Host.isOSBinFormatELF()) {
    Args.push_back("-lm");
    Args.push_back("-pthread");
  }
  Args.push_back("-o");
  Args.push_back(Output);
  std::string Error;
  int Status = llvm::sys::ExecuteAndWait(*CC, Args, std::nullopt, {}, 0, 0,
                                         &Error);
  if (Status != 0)
    return fail("linking failed" + (Error.empty() ? "" : ": " + Error));
  return 0;
}

// On macOS the linker leaves the debug information in the object files and
// notes in the program where they are. When they are about to be removed,
// it is collected in a file next to the program, "prog.dSYM", as clang does
// when it compiles and links in one go.
void collectDebugInfo(llvm::StringRef Program) {
  std::string Error = "it is not installed";
  if (llvm::ErrorOr<std::string> Tool =
          llvm::sys::findProgramByName("dsymutil")) {
    std::string Into = (Program + ".dSYM").str();
    llvm::StringRef Args[] = {*Tool, Program, "-o", Into};
    if (llvm::sys::ExecuteAndWait(*Tool, Args, std::nullopt, {}, 0, 0,
                                  &Error) == 0)
      return;
  }
  llvm::WithColor::warning(llvm::errs(), "kernc")
      << "'" << Program << "' has no debug information: dsymutil failed"
      << (Error.empty() ? "" : ": " + Error) << "\n";
}

// Identifies this build of the compiler. Object files made by another
// build are not trusted: the code it generates may differ.
std::string getCompilerID(const char *Argv0) {
  std::string ID = "kernc-" KERN_VERSION "-llvm-" LLVM_VERSION_STRING;
  std::string Path =
      llvm::sys::fs::getMainExecutable(Argv0, (void *)(intptr_t)&fail);
  llvm::sys::fs::file_status Status;
  if (!llvm::sys::fs::status(Path, Status))
    ID += "-" + std::to_string(Status.getSize()) + "-" +
          std::to_string(
              Status.getLastModificationTime().time_since_epoch().count());
  return ID;
}

} // namespace

int main(int argc, char **argv) {
  llvm::setBugReportMsg(
      "kernc crashed, which is a bug in it. Please report it at "
      "https://github.com/EtoDemerzel0427/kern/issues with the program and "
      "what follows.\n");
  llvm::InitLLVM X(argc, argv);
  llvm::cl::SetVersionPrinter(printVersion);
  llvm::cl::HideUnrelatedOptions(
      {&KernOptions, &llvm::getColorCategory()});
  llvm::cl::ParseCommandLineOptions(argc, argv, "Kern compiler\n");

  llvm::SourceMgr SM;
  kern::DiagnosticEngine Diags(SM, llvm::errs());
  Diags.setStepLimit(TemplateBacktraceLimit);

  if (DumpTokens) {
    auto BufferOrErr = llvm::MemoryBuffer::getFile(InputFile);
    if (!BufferOrErr)
      return fail(InputFile + ": " + BufferOrErr.getError().message());
    unsigned BufferID =
        SM.AddNewSourceBuffer(std::move(*BufferOrErr), llvm::SMLoc());
    kern::Lexer Lex(*SM.getMemoryBuffer(BufferID), Diags);
    dumpTokens(Lex.lexAll(), SM, BufferID);
    return Diags.hasErrors() ? 1 : 0;
  }

  // The front end: find the modules of the program, parse and check them.
  // It keeps going after errors, since more errors per run is better.
  kern::ASTContext Ctx;
  kern::Compilation Program(SM, Diags, Ctx);
  if (OptLevel > 3)
    return fail("-O takes a level from 0 to 3");
  // The debug information has the whole path of each file, so object files
  // with it are for this directory only.
  std::string WorkingDir;
  if (DebugInfo) {
    llvm::SmallString<128> Dir;
    llvm::sys::fs::current_path(Dir);
    WorkingDir = ("-in-" + Dir).str();
    Program.keepDebugInfo();
  }
  if (NoDebugAssert)
    Program.leaveOutDebugAsserts();
  std::string Error;
  std::optional<std::string> OldestMacOS = kern::deploymentTarget(Error);
  if (!OldestMacOS)
    return fail(Error);
  std::optional<kern::TargetCPU> Target = kern::findTargetCPU(CPUName, Error);
  if (!Target)
    return fail(Error);
  // Fails here, once, if LLVM cannot generate code for this machine.
  if (std::unique_ptr<llvm::TargetMachine> TM =
          kern::createHostTargetMachine(*Target, OptLevel, Error))
    Ctx.VectorBytes = kern::vectorBytes(*TM);
  else
    return fail(Error);
  // Object files are kept between builds when the result is a linked
  // program. Every other mode needs the syntax tree of every module.
  // --cache-dir asks for the cache even after --no-cache.
  bool Stops = DumpAST || DumpTypedAST || DumpKIR || EmitLLVM || CompileOnly;
  if (!Stops && (!NoCache || !CacheDir.empty()))
    Program.enableCache(
        CacheDir,
        "O" + std::to_string(OptLevel) +
            (NoStrictAliasing ? "-no-strict-aliasing" : "") +
            (PoisonEnded ? "-poison-ended" : "") +
            (NoDebugAssert ? "-no-debug-assert" : "") +
            (NoLTO && OptLevel > 0 ? "-no-lto" : "") +
            (DebugInfo ? "-g" : "") +
            (CPUName.empty() ? "" : "-cpu-" + Target->CPU) +
            (OldestMacOS->empty() ? "" : "-macos-" + *OldestMacOS),
        // A constraint that cannot be computed within the
        // limits does not hold.
        getCompilerID(argv[0]) + "-steps-" + std::to_string(ConstexprSteps) +
            "-depth-" + std::to_string(ConstexprDepth) + WorkingDir +
            "-features-" + Target->Features,
        /*Bitcode=*/OptLevel > 0 && !NoLTO);
  if (StdDir.empty()) {
    llvm::SmallString<128> Dir(
        llvm::sys::fs::getMainExecutable(argv[0], (void *)(intptr_t)&fail));
    llvm::sys::path::remove_filename(Dir);
    llvm::sys::path::append(Dir, "..", "lib", "kern", "std");
    llvm::sys::path::remove_dots(Dir, /*remove_dot_dot=*/true);
    StdDir = std::string(Dir);
  }
  Program.setStdDir(StdDir);
  Program.getInterpLimits().Steps = ConstexprSteps;
  Program.getInterpLimits().Depth = ConstexprDepth;
  Program.getInterpLimits().BacktraceLimit = ConstexprBacktraceLimit;
  if (DumpTypedAST)
    Program.dumpTypedTrees(llvm::outs());
  kern::ModuleDecl *Root =
      Program.loadProgram(InputFile, /*ParseOnlyRoot=*/DumpAST);
  if (!Root)
    return 1;

  if (DumpAST)
    for (const kern::TranslationUnit *TU : Root->getFiles())
      kern::dumpAST(*TU, SM, llvm::outs());

  // Code generation assumes a correct program. This is the line no error
  // may cross.
  if (Diags.hasErrors())
    return 1;
  if (DumpAST || DumpTypedAST)
    return 0;

  // "kernc main.kn -o main.kn" must not cost anybody their program.
  if (!DumpKIR && !OutputFile.empty()) {
    if (Program.isSource(OutputFile))
      return fail("the output file '" + OutputFile +
                  "' is one of the source files");
    if (llvm::sys::fs::is_directory(OutputFile))
      return fail("the output file '" + OutputFile + "' is a directory");
    llvm::StringRef Dir = llvm::sys::path::parent_path(OutputFile);
    if (!Dir.empty() && !llvm::sys::fs::is_directory(Dir))
      return fail("the output file '" + OutputFile +
                  "' cannot be written: there is no directory '" + Dir + "'");
  }

  std::vector<kern::Compilation::Unit> Units = Program.getUnits();
  if (CompileOnly && Units.size() > 1)
    return fail("-c writes one object file, but this program has " +
                llvm::Twine(Units.size()) + " modules");
  // An up-to-date root module had its main when it was compiled.
  if (!EmitLLVM && !CompileOnly && !DumpKIR && !Units.back().UpToDate &&
      !Root->Functions.count("main"))
    return fail("no 'main' function; use -c to compile without linking");

  std::unique_ptr<llvm::raw_fd_ostream> IRFile;
  if (EmitLLVM && !OutputFile.empty()) {
    std::error_code EC;
    IRFile = std::make_unique<llvm::raw_fd_ostream>(OutputFile, EC,
                                                    llvm::sys::fs::OF_Text);
    if (EC)
      return fail(OutputFile + ": " + EC.message());
  }

  // The back end: each module becomes one LLVM module and one object file,
  // independent of the others. That is what lets an unchanged module keep
  // its object file from the previous build, and what lets the modules be
  // compiled at the same time: the front end is finished, so the syntax
  // tree and the KIR are only read from here on, and every job has its own
  // LLVMContext and TargetMachine.
  struct Job {
    const kern::Compilation::Unit *Unit;
    std::string Name;
    kern::kir::Module KIR;
    /// Where the object file is written. For a cached module that is a
    /// name next to the final one: it is moved into place when complete,
    /// so that a build that is interrupted, or one running next to this
    /// one, never leaves half an object file under the final name.
    std::string Object;
    /// What --dump-kir or --emit-llvm print for the module.
    std::string Text;
    std::string Error;
    /// For --time-report.
    std::chrono::steady_clock::duration IRTime{}, OptTime{}, EmitTime{};
  };
  std::vector<Job> Jobs;
  Jobs.reserve(Units.size());
  std::vector<std::string> Temporaries;
  auto RemoveTemporaries = [&] {
    for (const std::string &Object : Temporaries)
      llvm::sys::fs::remove(Object);
  };
  bool WritesObjects = !DumpKIR && !EmitLLVM;
  // An optimized program is linked with ThinLTO (spec §15), so that a
  // function of one module can be inlined into another. -c makes one
  // object file and has nothing to link.
  bool ThinLTO = WritesObjects && !CompileOnly && OptLevel > 0 && !NoLTO;
  for (const kern::Compilation::Unit &Unit : Units) {
    const kern::ModuleDecl *Mod = Unit.Module;
    std::string Name = Mod->isRoot() ? "(root)" : Mod->getName();
    if (Verbose)
      llvm::errs() << (Unit.UpToDate ? "kernc: up to date  "
                                     : "kernc: compiling   ")
                   << Name << "\n";
    if (Unit.UpToDate)
      continue;

    // KIR spells out everything the language does implicitly; the back
    // end translates that. Every function body became KIR when it was
    // checked.
    Job J{&Unit, Name, Program.getKIR(*Mod), {}, {}, {}};
    if (WritesObjects) {
      // Where the object file goes: where the user said for -c, into the
      // cache if the module is cached, and otherwise to a temporary file
      // that is removed after linking.
      llvm::SmallString<128> Object;
      if (CompileOnly) {
        Object = OutputFile;
        if (Object.empty()) {
          Object = llvm::sys::path::filename(InputFile);
          llvm::sys::path::replace_extension(Object, "o");
        }
      } else if (!Unit.Object.empty()) {
        if (std::error_code EC = Program.createCacheDir()) {
          RemoveTemporaries();
          return fail("cannot create the build cache for '" + Unit.Object +
                      "': " + EC.message());
        }
        Object = Unit.Object + ".tmp" +
                 std::to_string(llvm::sys::Process::getProcessId());
      } else if (std::error_code EC = llvm::sys::fs::createTemporaryFile(
                     "kernc", "o", Object)) {
        RemoveTemporaries();
        return fail("cannot create a temporary file: " + EC.message());
      }
      if (!CompileOnly)
        Temporaries.push_back(std::string(Object));
      J.Object = std::string(Object);
    }
    Jobs.push_back(std::move(J));
  }

  std::mutex ProgramLock;
  auto Compile = [&](Job &J) {
    const kern::ModuleDecl *Mod = J.Unit->Module;
    if (VerifyKIR)
      kern::kir::verifyOrDie(J.KIR);
    if (DumpKIR) {
      llvm::raw_string_ostream OS(J.Text);
      if (Units.size() > 1)
        OS << "; module " << J.Name << "\n";
      J.KIR.print(OS);
      return;
    }

    auto Now = [] { return std::chrono::steady_clock::now(); };
    auto Start = Now();
    std::unique_ptr<llvm::TargetMachine> TM =
        kern::createHostTargetMachine(*Target, OptLevel, J.Error);
    if (!TM)
      return;
    llvm::LLVMContext LLVMCtx;
    std::unique_ptr<llvm::Module> M = kern::generateIR(
        J.KIR, LLVMCtx, Mod->isRoot() ? std::string(InputFile) : Mod->getName(),
        SM, *TM,
        kern::CodeGenOptions{/*StrictAliasing=*/OptLevel > 0 &&
                                 !NoStrictAliasing,
                             /*LifetimeMarkers=*/OptLevel > 0 && !PoisonEnded,
                             /*PoisonEnded=*/PoisonEnded,
                             /*DebugInfo=*/DebugInfo,
                             /*Optimized=*/OptLevel > 0, *Target});
    // The functions this module defines are in no other module's list.
    J.KIR.Functions.clear();
    {
      std::lock_guard<std::mutex> Lock(ProgramLock);
      Program.discardKIR(*Mod);
    }
    J.IRTime = Now() - Start;
    Start = Now();
    if (ThinLTO) {
      // The object file is made later, in thinLink, when the functions of
      // other modules can be imported.
      std::error_code EC;
      llvm::raw_fd_ostream Out(J.Object, EC, llvm::sys::fs::OF_None);
      if (EC) {
        J.Error = J.Object + ": " + EC.message();
        return;
      }
      kern::optimizeModule(*M, *TM, OptLevel, &Out);
      J.OptTime = Now() - Start;
      return;
    }
    kern::optimizeModule(*M, *TM, OptLevel);
    J.OptTime = Now() - Start;
    Start = Now();

    if (EmitLLVM) {
      llvm::raw_string_ostream OS(J.Text);
      M->print(OS, nullptr);
      return;
    }
    std::string Error;
    if (!kern::emitObjectFile(*M, *TM, J.Object, Error))
      J.Error = J.Object + ": " + Error;
    J.EmitTime = Now() - Start;
  };
  auto BackEndStart = std::chrono::steady_clock::now();
  {
    llvm::DefaultThreadPool Pool(llvm::hardware_concurrency(NumJobs));
    for (Job &J : Jobs)
      Pool.async([&Compile, &J] { Compile(J); });
    Pool.wait();
  }

  auto BackEndTime = std::chrono::steady_clock::now() - BackEndStart;
  auto LinkStart = std::chrono::steady_clock::now();
  std::chrono::steady_clock::duration ThinLinkTime{};
  // The stages of the back end run on several threads at once: their
  // times are added up over the modules, and the line after them is how
  // long the whole back end took on the clock.
  auto Report = [&](bool Linked) {
    if (!TimeReport)
      return;
    auto Line = [](const char *Name, std::chrono::steady_clock::duration D) {
      llvm::errs() << llvm::format(
          "  %-28s %8.1f ms\n", Name,
          std::chrono::duration<double, std::milli>(D).count());
    };
    std::chrono::steady_clock::duration IR{}, Opt{}, Emit{};
    for (const Job &J : Jobs) {
      IR += J.IRTime;
      Opt += J.OptTime;
      Emit += J.EmitTime;
    }
    const kern::Compilation::Times &T = Program.getTimes();
    llvm::errs() << "kernc: time report\n";
    Line("read and hash source", T.Read);
    Line("lex", T.Lex);
    Line("parse", T.Parse);
    Line("check", T.Check);
    Line("lower to KIR", T.Lower);
    Line("run code for constants", T.Evaluate);
    Line("interface hashes", T.Interface);
    Line("KIR to LLVM IR (all jobs)", IR);
    Line("optimize (all jobs)", Opt);
    // With ThinLTO the jobs write bitcode, and the object files are made
    // by ThinLTO, after importing.
    if (!ThinLTO)
      Line("emit object (all jobs)", Emit);
    Line("back end, on the clock", BackEndTime);
    if (Linked && ThinLTO)
      Line("ThinLTO, on the clock", ThinLinkTime);
    if (Linked)
      Line("link", std::chrono::steady_clock::now() - LinkStart -
                       ThinLinkTime);
#ifndef NDEBUG
    // Unoptimized code is slow unevenly: the lexer ran 40 times slower at
    // -O0 and the parser 7 times, so these numbers do not even show where a
    // release build spends its time.
    llvm::errs() << "  note: this kernc is a debug build; time a release "
                    "build instead\n";
#endif
  };
  // What the jobs made is put together in the order of the modules, so the
  // output does not depend on which job finished first.
  for (const Job &J : Jobs)
    if (!J.Error.empty()) {
      RemoveTemporaries();
      return fail(J.Error);
    }
  if (DumpKIR || EmitLLVM) {
    for (const Job &J : Jobs)
      (IRFile ? *IRFile : llvm::outs()) << J.Text;
    Report(false);
    return 0;
  }
  if (CompileOnly) {
    Report(false);
    return 0;
  }

  std::vector<std::string> Objects;
  size_t NextJob = 0;
  for (const kern::Compilation::Unit &Unit : Units) {
    if (Unit.UpToDate) {
      Objects.push_back(Unit.Object);
      continue;
    }
    const Job &J = Jobs[NextJob++];
    if (Unit.Object.empty()) {
      Objects.push_back(J.Object);
      continue;
    }
    if (std::error_code EC = llvm::sys::fs::rename(J.Object, Unit.Object)) {
      RemoveTemporaries();
      return fail(Unit.Object + ": " + EC.message());
    }
    // The stamp comes last: it is what makes the object file count.
    if (!Program.markBuilt(Unit.Module)) {
      RemoveTemporaries();
      return fail("cannot write to the build cache next to '" + Unit.Object +
                  "'");
    }
    Objects.push_back(Unit.Object);
  }

  if (ThinLTO) {
    auto ThinStart = std::chrono::steady_clock::now();
    std::vector<std::string> Native;
    std::string LTOCache = Program.ltoCacheDir();
    bool Ok = kern::thinLink(Objects, *Target, OptLevel, NumJobs, LTOCache,
                             Native, Error);
    for (std::string &Object : Native)
      Temporaries.push_back(Object);
    ThinLinkTime = std::chrono::steady_clock::now() - ThinStart;
    if (!Ok) {
      RemoveTemporaries();
      return fail("ThinLTO: " + Error);
    }
    Objects = std::move(Native);
  }
  llvm::StringRef Output =
      OutputFile.empty() ? llvm::StringRef("a.out") : OutputFile;
  int Result = linkExecutable(Objects, Output);
  if (Result == 0 && DebugInfo &&
      kern::targetTriple().isOSDarwin() &&
      llvm::any_of(Objects, [&](const std::string &Object) {
        return llvm::is_contained(Temporaries, Object);
      }))
    collectDebugInfo(Output);
  RemoveTemporaries();
  Report(true);
  return Result;
}
