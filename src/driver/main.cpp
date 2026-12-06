// kernc: the command-line entry point of the Kern compiler.
//
// The pipeline, each stage feeding the next:
//
//   source text --Lexer--> tokens --Parser--> syntax tree --Sema--> typed
//   tree --CodeGen--> LLVM IR --LLVM--> object file --system linker-->
//   executable
//
// A --dump-* or --emit-* option stops the pipeline early and prints what
// that stage produced.

#include "ast/ASTContext.h"
#include "ast/ASTDumper.h"
#include "ast/Decl.h"
#include "basic/Diagnostic.h"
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
                                     llvm::cl::desc("<input.kn>"),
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
int linkExecutable(llvm::StringRef Object, llvm::StringRef Output) {
  llvm::ErrorOr<std::string> CC = llvm::sys::findProgramByName("cc");
  if (!CC)
    return fail("cannot find 'cc' to link the program; use -c to stop at "
                "the object file");
  llvm::StringRef Args[] = {*CC, Object, "-o", Output};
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

  auto BufferOrErr = llvm::MemoryBuffer::getFile(InputFile);
  if (!BufferOrErr) {
    llvm::WithColor::error(llvm::errs(), "kernc")
        << InputFile << ": " << BufferOrErr.getError().message() << "\n";
    return 1;
  }

  // SourceMgr owns the source buffer. Every SMLoc from here on is a pointer
  // into that memory.
  llvm::SourceMgr SM;
  unsigned BufferID =
      SM.AddNewSourceBuffer(std::move(*BufferOrErr), llvm::SMLoc());
  kern::DiagnosticEngine Diags(SM, llvm::errs());

  kern::Lexer Lex(*SM.getMemoryBuffer(BufferID), Diags);
  std::vector<kern::Token> Tokens = Lex.lexAll();

  if (DumpTokens) {
    dumpTokens(Tokens, SM, BufferID);
    return Diags.hasErrors() ? 1 : 0;
  }

  // The parser runs even after lexical errors: the lexer still produced a
  // usable token array, and more errors per run is better.
  kern::ASTContext Ctx;
  kern::Parser P(Tokens, Ctx, Diags);
  kern::TranslationUnit *TU = P.parseTranslationUnit();

  if (DumpAST) {
    kern::dumpAST(*TU, SM, llvm::outs());
    return Diags.hasErrors() ? 1 : 0;
  }

  // Sema runs after syntax errors too. The parser drops what it could not
  // parse, so the tree is always well-formed, and the type errors in the
  // rest of the file are worth reporting in the same run.
  kern::Sema S(Ctx, Diags);
  S.checkTranslationUnit(*TU);

  if (DumpTypedAST)
    kern::dumpAST(*TU, SM, llvm::outs());

  // Code generation assumes a correct program. This is the line no error
  // may cross.
  if (Diags.hasErrors())
    return 1;
  if (DumpTypedAST)
    return 0;

  if (OptLevel > 3)
    return fail("-O takes a level from 0 to 3");
  std::string Error;
  std::unique_ptr<llvm::TargetMachine> TM =
      kern::createHostTargetMachine(OptLevel, Error);
  if (!TM)
    return fail(Error);

  llvm::LLVMContext LLVMCtx;
  std::unique_ptr<llvm::Module> M =
      kern::generateIR(*TU, LLVMCtx, InputFile, *TM);
  kern::optimizeModule(*M, *TM, OptLevel);

  if (EmitLLVM) {
    if (OutputFile.empty()) {
      M->print(llvm::outs(), nullptr);
      return 0;
    }
    std::error_code EC;
    llvm::raw_fd_ostream Out(OutputFile, EC, llvm::sys::fs::OF_Text);
    if (EC)
      return fail(OutputFile + ": " + EC.message());
    M->print(Out, nullptr);
    return 0;
  }

  if (CompileOnly) {
    llvm::SmallString<128> Object(OutputFile);
    if (Object.empty()) {
      Object = llvm::sys::path::filename(InputFile);
      llvm::sys::path::replace_extension(Object, "o");
    }
    if (!kern::emitObjectFile(*M, *TM, Object, Error))
      return fail(Object + ": " + Error);
    return 0;
  }

  bool HasMain = false;
  for (const kern::Decl *D : TU->getDecls())
    HasMain |= D->getName() == "main";
  if (!HasMain)
    return fail("no 'main' function; use -c to compile without linking");

  // The object file is only an intermediate step here, so it goes to a
  // temporary file that is removed afterwards.
  llvm::SmallString<128> Object;
  if (std::error_code EC =
          llvm::sys::fs::createTemporaryFile("kernc", "o", Object))
    return fail("cannot create a temporary file: " + EC.message());
  int Result = 1;
  if (!kern::emitObjectFile(*M, *TM, Object, Error))
    fail(Object + ": " + Error);
  else
    Result = linkExecutable(Object, OutputFile.empty() ? llvm::StringRef("a.out")
                                                       : llvm::StringRef(OutputFile));
  llvm::sys::fs::remove(Object);
  return Result;
}
