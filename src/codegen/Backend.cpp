#include "codegen/CodeGen.h"

#include "llvm/ADT/StringSet.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/LTO/LTO.h"
#include "llvm/Support/CachePruning.h"
#include "llvm/Support/Caching.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Threading.h"
#include "llvm/Transforms/IPO/ThinLTOBitcodeWriter.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/SubtargetFeature.h"
#include "llvm/TargetParser/Triple.h"
#include <mutex>

using namespace kern;

kern::TargetCPU kern::defaultTargetCPU(const llvm::Triple &TT) {
  // The processors clang 23 picks when given no -march or -mtune, so that
  // the same code is as fast as clang makes it. The CPU is the oldest one
  // the platform runs on, so the program runs on every machine of it; the
  // tuning is for current ones. "generic" tunes for the CPU itself.
  if (TT.isOSDarwin() && TT.isAArch64())
    return {"apple-m1", "apple-m5", ""};
  if (TT.isOSDarwin() && TT.getArch() == llvm::Triple::x86_64)
    return {"penryn", "generic", ""};
  if (TT.getArch() == llvm::Triple::x86_64)
    return {"x86-64", "generic", ""};
  return {"generic", "", ""};
}

/// Only the backend for the host is linked in; cross-compilation would
/// initialize all targets here instead.
static const llvm::Target *findHostTarget(const llvm::Triple &TT,
                                          std::string &Error) {
  // Once: every job of a parallel build creates its own TargetMachine.
  static std::once_flag Initialized;
  std::call_once(Initialized, [] {
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    // For the inline assembly of CodeGen::emitCpuCounter.
    llvm::InitializeNativeTargetAsmParser();
  });
  return llvm::TargetRegistry::lookupTarget(TT, Error);
}

std::optional<kern::TargetCPU> kern::findTargetCPU(llvm::StringRef Name,
                                                   std::string &Error) {
  llvm::Triple TT(llvm::sys::getDefaultTargetTriple());
  if (Name.empty())
    return defaultTargetCPU(TT);
  if (Name == "native") {
    // The name alone is not enough: a virtual machine can hide a part of
    // what its processor has.
    llvm::SubtargetFeatures Features;
    for (const auto &[Feature, Has] : llvm::sys::getHostCPUFeatures())
      Features.AddFeature(Feature, Has);
    return TargetCPU{llvm::sys::getHostCPUName().str(), "",
                     Features.getString()};
  }
  const llvm::Target *T = findHostTarget(TT, Error);
  if (!T)
    return std::nullopt;
  std::unique_ptr<llvm::MCSubtargetInfo> Info(
      T->createMCSubtargetInfo(TT, "", ""));
  if (!Info->isCPUStringValid(Name)) {
    Error = ("there is no processor '" + Name + "' for " + TT.str() +
             "; -mcpu takes 'native' or a name that clang knows ('clang "
             "--print-supported-cpus' lists them)")
                .str();
    return std::nullopt;
  }
  return TargetCPU{Name.str(), "", ""};
}

std::unique_ptr<llvm::TargetMachine>
kern::createHostTargetMachine(const TargetCPU &Target, unsigned OptLevel,
                              std::string &Error) {
  llvm::Triple TT(llvm::sys::getDefaultTargetTriple());
  const llvm::Target *T = findHostTarget(TT, Error);
  if (!T)
    return nullptr;

  llvm::CodeGenOptLevel Level =
      OptLevel == 0   ? llvm::CodeGenOptLevel::None
      : OptLevel == 1 ? llvm::CodeGenOptLevel::Less
      : OptLevel == 2 ? llvm::CodeGenOptLevel::Default
                      : llvm::CodeGenOptLevel::Aggressive;

  // On ELF each function and global goes in a section of its own, so that
  // the linker's --gc-sections can drop the ones nothing uses (§15);
  // Mach-O's -dead_strip works per symbol without this.
  llvm::TargetOptions Options;
  Options.FunctionSections = TT.isOSBinFormatELF();
  Options.DataSections = TT.isOSBinFormatELF();

  // Position-independent code, which is what linkers expect by default on
  // both macOS and current Linux distributions.
  return std::unique_ptr<llvm::TargetMachine>(
      T->createTargetMachine(TT, Target.CPU, Target.Features, Options,
                             llvm::Reloc::PIC_, std::nullopt, Level));
}

unsigned kern::vectorBytes(llvm::TargetMachine &TM) {
  // LLVM answers for a function, whose attributes can change the answer.
  llvm::LLVMContext Context;
  llvm::Module M("", Context);
  M.setTargetTriple(TM.getTargetTriple());
  M.setDataLayout(TM.createDataLayout());
  auto *F = llvm::Function::Create(
      llvm::FunctionType::get(llvm::Type::getVoidTy(Context), false),
      llvm::Function::ExternalLinkage, "", M);
  llvm::TypeSize Bits = TM.getTargetTransformInfo(*F).getRegisterBitWidth(
      llvm::TargetTransformInfo::RGK_FixedWidthVector);
  return std::max<unsigned>(Bits.getFixedValue() / 8, 16);
}

void kern::optimizeModule(llvm::Module &M, llvm::TargetMachine &TM,
                          unsigned OptLevel, llvm::raw_ostream *Bitcode) {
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
  if (!Bitcode) {
    PB.buildPerModuleDefaultPipeline(Level).run(M, MAM);
    return;
  }
  // What clang does for -flto=thin: the pipeline before linking leaves
  // out what is better done once functions from other modules are in
  // (most inlining, unrolling, vectorizing), and the writer adds the
  // summary.
  llvm::ModulePassManager MPM = PB.buildThinLTOPreLinkDefaultPipeline(Level);
  MPM.addPass(llvm::ThinLTOBitcodeWriterPass(*Bitcode, nullptr));
  MPM.run(M, MAM);
}

