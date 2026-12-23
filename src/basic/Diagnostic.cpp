#include "basic/Diagnostic.h"

#include "llvm/Support/raw_ostream.h"

namespace kern {

void DiagnosticEngine::print(llvm::SourceMgr::DiagKind Kind, llvm::SMLoc Loc,
                             const llvm::Twine &Msg,
                             llvm::ArrayRef<llvm::SMRange> Ranges) {
  if (Recording)
    Record.push_back({Kind, Loc, Msg.str(), Ranges.vec()});
  SM.PrintMessage(OS, Loc, Kind, Msg, Ranges);
}

void DiagnosticEngine::error(llvm::SMLoc Loc, const llvm::Twine &Msg,
                             llvm::ArrayRef<llvm::SMRange> Ranges) {
  ++NumErrors;
  ErrorLocs.insert(Loc.getPointer());
  print(llvm::SourceMgr::DK_Error, Loc, Msg, Ranges);
}

void DiagnosticEngine::warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
                               llvm::ArrayRef<llvm::SMRange> Ranges) {
  print(llvm::SourceMgr::DK_Warning, Loc, Msg, Ranges);
}

void DiagnosticEngine::note(llvm::SMLoc Loc, const llvm::Twine &Msg,
                            llvm::ArrayRef<llvm::SMRange> Ranges) {
  print(llvm::SourceMgr::DK_Note, Loc, Msg, Ranges);
}

} // namespace kern
