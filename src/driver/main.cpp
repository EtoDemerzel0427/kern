// kernc: the command-line entry point of the Kern compiler.
//
// The pipeline, each stage feeding the next:
//
//   source text --Lexer--> tokens --Parser--> syntax tree --Sema--> typed
//   tree --CodeGen--> LLVM IR --LLVM--> object file --system linker-->
//   executable
//
// A program is made of modules, one per directory. The front end runs on a
// module after the modules it imports; the back end runs on each module
// separately, and the linker joins the object files.
//
// A --dump-* or --emit-* option stops the pipeline early and prints what
// that stage produced.

#include "ast/ASTContext.h"
#include "ast/ASTDumper.h"
#include "ast/Decl.h"
#include "basic/Diagnostic.h"
#include "Compilation.h"
#include "codegen/CodeGen.h"
#include "lex/Lexer.h"
#include "parse/Parser.h"
#include "sema/Sema.h"
#include "llvm/Config/llvm-config.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"

namespace {

llvm::cl::opt<std::string> InputFile(llvm::cl::Positional,
                                     llvm::cl::desc("<input.kn or package directory>"),
                                     llvm::cl::Required);

llvm::cl::opt<bool>
    DumpTokens("dump-tokens",
               llvm::cl::desc("Print the token stream and stop"));

llvm::cl::opt<bool> DumpAST("dump-ast",
                           llvm::cl::desc("Print the syntax tree and stop"));

llvm::cl::opt<bool> DumpTypedAST(
    "dump-typed-ast",
    llvm::cl::desc("Print the syntax tree after semantic analysis and stop"));

llvm::cl::opt<bool> EmitLLVM("emit-llvm",
                            llvm::cl::desc("Print LLVM IR and stop"));

llvm::cl::opt<bool>
    CompileOnly("c", llvm::cl::desc("Write an object file; do not link"));

llvm::cl::opt<std::string> OutputFile("o", llvm::cl::desc("Output file"),
                                      llvm::cl::value_desc("file"));

llvm::cl::opt<unsigned> OptLevel("O", llvm::cl::Prefix,
                                 llvm::cl::desc("Optimization level, 0 to 3"),
                                 llvm::cl::init(0));

void printVersion(llvm::raw_ostream &OS) {
  OS << "kernc " KERN_VERSION " (LLVM " LLVM_VERSION_STRING ")\n";
  OS << "default target: " << llvm::sys::getDefaultTargetTriple() << "\n";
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
    return fail("cannot find 'cc' to link the program; use -c to stop at "
                "the object file");
  llvm::SmallVector<llvm::StringRef, 8> Args = {*CC};
  Args.append(Objects.begin(), Objects.end());
  Args.push_back("-o");
  Args.push_back(Output);
  std::string Error;
  int Status = llvm::sys::ExecuteAndWait(*CC, Args, std::nullopt, {}, 0, 0,
                                         &Error);
  if (Status != 0)
    return fail("linking failed" + (Error.empty() ? "" : ": " + Error));
  return 0;
}

} // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM X(argc, argv);
  llvm::cl::SetVersionPrinter(printVersion);
  llvm::cl::ParseCommandLineOptions(argc, argv, "Kern compiler\n");

  llvm::SourceMgr SM;
  kern::DiagnosticEngine Diags(SM, llvm::errs());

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
  kern::ModuleDecl *Root =
      Program.loadProgram(InputFile, /*ParseOnlyRoot=*/DumpAST);
  if (!Root)
    return 1;

  if (DumpAST || DumpTypedAST)
    for (const kern::TranslationUnit *TU : Root->getFiles())
      kern::dumpAST(*TU, SM, llvm::outs());

  // Code generation assumes a correct program. This is the line no error
  // may cross.
  if (Diags.hasErrors())
    return 1;
  if (DumpAST || DumpTypedAST)
    return 0;

  if (OptLevel > 3)
    return fail("-O takes a level from 0 to 3");
  std::string Error;
  std::unique_ptr<llvm::TargetMachine> TM =
      kern::createHostTargetMachine(OptLevel, Error);
  if (!TM)
    return fail(Error);

  llvm::ArrayRef<kern::ModuleDecl *> Modules = Program.getModules();
  if (CompileOnly && Modules.size() > 1)
    return fail("-c writes one object file, but this program has " +
                llvm::Twine(Modules.size()) + " modules");
  if (!EmitLLVM && !CompileOnly && !Root->Functions.count("main"))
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
  // independent of the others. That is what will let an unchanged module
  // keep its object file from the previous build.
  std::vector<std::string> Objects;
  auto RemoveObjects = [&] {
    if (!CompileOnly)
      for (const std::string &Object : Objects)
        llvm::sys::fs::remove(Object);
  };
  for (const kern::ModuleDecl *Mod : Modules) {
    llvm::LLVMContext LLVMCtx;
    std::unique_ptr<llvm::Module> M = kern::generateIR(
        *Mod, LLVMCtx, Mod->isRoot() ? std::string(InputFile) : Mod->getName(),
        *TM);
    kern::optimizeModule(*M, *TM, OptLevel);

    if (EmitLLVM) {
      M->print(IRFile ? *IRFile : llvm::outs(), nullptr);
      continue;
    }

    llvm::SmallString<128> Object;
    if (CompileOnly) {
      Object = OutputFile;
      if (Object.empty()) {
        Object = llvm::sys::path::filename(InputFile);
        llvm::sys::path::replace_extension(Object, "o");
      }
    } else if (std::error_code EC =
                   llvm::sys::fs::createTemporaryFile("kernc", "o", Object)) {
      // The object files are only an intermediate step when linking, so
      // they go to temporary files that are removed afterwards.
      RemoveObjects();
      return fail("cannot create a temporary file: " + EC.message());
    }
    Objects.push_back(std::string(Object));
    if (!kern::emitObjectFile(*M, *TM, Object, Error)) {
      RemoveObjects();
      return fail(Object + ": " + Error);
    }
  }
  if (EmitLLVM || CompileOnly)
    return 0;

  int Result = linkExecutable(
      Objects, OutputFile.empty() ? llvm::StringRef("a.out")
                                  : llvm::StringRef(OutputFile));
  RemoveObjects();
  return Result;
}
