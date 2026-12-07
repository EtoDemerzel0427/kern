#ifndef KERN_CODEGEN_CODEGEN_H
#define KERN_CODEGEN_CODEGEN_H

#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/StringRef.h"
#include <memory>
#include <string>

namespace llvm {
class LLVMContext;
class Module;
class TargetMachine;
} // namespace llvm

namespace kern {

class FunctionDecl;
class ModuleDecl;

/// Translates a fully checked module into LLVM IR: one Kern module becomes
/// one LLVM module, and later one object file.
///
/// The tree must have passed semantic analysis without errors. Code
/// generation does not diagnose anything: every question about the language
/// (which conversion applies, which function a name refers to) is already
/// answered in the tree.
///
/// Besides the functions of the module, the result has the functions made
/// from templates that the module uses (spec §8.1). Semantic analysis has
/// checked their bodies; one that it missed is a bug in the compiler and
/// stops it.
std::unique_ptr<llvm::Module>
generateIR(const ModuleDecl &Mod, llvm::LLVMContext &Context,
           llvm::StringRef ModuleName, const llvm::TargetMachine &TM);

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
