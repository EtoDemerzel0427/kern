#include "basic/Diagnostic.h"

#include "llvm/Support/raw_ostream.h"

namespace kern {

void DiagnosticEngine::print(llvm::SourceMgr::DiagKind Kind, llvm::SMLoc Loc,
                             const llvm::Twine &Msg,
                             llvm::ArrayRef<llvm::SMRange> Ranges) {
  finishSteps();
  SM.PrintMessage(OS, Loc, Kind, Msg, Ranges);
}

void DiagnosticEngine::error(llvm::SMLoc Loc, const llvm::Twine &Msg,
                             llvm::ArrayRef<llvm::SMRange> Ranges) {
  ++NumErrors;
  ErrorLocs.insert(Loc.getPointer());
  print(llvm::SourceMgr::DK_Error, Loc, Msg, Ranges);
  FirstSteps = 0;
}

void DiagnosticEngine::warning(llvm::SMLoc Loc, const llvm::Twine &Msg,
                               llvm::ArrayRef<llvm::SMRange> Ranges) {
  print(llvm::SourceMgr::DK_Warning, Loc, Msg, Ranges);
}

void DiagnosticEngine::note(llvm::SMLoc Loc, const llvm::Twine &Msg,
                            llvm::ArrayRef<llvm::SMRange> Ranges) {
  print(llvm::SourceMgr::DK_Note, Loc, Msg, Ranges);
}

void DiagnosticEngine::noteStep(llvm::SMLoc Loc, const llvm::Twine &Msg) {
  if (StepLimit == 0 || FirstSteps < StepLimit / 2) {
    ++FirstSteps;
    return note(Loc, Msg);
  }
  LastSteps.emplace_back(Loc, Msg.str());
  if (LastSteps.size() <= StepLimit - StepLimit / 2)
    return;
  if (StepsLeftOut++ == 0)
    LeftOutLoc = LastSteps.front().first;
  LastSteps.pop_front();
}

void DiagnosticEngine::finishSteps() {
  if (StepsLeftOut)
    SM.PrintMessage(OS, LeftOutLoc, llvm::SourceMgr::DK_Note,
                    "(" + llvm::Twine(StepsLeftOut) +
                        " steps not shown; -ftemplate-backtrace-limit=0 "
                        "shows all)");
  for (const auto &[Loc, Msg] : LastSteps)
    SM.PrintMessage(OS, Loc, llvm::SourceMgr::DK_Note, Msg);
  StepsLeftOut = 0;
  LastSteps.clear();
}

} // namespace kern
