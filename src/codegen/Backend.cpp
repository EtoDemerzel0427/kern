#include "codegen/CodeGen.h"

#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"
#include <mutex>

using namespace kern;

kern::TargetCPU kern::defaultTargetCPU(const llvm::Triple &TT) {
  // The processors clang 23 picks when given no -march or -mtune, so that
  // the same code is as fast as clang makes it. The CPU is the oldest one
  // the platform runs on, so the program runs on every machine of it; the
  // tuning is for current ones. "generic" tunes for the CPU itself.
  if (TT.isOSDarwin() && TT.isAArch64())
    return {"apple-m1", "apple-m5"};
  if (TT.isOSDarwin() && TT.getArch() == llvm::Triple::x86_64)
    return {"penryn", "generic"};
  if (TT.getArch() == llvm::Triple::x86_64)
    return {"x86-64", "generic"};
  return {"generic", ""};
}

std::unique_ptr<llvm::TargetMachine>
kern::createHostTargetMachine(unsigned OptLevel, std::string &Error) {
  // Only the backend for the host is linked in; cross-compilation would
  // initialize all targets here instead. Once: every job of a parallel
  // build creates its own TargetMachine.
  static std::once_flag Initialized;
  std::call_once(Initialized, [] {
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
  });

  llvm::Triple TT(llvm::sys::getDefaultTargetTriple());
  const llvm::Target *T = llvm::TargetRegistry::lookupTarget(TT, Error);
  if (!T)
    return nullptr;

  llvm::CodeGenOptLevel Level =
      OptLevel == 0   ? llvm::CodeGenOptLevel::None
      : OptLevel == 1 ? llvm::CodeGenOptLevel::Less
      : OptLevel == 2 ? llvm::CodeGenOptLevel::Default
                      : llvm::CodeGenOptLevel::Aggressive;

  // Position-independent code, which is what linkers expect by default on
  // both macOS and current Linux distributions.
  return std::unique_ptr<llvm::TargetMachine>(T->createTargetMachine(
      TT, defaultTargetCPU(TT).CPU, "", llvm::TargetOptions(), llvm::Reloc::PIC_, std::nullopt,
      Level));
}

void kern::optimizeModule(llvm::Module &M, llvm::TargetMachine &TM,
                          unsigned OptLevel) {
  if (OptLevel == 0)
    return;

  // The analysis managers cache results per function, loop, call-graph
  // component and module; the PassBuilder wires them together.
  llvm::PassBuilder PB(&TM);
  llvm::LoopAnalysisManager LAM;
  llvm::FunctionAnalysisManager FAM;
  llvm::CGSCCAnalysisManager CGAM;
  llvm::ModuleAnalysisManager MAM;
  PB.registerModuleAnalyses(MAM);
  PB.registerCGSCCAnalyses(CGAM);
  PB.registerFunctionAnalyses(FAM);
  PB.registerLoopAnalyses(LAM);
  PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);

  llvm::OptimizationLevel Level = OptLevel == 1   ? llvm::OptimizationLevel::O1
                                  : OptLevel == 2 ? llvm::OptimizationLevel::O2
                                                  : llvm::OptimizationLevel::O3;
  PB.buildPerModuleDefaultPipeline(Level).run(M, MAM);
}

bool kern::emitObjectFile(llvm::Module &M, llvm::TargetMachine &TM,
                          llvm::StringRef Path, std::string &Error) {
  std::error_code EC;
  llvm::raw_fd_ostream Out(Path, EC, llvm::sys::fs::OF_None);
  if (EC) {
    Error = EC.message();
    return false;
  }

  // Instruction selection and everything after it still run on LLVM's
  // legacy pass manager.
  llvm::legacy::PassManager PM;
  if (TM.addPassesToEmitFile(PM, Out, nullptr,
                             llvm::CodeGenFileType::ObjectFile)) {
    Error = "this target cannot emit object files";
    return false;
  }
  PM.run(M);
  Out.flush();
  return true;
}
