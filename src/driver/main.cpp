// kernc：Kern 编译器的命令行入口。
//
// 目前只读入源文件，确认 LLVM 链接正常。词法分析器接上之后，
// 这里会依次调用词法分析、解析、语义分析和代码生成。

#include "llvm/Config/llvm-config.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Host.h"

namespace {

llvm::cl::opt<std::string> InputFile(llvm::cl::Positional,
                                     llvm::cl::desc("<input.kn>"),
                                     llvm::cl::Required);

void printVersion(llvm::raw_ostream &OS) {
  OS << "kernc " KERN_VERSION " (LLVM " LLVM_VERSION_STRING ")\n";
  OS << "default target: " << llvm::sys::getDefaultTargetTriple() << "\n";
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

  llvm::WithColor::note(llvm::errs(), "kernc")
      << "read " << (*BufferOrErr)->getBufferSize()
      << " bytes; lexer not implemented yet\n";
  return 0;
}
