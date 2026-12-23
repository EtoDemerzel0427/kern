#include "basic/Diagnostic.h"

#include "llvm/Support/raw_ostream.h"

namespace kern {

void DiagnosticEngine::error(llvm::SMLoc Loc, const llvm::Twine &Msg,
                             llvm::ArrayRef<llvm::SMRange> Ranges) {
  ++NumErrors;
  ErrorLocs.insert(Loc.getPointer());
  SM.PrintMessage(OS, Loc, llvm::SourceMgr::DK_Error, Msg, Ranges);
}

void DiagnosticEngine::warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
                               llvm::ArrayRef<llvm::SMRange> Ranges) {
  SM.PrintMessage(OS, Loc, llvm::SourceMgr::DK_Warning, Msg, Ranges);
}

void DiagnosticEngine::note(llvm::SMLoc Loc, const llvm::Twine &Msg,
                            llvm::ArrayRef<llvm::SMRange> Ranges) {
  SM.PrintMessage(OS, Loc, llvm::SourceMgr::DK_Note, Msg, Ranges);
}

} // namespace kern
