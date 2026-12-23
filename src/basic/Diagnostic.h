#ifndef KERN_BASIC_DIAGNOSTIC_H
#define KERN_BASIC_DIAGNOSTIC_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/SMLoc.h"
#include "llvm/Support/SourceMgr.h"

#include <string>
#include <vector>

namespace llvm {
class raw_ostream;
}

namespace kern {

/// The single exit point for every diagnostic.
///
/// A source location is an llvm::SMLoc, which is just a pointer into the
/// source buffer. llvm::SourceMgr computes the line and column only when a
/// diagnostic is actually printed, so tokens and AST nodes store one pointer.
class DiagnosticEngine {
public:
  DiagnosticEngine(const llvm::SourceMgr &SM, llvm::raw_ostream &OS)
      : SM(SM), OS(OS) {}

  void error(llvm::SMLoc Loc, const llvm::Twine &Msg,
             llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
               llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void note(llvm::SMLoc Loc, const llvm::Twine &Msg,
            llvm::ArrayRef<llvm::SMRange> Ranges = {});

  unsigned getNumErrors() const { return NumErrors; }
  /// Records an error that was reported some other way, such as a file
  /// that cannot be read and so has no location to point at.
  void countError() { ++NumErrors; }
  bool hasErrors() const { return NumErrors != 0; }
  /// Whether an error was reported at exactly this place.
  bool hasErrorAt(llvm::SMLoc Loc) const {
    return ErrorLocs.contains(Loc.getPointer());
  }

  const llvm::SourceMgr &getSourceMgr() const { return SM; }

  /// For the pilot of the typed tree: what was reported, to compare with
  /// what the new checker says. Kept only if asked for.
  struct Reported {
    llvm::SourceMgr::DiagKind Kind;
    llvm::SMLoc Loc;
    std::string Msg;
    std::vector<llvm::SMRange> Ranges;
  };
  bool Recording = false;
  std::vector<Reported> Record;

private:
  void print(llvm::SourceMgr::DiagKind Kind, llvm::SMLoc Loc,
             const llvm::Twine &Msg, llvm::ArrayRef<llvm::SMRange> Ranges);

  const llvm::SourceMgr &SM;
  llvm::raw_ostream &OS;
  unsigned NumErrors = 0;
  llvm::DenseSet<const char *> ErrorLocs;
};

} // namespace kern

#endif
