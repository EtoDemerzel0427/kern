#ifndef KERN_CODEGEN_CODEGEN_H
#define KERN_CODEGEN_CODEGEN_H

#include "llvm/ADT/StringRef.h"
#include <memory>
#include <string>

namespace llvm {
class LLVMContext;
class Module;
class TargetMachine;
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
/// With StrictAliasing every read and write of memory says which type it
/// accesses, so that LLVM can use the rule of spec §11: an object is only
/// accessed as its own type. Nothing is gained from that without
/// optimization.
std::unique_ptr<llvm::Module>
generateIR(const kir::Module &Mod, llvm::LLVMContext &Context,
           llvm::StringRef ModuleName, const llvm::TargetMachine &TM,
           bool StrictAliasing);

//===--- Backend.cpp: everything after the IR exists ------------------------===//

/// Creates the description of the machine this compiler runs on. Returns
/// null and fills Error if LLVM has no backend for it.
std::unique_ptr<llvm::TargetMachine> createHostTargetMachine(unsigned OptLevel,
                                                            std::string &Error);

/// Runs LLVM's standard optimization pipeline for -O1 to -O3.
void optimizeModule(llvm::Module &M, llvm::TargetMachine &TM,
                    unsigned OptLevel);

/// Writes M as a native object file. Returns false and fills Error on
/// failure.
bool emitObjectFile(llvm::Module &M, llvm::TargetMachine &TM,
                    llvm::StringRef Path, std::string &Error);

} // namespace kern

#endif