bool kern::thinLink(llvm::ArrayRef<std::string> Bitcode,
                    const TargetCPU &Target, unsigned OptLevel, unsigned Jobs,
                    llvm::StringRef CacheDir,
                    std::vector<std::string> &Objects, std::string &Error) {
  llvm::Triple TT(llvm::sys::getDefaultTargetTriple());
  llvm::lto::Config Conf;
  Conf.CPU = Target.CPU;
  Conf.MAttrs = llvm::SubtargetFeatures(Target.Features).getFeatures();
  Conf.DefaultTriple = TT.str();
  Conf.RelocModel = llvm::Reloc::PIC_;
  Conf.OptLevel = OptLevel;
  Conf.CGOptLevel = OptLevel == 1   ? llvm::CodeGenOptLevel::Less
                    : OptLevel == 2 ? llvm::CodeGenOptLevel::Default
                                    : llvm::CodeGenOptLevel::Aggressive;
  llvm::lto::LTO LTO(std::move(Conf),
                     llvm::lto::createInProcessThinBackend(
                         llvm::hardware_concurrency(Jobs)));

  // What the linker would tell LTO about each symbol. The whole program is
  // here except the C library, so the first definition of a name is the
  // one kept (a template instantiation is in every module that uses it),
  // and nothing is replaced at run time. Kern's own names, which start
  // with _K (spec §15), are seen by nothing outside, and LTO may make
  // them internal and drop the ones no longer called; main and extern "C"
  // functions may be called from C.
  std::vector<std::unique_ptr<llvm::MemoryBuffer>> Buffers;
  llvm::StringSet<> Defined;
  for (const std::string &Path : Bitcode) {
    llvm::ErrorOr<std::unique_ptr<llvm::MemoryBuffer>> Buffer =
        llvm::MemoryBuffer::getFile(Path);
    if (!Buffer) {
      Error = Path + ": " + Buffer.getError().message();
      return false;
    }
    llvm::Expected<std::unique_ptr<llvm::lto::InputFile>> Input =
        llvm::lto::InputFile::create((*Buffer)->getMemBufferRef());
    if (!Input) {
      Error = Path + ": " + llvm::toString(Input.takeError());
      return false;
    }
    std::vector<llvm::lto::SymbolResolution> Resolutions;
    for (const llvm::lto::InputFile::Symbol &Sym : (*Input)->symbols()) {
      llvm::lto::SymbolResolution R;
      if (!Sym.isUndefined()) {
        R.Prevailing = Defined.insert(Sym.getName()).second;
        R.FinalDefinitionInLinkageUnit = true;
      }
      R.VisibleToRegularObj = !Sym.getIRName().starts_with("_K");
      Resolutions.push_back(R);
    }
    if (llvm::Error E = LTO.add(std::move(*Input), Resolutions)) {
      Error = Path + ": " + llvm::toString(std::move(E));
      return false;
    }
    Buffers.push_back(std::move(*Buffer));
  }

  // Each module's object file, by task; a task with no module has none.
  std::vector<std::string> Files(LTO.getMaxTasks());
  std::mutex FilesLock;
  auto NewFile = [&](unsigned Task) -> llvm::Expected<int> {
    llvm::SmallString<128> Path;
    int FD = -1;
    if (std::error_code EC =
            llvm::sys::fs::createTemporaryFile("kernc-lto", "o", FD, Path))
      return llvm::errorCodeToError(EC);
    std::lock_guard<std::mutex> Lock(FilesLock);
    Files[Task] = std::string(Path);
    return FD;
  };
  llvm::AddStreamFn AddStream =
      [&](unsigned Task, const llvm::Twine &)
      -> llvm::Expected<std::unique_ptr<llvm::CachedFileStream>> {
    llvm::Expected<int> FD = NewFile(Task);
    if (!FD)
      return FD.takeError();
    return std::make_unique<llvm::CachedFileStream>(
        std::make_unique<llvm::raw_fd_ostream>(*FD, /*shouldClose=*/true));
  };
  llvm::FileCache Cache;
  if (!CacheDir.empty()) {
    // A module found in the cache comes as a buffer, written out here.
    llvm::Expected<llvm::FileCache> Local = llvm::localCache(
        "ThinLTO", "kernc-lto", CacheDir,
        [&](unsigned Task, const llvm::Twine &,
            std::unique_ptr<llvm::MemoryBuffer> Object) {
          llvm::Expected<int> FD = NewFile(Task);
          if (!FD) {
            llvm::consumeError(FD.takeError());
            return;
          }
          llvm::raw_fd_ostream Out(*FD, /*shouldClose=*/true);
          Out << Object->getBuffer();
        });
    if (!Local) {
      Error = llvm::toString(Local.takeError());
      return false;
    }
    Cache = std::move(*Local);
  }
  llvm::Error E = LTO.run(AddStream, Cache);
  for (std::string &File : Files)
    if (!File.empty())
      Objects.push_back(std::move(File));
  if (E) {
    Error = llvm::toString(std::move(E));
    return false;
  }
  // Keeps the cache from growing without end; a failure to prune is no
  // reason to fail the build.
  if (!CacheDir.empty())
    if (llvm::Expected<bool> Pruned =
            llvm::pruneCache(CacheDir, llvm::CachePruningPolicy());
        !Pruned)
      llvm::consumeError(Pruned.takeError());
  return true;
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
