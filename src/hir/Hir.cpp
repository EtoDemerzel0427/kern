#include "hir/Hir.h"
#include "llvm/Support/Casting.h"

using namespace kern;
using llvm::cast;

static const char *nameOf(hir::Kind K) {
  switch (K) {
#define KIND(X) case hir::Kind::X: return #X;
  KIND(Local) KIND(Static) KIND(Global) KIND(Deref) KIND(Field) KIND(Base) KIND(Index)
  KIND(Temp) KIND(Int) KIND(Float) KIND(String) KIND(StringView) KIND(Null)
  KIND(Function) KIND(This) KIND(Read) KIND(Copy) KIND(AddrOf) KIND(Convert)
  KIND(Unary) KIND(Binary) KIND(Logical) KIND(Order) KIND(Construct)
  KIND(Aggregate) KIND(Array) KIND(List) KIND(Zero) KIND(Const) KIND(Assign)
  KIND(AssignClass) KIND(Step) KIND(Cond) KIND(Call) KIND(CallPointer)
  KIND(Builtin) KIND(Cast) KIND(Sequence) KIND(Try) KIND(Default)
#undef KIND
  }
  llvm_unreachable("unknown kind of node");
}

void hir::forEachPart(Expr *E, llvm::function_ref<void(Expr *&)> Visit) {
  auto All = [&](ExprList L) {
    for (Expr *&Part : L)
      if (Part)
        Visit(Part);
  };
  switch (E->K) {
  case Kind::Local:
  case Kind::Static:
  case Kind::Global:
  case Kind::Int:
  case Kind::Float:
  case Kind::String:
  case Kind::StringView:
  case Kind::Null:
  case Kind::This:
  case Kind::Zero:
  case Kind::Default:
  case Kind::Const:
  case Kind::Function:
    return;
  case Kind::Deref:
    return Visit(cast<Deref>(E)->Pointer);
  case Kind::Field:
    return Visit(cast<Field>(E)->Object);
  case Kind::Base:
    return Visit(cast<Base>(E)->Object);
  case Kind::Index:
    Visit(cast<Index>(E)->Pointer);
    return Visit(cast<Index>(E)->At);
  case Kind::Temp:
    return Visit(cast<Temp>(E)->Init);
  case Kind::Read:
    return Visit(cast<Read>(E)->Place);
  case Kind::Copy:
    return Visit(cast<Copy>(E)->Place);
  case Kind::AddrOf:
    return Visit(cast<AddrOf>(E)->Place);
  case Kind::Convert:
    return Visit(cast<Convert>(E)->From);
  case Kind::Unary:
    return Visit(cast<Unary>(E)->X);
  case Kind::Binary:
  case Kind::Logical:
    Visit(cast<Binary>(E)->L);
    return Visit(cast<Binary>(E)->R);
  case Kind::Order:
    return Visit(cast<Order>(E)->Answer);
  case Kind::Construct:
    return All(cast<Construct>(E)->Args);
  case Kind::Aggregate:
  case Kind::Array:
    return All(cast<Aggregate>(E)->Members);
  case Kind::List:
    return All(cast<List>(E)->Elements);
  case Kind::Assign:
    Visit(cast<Assign>(E)->Value);
    return Visit(cast<Assign>(E)->To);
  case Kind::AssignClass:
    Visit(cast<AssignClass>(E)->From);
    return Visit(cast<AssignClass>(E)->To);
  case Kind::Step:
    return Visit(cast<Step>(E)->Place);
  case Kind::Cond:
    Visit(cast<Cond>(E)->If);
    Visit(cast<Cond>(E)->Then);
    return Visit(cast<Cond>(E)->Else);
  case Kind::Call: {
    auto *C = cast<Call>(E);
    if (C->RightToLeft)
      for (Expr *Arg : llvm::reverse(C->Args))
        Visit(Arg);
    if (C->Object)
      Visit(C->Object);
    if (!C->RightToLeft)
      All(C->Args);
    return;
  }
  case Kind::CallPointer:
    Visit(cast<CallPointer>(E)->Callee);
    return All(cast<CallPointer>(E)->Args);
  case Kind::Builtin:
    return All(cast<Builtin>(E)->Args);
  case Kind::Cast:
    return Visit(cast<Cast>(E)->From);
  case Kind::Sequence:
    return All(cast<Sequence>(E)->Steps);
  case Kind::Try:
    return Visit(cast<Try>(E)->Object);
  }
}

const kern::Expr *hir::Expr::written() const {
  const Expr *E = this;
  while (!E->Written) {
    if (const auto *C = llvm::dyn_cast<Convert>(E))
      E = C->From;
    else if (const auto *R = llvm::dyn_cast<Read>(E))
      E = R->Place;
    else if (const auto *T = llvm::dyn_cast<Temp>(E))
      E = T->Init;
    else
      break;
  }
  return E->Written;
}

