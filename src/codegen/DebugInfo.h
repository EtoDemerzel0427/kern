#ifndef KERN_CODEGEN_DEBUGINFO_H
#define KERN_CODEGEN_DEBUGINFO_H

#include "ast/Type.h"
#include "kir/KIR.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/IR/DIBuilder.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/TrackingMDRef.h"
#include <vector>

namespace llvm {
class SourceMgr;
} // namespace llvm

namespace kern {

/// Writes down for a debugger what the code of one module was made from
/// (kernc -g): the line of each instruction, the functions, the variables
/// with their scopes, and the types. LLVM turns it into DWARF.
///
/// To a debugger a Kern program is a C++20 program: Kern's types, scopes
/// and object layouts are those of C++, and so lldb and gdb can show an
/// object, call a member function and evaluate an expression without
/// knowing Kern. Two things are said in their words rather than Kern's:
///
/// - Functions get the name of the Itanium C++ ABI (getDebugName) as their
///   linkage name. The symbol in the object file is Kern's, which no
///   debugger can read; "geom::area(int32_t)" in a backtrace and
///   "breakpoint set -n geom::area" come from this name.
/// - int32_t is a typedef of the int of C++, as in <cstdint>.
class DebugInfoWriter {
public:
  DebugInfoWriter(llvm::Module &M, const llvm::SourceMgr &SM,
                  const kir::Module &Mod, bool Optimized);

  /// Fn is made from F; what follows is about this function.
  void startFunction(const kir::Function &F, llvm::Function *Fn);
  /// Where instruction number Inst belongs. An instruction that brings in
  /// a parameter has no place, so that a breakpoint on the function comes
  /// after it; a call always has one, as LLVM demands.
  llvm::DebugLoc locationOf(uint32_t Inst);
  /// From here on variable V, whose object (for a reference, the object it
  /// refers to) is at Addr, exists.
  void declare(const kir::DebugInfo::Variable &V, llvm::Value *Addr,
               llvm::IRBuilder<> &B);
  /// Static local variable V of the current function is G.
  void declareStatic(const kir::DebugInfo::Variable &V,
                     llvm::GlobalVariable *G);

  /// A variable or constant outside every function is G. Null if the
  /// program has no object for it: then the value of a number is noted.
  void declareGlobal(const VarDecl *V, llvm::GlobalVariable *G);

  void finish();

private:
  //===--- Places ---------------------------------------------------------===//

  /// A source file, with where its lines start. (SourceMgr can count lines
  /// too, but not from several threads at once.)
  struct File {
    const char *Start;
    std::vector<uint32_t> Lines;
    llvm::DIFile *DI;
  };
  struct Position {
    llvm::DIFile *File = nullptr;
    unsigned Line = 0, Column = 0;
  };
  Position positionOf(llvm::SMLoc Loc);
  /// Where a type, a member or a variable outside every function is
  /// declared, if that is in this module. One of another module can move in
  /// its file without this module being compiled again; its own module
  /// says where it is.
  Position placeOf(const Decl *D);
  /// Scope number S of the current function.
  llvm::DIScope *scopeOf(uint32_t S);
  /// The scope and line of Loc in scope S. The code of a default member
  /// value can be in another file than the function that runs it.
  llvm::DILocation *locate(llvm::SMLoc Loc, uint32_t S);

  //===--- Types ----------------------------------------------------------===//

  /// Null for void.
  llvm::DIType *typeOf(QualType T);
  llvm::DIType *makeType(QualType T);
  llvm::DIType *makeRecord(const RecordDecl *R);
  /// Says what is in class T (or the class of the elements of array T), if
  /// that has not been said. A class made from a template that this module
  /// only has pointers to is left as a name: whether it has been made
  /// depends on what else is compiled this time, and the object file may
  /// not.
  void describe(QualType T);
  llvm::DIType *makeEnum(const EnumDecl *E);
  llvm::DIType *pointerTo(QualType T);
  /// The names around a declaration: its class or its module.
  llvm::DIScope *contextOf(const RecordDecl *Parent, const ModuleDecl *M);
  llvm::DISubroutineType *signatureOf(const FunctionDecl *F);
  /// The declaration of a member function in its class.
  llvm::DISubprogram *declarationOf(const FunctionDecl *F,
                                    llvm::DIScope *Class);

  llvm::Module &M;
  const llvm::SourceMgr &SM;
  llvm::DIBuilder DIB;
  llvm::DICompileUnit *Unit = nullptr;
  /// The module this is about.
  const ModuleDecl *Own;
  bool Optimized;

  llvm::DenseMap<unsigned, std::unique_ptr<File>> Files;
  /// By type and whether it is const.
  llvm::DenseMap<std::pair<const Type *, unsigned>, llvm::TrackingMDRef> Types;
  /// The classes nobody has said more of than the name, with what stands
  /// for them meanwhile.
  llvm::MapVector<const RecordDecl *, llvm::DICompositeType *> NotDescribed;
  llvm::DenseMap<const ModuleDecl *, llvm::DIScope *> Namespaces;
  llvm::DenseMap<const VarDecl *, bool> Globals;
  llvm::DenseMap<const FunctionDecl *, llvm::TrackingMDRef> Declarations;

  const kir::Function *Cur = nullptr;
  llvm::Function *CurFn = nullptr;
  llvm::DISubprogram *Program = nullptr;
  std::vector<llvm::DIScope *> Scopes;
  llvm::DenseMap<std::pair<llvm::DIScope *, llvm::DIFile *>, llvm::DIScope *>
      Elsewhere;
};

} // namespace kern

#endif
