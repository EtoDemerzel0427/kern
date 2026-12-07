#ifndef KERN_AST_MANGLE_H
#define KERN_AST_MANGLE_H

#include <string>

namespace kern {

class FunctionDecl;
class RecordDecl;

/// The name the linker sees for a function (spec §15).
std::string getSymbolName(const FunctionDecl *F);

/// The name of a class in generated code: "Point", or "geom.Point" for a
/// class of module geom.
std::string getStructName(const RecordDecl *R);

} // namespace kern

#endif
