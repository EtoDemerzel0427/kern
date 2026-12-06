// kernc: the command-line entry point of the Kern compiler.
//
// It currently stops after parsing. Semantic analysis and code generation
// will be driven from here once they exist.

#include "ast/ASTContext.h"
#include "ast/ASTDumper.h"
#include "basic/Diagnostic.h"
#include "lex/Lexer.h"
#include "parse/Parser.h"
#include "llvm/Config/llvm-config.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"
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

  if (DumpAST)
    kern::dumpAST(*TU, SM, llvm::outs());

  return Diags.hasErrors() ? 1 : 0;
}
