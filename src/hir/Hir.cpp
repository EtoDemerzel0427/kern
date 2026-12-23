#include "hir/Hir.h"

using namespace kern;
using llvm::cast;

hir::PilotMode hir::Mode = hir::PilotMode::Off;
hir::PilotStats hir::Stats;

static const char *nameOf(hir::Kind K) {
  switch (K) {
#define KIND(X) case hir::Kind::X: return #X;
  KIND(Local) KIND(Global) KIND(Deref) KIND(Field) KIND(Base) KIND(Index)
  KIND(Temp) KIND(Int) KIND(Float) KIND(String) KIND(StringView) KIND(Null)
  KIND(Function) KIND(This) KIND(Read) KIND(Copy) KIND(AddrOf) KIND(Convert)
  KIND(Unary) KIND(Binary) KIND(Logical) KIND(Order) KIND(Construct)
  KIND(Aggregate) KIND(Array) KIND(List) KIND(Zero) KIND(Const) KIND(Assign)
  KIND(AssignClass) KIND(Step) KIND(Cond) KIND(Call) KIND(CallPointer)
  KIND(Builtin) KIND(Cast) KIND(Sequence) KIND(Try)
#undef KIND
  }
  llvm_unreachable("unknown kind of node");
}

void hir::dump(const Expr *E, llvm::raw_ostream &OS, unsigned Indent) {
  OS.indent(Indent * 2);
  if (!E) {
    OS << "(its default)\n";
    return;
  }
  OS << nameOf(E->K);
  auto Children = [&](std::initializer_list<const Expr *> L) {
    for (const Expr *C : L)
      if (C)
        dump(C, OS, Indent + 1);
  };
  auto List = [&](ExprList L) {
    for (const Expr *C : L)
      dump(C, OS, Indent + 1);
  };
  auto End = [&] {
    OS << " : " << toString(E->Ty)
       << (E->Cat == Category::Place   ? " place"
           : E->Cat == Category::Given ? " given"
                                       : "")
       << '\n';
  };
  switch (E->K) {
  case Kind::Local:
    OS << ' ' << cast<Local>(E)->D->getName();
    return End();
  case Kind::Global:
    OS << ' ' << cast<Global>(E)->V->getName();
    return End();
  case Kind::Deref:
    End();
    return Children({cast<Deref>(E)->Pointer});
  case Kind::Field:
    OS << ' ' << cast<Field>(E)->F->getName();
    End();
    return Children({cast<Field>(E)->Object});
  case Kind::Base:
    End();
    return Children({cast<Base>(E)->Object});
  case Kind::Index:
    End();
    return Children({cast<Index>(E)->Pointer, cast<Index>(E)->At});
  case Kind::Temp:
    End();
    return Children({cast<Temp>(E)->Init});
  case Kind::Int:
    OS << ' ' << cast<Int>(E)->Value;
    return End();
  case Kind::Float:
    OS << ' ' << cast<Float>(E)->Digits;
    return End();
  case Kind::String:
  case Kind::StringView:
    OS << " \"";
    OS.write_escaped(cast<String>(E)->Bytes) << '"';
    return End();
  case Kind::Null:
  case Kind::This:
  case Kind::Zero:
  case Kind::Const:
    return End();
  case Kind::Function:
    OS << ' ' << cast<Function>(E)->F->getName();
    return End();
  case Kind::Read:
    End();
    return Children({cast<Read>(E)->Place});
  case Kind::Copy:
    OS << (cast<Copy>(E)->IsMove ? " by moving" : "");
    End();
    return Children({cast<Copy>(E)->Place});
  case Kind::AddrOf:
    End();
    return Children({cast<AddrOf>(E)->Place});
  case Kind::Convert:
    End();
    return Children({cast<Convert>(E)->From});
  case Kind::Unary:
    OS << ' ' << getSpelling(cast<Unary>(E)->Op);
    End();
    return Children({cast<Unary>(E)->X});
  case Kind::Binary:
  case Kind::Logical:
    OS << ' ' << getSpelling(cast<Binary>(E)->Op);
    End();
    return Children({cast<Binary>(E)->L, cast<Binary>(E)->R});
  case Kind::Order:
    OS << ' ' << getSpelling(cast<Order>(E)->Op);
    End();
    return Children({cast<Order>(E)->Answer});
  case Kind::Construct:
    End();
    return List(cast<Construct>(E)->Args);
  case Kind::Aggregate:
  case Kind::Array:
    End();
    return List(cast<Aggregate>(E)->Members);
  case Kind::List:
    End();
    return List(cast<hir::List>(E)->Elements);
  case Kind::Assign: {
    const auto *A = cast<Assign>(E);
    OS << (A->Op ? getSpelling(*A->Op) : "");
    End();
    return Children({A->To, A->Value});
  }
  case Kind::AssignClass:
    OS << (cast<AssignClass>(E)->IsMove ? " by moving" : "");
    End();
    return Children({cast<AssignClass>(E)->To, cast<AssignClass>(E)->From});
  case Kind::Step:
    OS << (cast<Step>(E)->Up ? " ++" : " --")
       << (cast<Step>(E)->Postfix ? " after" : "");
    End();
    return Children({cast<Step>(E)->Place});
  case Kind::Cond:
    End();
    return Children(
        {cast<Cond>(E)->If, cast<Cond>(E)->Then, cast<Cond>(E)->Else});
  case Kind::Call: {
    const auto *C = cast<Call>(E);
    OS << ' ' << C->F->getName() << (C->Virtual ? " virtual" : "");
    End();
    Children({C->Object});
    return List(C->Args);
  }
  case Kind::CallPointer:
    End();
    Children({cast<CallPointer>(E)->Callee});
    return List(cast<CallPointer>(E)->Args);
  case Kind::Builtin:
    OS << ' ' << getBuiltinName(cast<Builtin>(E)->Fn);
    End();
    return List(cast<Builtin>(E)->Args);
  case Kind::Cast:
    OS << ' ' << getCastKindName(cast<Cast>(E)->How);
    End();
    return Children({cast<Cast>(E)->From});
  case Kind::Sequence:
    End();
    return List(cast<Sequence>(E)->Steps);
  case Kind::Try:
    End();
    return Children({cast<Try>(E)->Object});
  }
}

void hir::report(llvm::raw_ostream &OS, const llvm::SourceMgr &SM) {
  OS << "TOTAL " << Stats.Roots << ' ' << Stats.Covered << ' ' << Stats.Bodies
     << ' ' << Stats.Different << '\n';
  auto Where = [&](llvm::SMLoc L) {
    if (!L.isValid())
      return std::string("?");
    unsigned Buffer = SM.FindBufferContainingLoc(L);
    auto [Line, Column] = SM.getLineAndColumn(L, Buffer);
    return SM.getMemoryBuffer(Buffer)->getBufferIdentifier().str() + ":" +
           std::to_string(Line) + ":" + std::to_string(Column);
  };
  for (const auto &[L, Why] : Stats.Failures)
    OS << "FAIL " << Why << " @ " << Where(L) << '\n';
  for (const auto &W : Stats.Wrong) {
    OS << "WRONG " << W.What << " @ " << Where(W.Loc) << '\n';
    for (const auto &[L, Msg] : W.Old)
      OS << "  old " << Where(L) << ' ' << Msg << '\n';
    for (const auto &[L, Msg] : W.New)
      OS << "  new " << Where(L) << ' ' << Msg << '\n';
  }
  for (const std::string &D : Stats.Differences)
    OS << "DIFF\n" << D << "ENDDIFF\n";
}
