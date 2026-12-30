#ifndef KERN_AST_DEBUGNAME_H
#define KERN_AST_DEBUGNAME_H

#include <string>

namespace kern {

class FunctionDecl;

/// The name of a function as the Itanium C++ ABI writes it in a symbol,
/// "_ZN4geom4areaEu7int32_t": what debuggers know how to read. It is only
/// in the debug information; the symbol the linker sees is getSymbolName.
/// Built-in types that C++ has under another name are written as
/// vendor-extended types, so that int32_t reads "int32_t" and not "int".
/// Empty for main and extern "C" functions, whose symbol is their name.
std::string getDebugName(const FunctionDecl *F);

} // namespace kern

#endif