const hir::Expr *hir::wholeObject(const Expr *E) {
  for (;;) {
    if (const auto *B = llvm::dyn_cast<Base>(E))
      E = B->Object;
    else if (const auto *F = llvm::dyn_cast<Field>(E);
             F && !F->F->getType()->isReference())
      E = F->Object;
    else
      return E;
  }
}

void hir::forEachKept(const Expr *E,
                      llvm::function_ref<void(const Temp *)> Found) {
  if (E->isPlace()) {
    E = wholeObject(E);
    if (const auto *T = llvm::dyn_cast<Temp>(E)) {
      Found(T);
      forEachKept(T->Init, Found); // "S{T{f()}}"
    } else if (const auto *C = llvm::dyn_cast<Cond>(E)) {
      forEachKept(C->Then, Found);
      forEachKept(C->Else, Found);
    }
    return;
  }
  const auto *A = llvm::dyn_cast<Aggregate>(E);
  if (!A || A->Ty->getRecordDecl()->isUnion())
    return;
  for (const Expr *Member : A->Members)
    if (Member)
      forEachKept(Member, Found);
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
  case Kind::Static:
    OS << ' ' << cast<Static>(E)->V->Var->getName();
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
  case Kind::Default:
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
    if (A->Op)
      OS << ' ' << getSpelling(*A->Op) << '=';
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
    OS << ' ' << C->F->getName()
       << (C->Virtual && C->F->isVirtual() ? " virtual" : "");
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

void hir::dump(const Stmt *S, llvm::raw_ostream &OS, unsigned Indent) {
  if (!S)
    return;
  OS.indent(Indent * 2);
  auto Line = [&](llvm::StringRef Name) { OS << Name << '\n'; };
  auto Inside = [&](const auto *Part) {
    if (Part)
      dump(Part, OS, Indent + 1);
  };
  switch (S->K) {
  case StmtKind::Block:
    Line("Block");
    for (const Stmt *Child : cast<Block>(S)->Stmts)
      Inside(Child);
    return;
  case StmtKind::Declare: {
    const auto *D = cast<Declare>(S);
    OS << "Declare " << D->V->getName() << " : " << toString(D->Ty)
       << (D->Static ? " static" : "") << (D->Constant ? " known" : "")
       << (D->IsResult ? " result" : "") << '\n';
    Inside(D->Init);
    for (const Declare *Name : D->Names)
      Inside(static_cast<const Stmt *>(Name));
    return;
  }
  case StmtKind::Evaluate:
    Line("Evaluate");
    return Inside(cast<Evaluate>(S)->E);
  case StmtKind::If:
    Line(cast<If>(S)->Asks == If::Condition   ? "If"
         : cast<If>(S)->Asks == If::Compiling ? "If compiling"
                                              : "If running");
    Inside(cast<If>(S)->Cond);
    Inside(cast<If>(S)->Then);
    if (cast<If>(S)->Else)
      OS.indent(Indent * 2) << "Else\n";
    return Inside(cast<If>(S)->Else);
  case StmtKind::Switch:
    Line(cast<Switch>(S)->Exhaustive ? "Switch exhaustive" : "Switch");
    Inside(cast<Switch>(S)->Value);
    for (const Switch::Section &Part : cast<Switch>(S)->Sections) {
      OS.indent(Indent * 2) << "Case";
      for (uint64_t V : Part.Values)
        OS << ' ' << V;
      Line(Part.IsDefault ? " default" : "");
      Inside(static_cast<const Stmt *>(Part.Body));
    }
    return;
  case StmtKind::Loop:
    Line(cast<Loop>(S)->As == Loop::Do ? "Do" : "Loop");
    Inside(cast<Loop>(S)->Cond);
    Inside(cast<Loop>(S)->Next);
    return Inside(cast<Loop>(S)->Body);
  case StmtKind::Return:
    if (const VarDecl *V = cast<Return>(S)->Result)
      OS << "Return " << V->getName() << ", the result\n";
    else
      Line("Return");
    return Inside(cast<Return>(S)->Value);
  case StmtKind::Break:
    return Line("Break");
  case StmtKind::Continue:
    return Line("Continue");
  }
}

void hir::dump(const Body &B, llvm::raw_ostream &OS, unsigned Indent) {
  for (const Body::MemberInit &I : B.Inits) {
    OS.indent(Indent * 2) << "Init "
                          << (!I.F            ? "the whole object"
                              : I.F->isBase() ? "a base"
                                              : I.F->getName())
                          << '\n';
    if (I.Init)
      dump(I.Init, OS, Indent + 1);
  }
  if (B.Code)
    dump(static_cast<const Stmt *>(B.Code), OS, Indent);
}
