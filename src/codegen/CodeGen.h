#ifndef KERN_CODEGEN_CODEGEN_H
#define KERN_CODEGEN_CODEGEN_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include <memory>
#include <string>
#include <vector>

namespace llvm {
class LLVMContext;
class Module;
class SourceMgr;
class TargetMachine;
class Triple;
class raw_ostream;
} // namespace llvm

namespace kern {

namespace kir {
struct Module;
}

/// Translates the KIR of a module into LLVM IR: one Kern module becomes one
/// LLVM module, and later one object file.
///
/// Nothing about the language is decided here. KIR says what the program
/// does; this file says how the target does it: which LLVM type holds a
/// bool in memory, how a division that must stop the program on a zero
/// divisor is built from one that is undefined for it, which attributes a
/// call needs.
///
/// What the generated IR tells LLVM beyond what the program does.
struct CodeGenOptions {
  /// Every read and write of memory says which type it accesses, so that
  /// LLVM can use the rule of spec §11: an object is only accessed as its
  /// own type. Nothing is gained from that without optimization.
  bool StrictAliasing = false;
  /// llvm.lifetime.start at each KIR slot and llvm.lifetime.end at each
  /// end, so that objects whose lifetimes do not overlap can share stack
  /// space. Nothing is gained from that without optimization.
  bool LifetimeMarkers = false;
  /// For testing the compiler: an end fills the storage with 0xAA instead
  /// of telling LLVM it is dead, so a read after the end gives garbage
  /// that shows up in the output, where with LifetimeMarkers it would be
  /// undefined behavior that may go unnoticed.
  bool PoisonEnded = false;
  /// What a debugger wants to know goes along with the code (DebugInfo.h).
  /// The KIR has to have been made for it (Lowerer::keepDebugInfo).
  /// Optimized code is the same without it.
  bool DebugInfo = false;
  bool Optimized = false;
};

std::unique_ptr<llvm::Module>
generateIR(const kir::Module &Mod, llvm::LLVMContext &Context,
           llvm::StringRef ModuleName, const llvm::SourceMgr &SM,
           const llvm::TargetMachine &TM, const CodeGenOptions &Opts);

//===--- Backend.cpp: everything after the IR exists ------------------------===//

/// The processor code is made for, and the one it is tuned for (empty:
/// the same).
struct TargetCPU {
  llvm::StringRef CPU;
  llvm::StringRef Tune;
};

/// clang's defaults for the target: without them LLVM assumes a generic
/// processor, keeps branches that clang turns into conditional selects,
/// and schedules for no machine in particular.
TargetCPU defaultTargetCPU(const llvm::Triple &TT);

/// Creates the description of the machine this compiler runs on. Returns
/// null and fills Error if LLVM has no backend for it.
std::unique_ptr<llvm::TargetMachine> createHostTargetMachine(unsigned OptLevel,
                                                            std::string &Error);

/// Runs LLVM's standard optimization pipeline for -O1 to -O3. With
/// Bitcode, M is for ThinLTO: it gets the pipeline that comes before the
/// program is linked, and is written to Bitcode with the summary that
/// thinLink reads (what it defines, what it calls); the rest of the
/// optimization happens in thinLink, with the functions of other modules
/// that it imports.
void optimizeModule(llvm::Module &M, llvm::TargetMachine &TM,
                    unsigned OptLevel, llvm::raw_ostream *Bitcode = nullptr);

/// Joins the modules of a program, each a bitcode file from
/// optimizeModule, with ThinLTO (spec §15): every module imports the
/// functions of the others that are worth inlining into it, is optimized
/// again and becomes a native object file, the modules several at a time.
/// Objects gets the object files, temporary files the caller removes.
/// CacheDir, if not empty, keeps each module's result between builds:
/// it is used again while the module and what it imported are unchanged.
bool thinLink(llvm::ArrayRef<std::string> Bitcode, unsigned OptLevel,
              unsigned Jobs, llvm::StringRef CacheDir,
              std::vector<std::string> &Objects, std::string &Error);

/// Writes M as a native object file. Returns false and fills Error on
/// failure.
bool emitObjectFile(llvm::Module &M, llvm::TargetMachine &TM,
                    llvm::StringRef Path, std::string &Error);

} // namespace kern

#endif
