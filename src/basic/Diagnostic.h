#ifndef KERN_BASIC_DIAGNOSTIC_H
#define KERN_BASIC_DIAGNOSTIC_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/SMLoc.h"
#include "llvm/Support/SourceMgr.h"

#include <deque>
#include <string>
#include <utility>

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
  ~DiagnosticEngine() { finishSteps(); }

  void error(llvm::SMLoc Loc, const llvm::Twine &Msg,
             llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
               llvm::ArrayRef<llvm::SMRange> Ranges = {});
  void note(llvm::SMLoc Loc, const llvm::Twine &Msg,
            llvm::ArrayRef<llvm::SMRange> Ranges = {});

  /// A note on one step of what led to the last error, reported from the
  /// innermost step outwards. Of a long way only the steps at both ends are
  /// printed, and how many are between them, so the last steps are held
  /// back until something else is reported or finishSteps is called.
  void noteStep(llvm::SMLoc Loc, const llvm::Twine &Msg);
  void finishSteps();
  /// How many steps are printed for one error; 0 for all.
  void setStepLimit(unsigned Limit) { StepLimit = Limit; }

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

private:
  void print(llvm::SourceMgr::DiagKind Kind, llvm::SMLoc Loc,
             const llvm::Twine &Msg, llvm::ArrayRef<llvm::SMRange> Ranges);

  const llvm::SourceMgr &SM;
  llvm::raw_ostream &OS;
  unsigned NumErrors = 0;
  unsigned StepLimit = 10;
  /// The steps since the last error: how many were printed at once, how
  /// many are left out, from where, and the last ones, not printed yet.
  unsigned FirstSteps = 0;
  unsigned StepsLeftOut = 0;
  llvm::SMLoc LeftOutLoc;
  std::deque<std::pair<llvm::SMLoc, std::string>> LastSteps;
  llvm::DenseSet<const char *> ErrorLocs;
};

} // namespace kern

#endif
