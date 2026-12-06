#ifndef KERN_AST_ASTDUMPER_H
#define KERN_AST_ASTDUMPER_H

namespace llvm {
class raw_ostream;
class SourceMgr;
} // namespace llvm

namespace kern {

class TranslationUnit;

/// Prints the tree, one node per line, children indented under their parent.
/// Each line is "Kind <line:column> details". Used by --dump-ast, which is how
/// the lit tests check what the parser built.
void dumpAST(const TranslationUnit &TU, const llvm::SourceMgr &SM,
             llvm::raw_ostream &OS);

} // namespace kern

#endif
