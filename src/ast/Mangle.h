#ifndef KERN_AST_MANGLE_H
#define KERN_AST_MANGLE_H

#include <string>

namespace kern {

class FunctionDecl;
class RecordDecl;
class VarDecl;

/// The name the linker sees for a function (spec §15).
std::string getSymbolName(const FunctionDecl *F);
/// The symbol of a constant at namespace scope.
std::string getSymbolName(const VarDecl *V);

/// A class the way it is written in symbol names: unlike the name shown
/// to people, different for any two classes.
std::string getClassSymbol(const RecordDecl *R);

/// The name of a class in generated code: "Point", or "geom.Point" for a
/// class of module geom.
std::string getStructName(const RecordDecl *R);

} // namespace kern

#endif
