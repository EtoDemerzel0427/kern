#ifndef KERN_AST_MANGLE_H
#define KERN_AST_MANGLE_H

#include "llvm/ADT/StringRef.h"
#include <string>

namespace kern {

class QualType;
class FunctionDecl;
class ModuleDecl;
class RecordDecl;
class VarDecl;
struct StaticLocalRef;

/// The name the linker sees for a function (spec §15).
std::string getSymbolName(const FunctionDecl *F);
/// The symbol of a constant at namespace scope.
std::string getSymbolName(const VarDecl *V);
/// The symbol of a static local variable of a function.
std::string getSymbolName(const StaticLocalRef &S);

/// The symbol of a module's exit registration function
/// (kir::Module::ExitSymbol). The dot keeps it from any symbol of a name.
std::string getExitSymbol(const ModuleDecl *M);

/// A class the way it is written in symbol names: unlike the name shown
/// to people, different for any two classes.
std::string getClassSymbol(const RecordDecl *R);

/// A type the way it is written in symbol names: different for any two
/// types, also for two enums or lambdas of the same name declared in
/// different functions.
std::string getTypeSymbol(QualType T);

/// The two letters the Itanium C++ ABI has for an operator: "pl" for "+".
llvm::StringRef getOperatorCode(llvm::StringRef Spelling);

/// The name of a class in generated code: "Point", or "geom.Point" for a
/// class of module geom.
std::string getStructName(const RecordDecl *R);

} // namespace kern

#endif
