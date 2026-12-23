#include "ast/ASTDumper.h"

#include "ast/BodyInfo.h"

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "ast/TypeRepr.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"

using namespace kern;
using llvm::cast;

namespace {

class Dumper {
public:
  Dumper(const llvm::SourceMgr &SM, llvm::raw_ostream &OS) : SM(SM), OS(OS) {}

  void dump(const TranslationUnit &TU) {
    OS << "TranslationUnit\n";
    Indent I(*this);
    for (const ImportDecl &Import : TU.getImports())
      header("ImportDecl", Import.Loc) << ' ' << Import.Namespace << '\n';
    for (const Decl *D : TU.getDecls())
      dump(D);
  }
  void dump(const Decl *D) {
    // The expressions of a function or class are described by its record.
    const BodyInfo *Outer = Info;
    if (D->getBodyInfo())
      Info = D->getBodyInfo();
    dumpDecl(D);
    Info = Outer;
  }
  void dumpDecl(const Decl *D);
  void dump(const Stmt *S);
  void dump(const Expr *E) {
    // A conversion nobody wrote is shown as a node around the expression.
    if (const UserConversion *C = Info ? Info->userConversionOf(E) : nullptr) {
      header("UserConversionExpr", E->getLoc()) << " : '";
      printType(C->Converted ? C->Converted : C->Ty, OS);
      OS << "' " << (C->Fn->isConstructor() ? "constructor" : "operator")
         << '\n';
      Indent I(*this);
      BodyInfo::BeforeConversion Raw(*Info, E);
      dump(E);
      return;
    }
    if (Info && Info->get(E).Converted) {
      header("ImplicitCastExpr", E->getLoc()) << " : '";
      printType(Info->get(E).Converted, OS);
      OS << "'\n";
      Indent I(*this);
      dumpMoved(E);
      return;
    }
    dumpMoved(E);
  }
  /// "return local;" moves out of the variable; shown as the std::move
  /// nobody wrote.
  void dumpMoved(const Expr *E) {
    if (Info && Info->get(E).Moved) {
      header("MoveExpr", E->getLoc()) << " : '";
      printType(Info->get(E).Ty, OS);
      OS << "' xvalue implicit\n";
      Indent I(*this);
      dumpExpr(E);
      return;
    }
    dumpExpr(E);
  }
  void dumpExpr(const Expr *E);

private:
  /// Starts a line: indentation, the node's name and its location.
  llvm::raw_ostream &header(const char *Name, llvm::SMLoc Loc) {
    auto [Line, Col] = SM.getLineAndColumn(Loc);
    return OS.indent(Depth * 2) << Name << " <" << Line << ':' << Col << '>';
  }

  /// An optional child that is absent. Printing a placeholder keeps the
  /// position of every child fixed, so "for (;;)" stays unambiguous.
  void dumpNull() { OS.indent(Depth * 2) << "<<null>>\n"; }

  template <typename NodeT> void dumpOrNull(const NodeT *N) {
    if (N)
      dump(N);
    else
      dumpNull();
  }

  llvm::raw_ostream &type(const TypeRepr *T) {
    if (!T)
      return OS << " <invalid>";
    OS << " '";
    printTypeRepr(T, OS);
    return OS << '\'';
  }

  /// After semantic analysis every expression has a type; print it, and mark
  /// lvalues. Straight out of the parser there is nothing to print.
  llvm::raw_ostream &exprType(const Expr *E) {
    if (Info && Info->get(E).Ty) {
      const ExprInfo &I = Info->get(E);
      OS << " : '";
      printType(I.Ty, OS);
      OS << '\'';
      if (I.LValue)
        OS << " lvalue";
      else if (I.XValue)
        OS << " xvalue";
    }
    return OS;
  }

  struct Indent {
    explicit Indent(Dumper &D) : D(D) { ++D.Depth; }
    ~Indent() { --D.Depth; }
    Dumper &D;
  };

  const llvm::SourceMgr &SM;
  llvm::raw_ostream &OS;
  unsigned Depth = 0;
  /// What semantic analysis recorded for the code being printed, if it
  /// has run.
  const BodyInfo *Info = nullptr;
};

void Dumper::dumpDecl(const Decl *D) {
  switch (D->getKind()) {
  case Decl::K_Function: {
    const auto *F = cast<FunctionDecl>(D);
    header(F->isConstructor()  ? "ConstructorDecl"
           : F->isDestructor() ? "DestructorDecl"
                               : "FunctionDecl",
           F->getLoc())
        << (F->isExported() ? " export " : " ");
    if (!F->getQualifier().empty())
      OS << F->getQualifier() << "::";
    OS << (F->isDestructor() ? "~" : "") << F->getName();
    if (F->getReturnTypeRepr())
      type(F->getReturnTypeRepr());
    if (F->isConst())
      OS << " const";
    if (F->isStatic())
      OS << " static";
    if (F->isExplicitObject())
      OS << " explicit-object";
    if (F->isFriend())
      OS << " friend";
    if (F->isConstexpr())
      OS << " constexpr";
    if (F->getRefQualifier() == FunctionDecl::RefQualifier::LValue)
      OS << " &";
    else if (F->getRefQualifier() == FunctionDecl::RefQualifier::RValue)
      OS << " &&";
    if (F->isExternC())
      OS << " extern_c";
    if (F->isVariadic())
      OS << " variadic";
    OS << '\n';
    Indent I(*this);
    for (const ParamDecl *P : F->getParams())
      dump(P);
    if (F->getRequiresClause())
      dump(F->getRequiresClause());
    llvm::ArrayRef<MemberInitInfo> Checked;
    if (Info)
      Checked = Info->getMemberInits();
    for (const MemberInit &MI : F->getMemberInits()) {
      header("MemberInit", MI.NameLoc)
          << ' ' << MI.Name << (MI.IsExpansion ? " ..." : "") << '\n';
      Indent Inner(*this);
      // After semantic analysis the values are folded into one
      // expression, or into one for each element of a member pack.
      size_t I = &MI - F->getMemberInits().begin();
      bool Any = false;
      for (const MemberInitInfo &C : Checked)
        if (C.Written == I && C.Init) {
          dump(C.Init);
          Any = true;
        }
      if (!Any)
        for (const Expr *Arg : MI.Args)
          dump(Arg);
    }
    if (F->getBody())
      dump(F->getBody());
    return;
  }
  case Decl::K_Record: {
    const auto *R = cast<RecordDecl>(D);
    header("RecordDecl", R->getLoc())
        << (R->isExported() ? " export " : " ")
        << R->getTagName() << ' ';
    if (!R->getSpecQualifier().empty())
      OS << R->getSpecQualifier() << "::";
    OS << R->getName();
    if (R->isSpecialization()) {
      OS << " specialization <";
      for (size_t I = 0; I != R->getSpecArgs().size(); ++I) {
        OS << (I ? ", " : "");
        printTypeRepr(R->getSpecArgs()[I], OS);
      }
      OS << '>';
    }
    OS << (R->isDefined() ? "\n" : " declaration\n");
    Indent I(*this);
    for (const EnumDecl *E : R->getEnums())
      dump(E);
    for (const RecordDecl *N : R->getNested())
      dump(N);
    for (const VarDecl *V : R->getStaticVars())
      dump(V);
    for (const StaticAssertStmt *A : R->getStaticAsserts())
      dump(A);
    for (const FieldDecl *F : R->getFields())
      dump(F);
    for (const FunctionDecl *F : R->getMemberFunctions())
      dump(F);
    return;
  }
  case Decl::K_Field: {
    const auto *F = cast<FieldDecl>(D);
    if (F->isBase()) {
      header("BaseClass", F->getLoc());
      type(F->getTypeRepr());
      break;
    }
    header("FieldDecl", F->getLoc()) << ' ' << F->getName();
    type(F->getTypeRepr());
    if (F->isPack())
      OS << " pack";
    if (F->isNoUniqueAddress())
      OS << " no_unique_address";
    if (F->isMutable())
      OS << " mutable";
    switch (F->getAccess()) {
    case AccessSpecifier::Public:
      OS << " public";
      break;
    case AccessSpecifier::Protected:
      OS << " protected";
      break;
    case AccessSpecifier::Private:
      OS << " private";
      break;
    }
    OS << '\n';
    if (F->getDefaultInit()) {
      Indent I(*this);
      dump(F->getDefaultInit());
    }
    return;
  }
  case Decl::K_Template: {
    const auto *T = cast<TemplateDecl>(D);
    header("TemplateDecl", T->getLoc())
        << (T->isExported() ? " export " : " ") << T->getName() << " <";
    for (size_t I = 0; I != T->getParams().size(); ++I) {
      const TemplateParam &P = T->getParams()[I];
      OS << (I ? ", " : "");
      if (P.ValueType) {
        printTypeRepr(P.ValueType, OS);
        OS << ' ';
      }
      OS << (P.IsPack ? "..." : "") << P.Name;
      if (P.Default) {
        OS << " = ";
        printTypeRepr(P.Default, OS);
      }
    }
    OS << ">\n";
    // The pattern is shown as it was parsed; it is never checked.
    Indent I(*this);
    if (T->getRequiresClause())
      dump(T->getRequiresClause());
    dump(T->getPattern());
    return;
  }
  case Decl::K_StaticAssert:
    dump(cast<StaticAssertDecl>(D)->getAssert());
    return;
  case Decl::K_Concept: {
    const auto *C = cast<ConceptDecl>(D);
    header("ConceptDecl", C->getLoc())
        << (C->isExported() ? " export " : " ") << C->getName() << " <";
    for (size_t I = 0; I != C->getParams().size(); ++I) {
      const TemplateParam &P = C->getParams()[I];
      OS << (I ? ", " : "");
      if (P.ValueType) {
        printTypeRepr(P.ValueType, OS);
        OS << ' ';
      }
      OS << (P.IsPack ? "..." : "") << P.Name;
    }
    OS << ">\n";
    Indent I(*this);
    dump(C->getConstraint());
    return;
  }
  case Decl::K_Constant:
    header("ConstantDecl", D->getLoc()) << ' ' << D->getName() << '\n';
    return;
  case Decl::K_TypeAlias:
    header("TypeAliasDecl", D->getLoc()) << ' ' << D->getName() << '\n';
    return;
  case Decl::K_Enum: {
    const auto *E = cast<EnumDecl>(D);
    header("EnumDecl", D->getLoc())
        << (E->isExported() ? " export " : " ") << D->getName();
    if (E->getUnderlyingRepr()) {
      OS << " : '";
      printTypeRepr(E->getUnderlyingRepr(), OS);
      OS << '\'';
    }
    OS << '\n';
    Indent I(*this);
    for (const EnumeratorDecl *Name : E->getEnumerators())
      dump(Name);
    return;
  }
  case Decl::K_Enumerator: {
    const auto *E = cast<EnumeratorDecl>(D);
    header("EnumeratorDecl", D->getLoc()) << ' ' << D->getName();
    if (E->isValued())
      OS << " = " << E->getValue();
    OS << '\n';
    if (E->getInit()) {
      Indent I(*this);
      dump(E->getInit());
    }
    return;
  }
  case Decl::K_Alias: {
    const auto *A = cast<AliasDecl>(D);
    header("AliasDecl", D->getLoc())
        << (A->isExported() ? " export " : " ") << D->getName() << " '";
    if (A->getTarget())
      printTypeRepr(A->getTarget(), OS);
    OS << "'\n";
    return;
  }
  case Decl::K_Pack:
    header("PackDecl", D->getLoc()) << ' ' << D->getName() << '\n';
    return;
  case Decl::K_Param: {
    const auto *P = cast<ParamDecl>(D);
    header("ParamDecl", P->getLoc())
        << ' ' << (P->getName().empty() ? "<unnamed>" : P->getName());
    type(P->getTypeRepr()) << (P->isPack() ? " pack\n" : "\n");
    return;
  }
  case Decl::K_Var: {
    const auto *V = cast<VarDecl>(D);
    header("VarDecl", V->getLoc()) << ' ' << V->getName();
    if (V->getBoundTo()) { // a name of a structured binding
      OS << " binding\n";
      return;
    }
    type(V->getTypeRepr());
    // Once checked, "T x{a, b};" for a class is "T x = T{a, b};".
    const Expr *Folded = Info ? Info->var(V).Init : nullptr;
    switch (Folded ? VarDecl::InitStyle::Copy : V->getInitStyle()) {
    case VarDecl::InitStyle::None:
      OS << " init=none";
      break;
    case VarDecl::InitStyle::Copy:
      OS << " init=copy";
      break;
    case VarDecl::InitStyle::Direct:
      OS << " init=direct";
      break;
    }
    if (V->isStaticLocal())
      OS << " static";
    if (V->isConstinit())
      OS << " constinit";
    if (V->isConstexpr())
      OS << " constexpr";
    OS << '\n';
    Indent I(*this);
    for (const VarDecl *Name : V->getBindings())
      dump(Name);
    if (Folded) {
      dump(Folded);
      return;
    }
    for (const Expr *Arg : V->getInitArgs())
      dump(Arg);
    return;
  }
  }
}

void Dumper::dump(const Stmt *S) {
  switch (S->getKind()) {
  case Stmt::K_Compound: {
    header("CompoundStmt", S->getLoc()) << '\n';
    Indent I(*this);
    for (const Stmt *Child : cast<CompoundStmt>(S)->getBody())
      dump(Child);
    return;
  }
  case Stmt::K_Decl: {
    header("DeclStmt", S->getLoc()) << '\n';
    Indent I(*this);
    dump(cast<DeclStmt>(S)->getVar());
    return;
  }
  case Stmt::K_EnumDecl:
    dump(cast<EnumDeclStmt>(S)->getDecl());
    return;
  case Stmt::K_AliasDecl:
    dump(cast<AliasDeclStmt>(S)->getDecl());
    return;
  case Stmt::K_UsingEnum:
    header("UsingEnumStmt", S->getLoc()) << " '";
    printTypeRepr(cast<UsingEnumStmt>(S)->getTypeRepr(), OS);
    OS << "'\n";
    return;
  case Stmt::K_Expr: {
    header("ExprStmt", S->getLoc()) << '\n';
    Indent I(*this);
    dump(cast<ExprStmt>(S)->getExpr());
    return;
  }
  case Stmt::K_If: {
    // Children: init, condition, then, else.
    const auto *If = cast<IfStmt>(S);
    static const char *const Kinds[] = {"", " constexpr", " consteval",
                                        " !consteval"};
    header("IfStmt", S->getLoc())
        << Kinds[static_cast<unsigned>(If->getIfKind())] << '\n';
    Indent I(*this);
    dumpOrNull(If->getInit());
    if (!If->isConsteval())
      dump(If->getCond());
    dump(If->getThen());
    dumpOrNull(If->getElse());
    return;
  }
  case Stmt::K_While: {
    const auto *W = cast<WhileStmt>(S);
    header("WhileStmt", S->getLoc()) << '\n';
    Indent I(*this);
    dump(W->getCond());
    dump(W->getBody());
    return;
  }
  case Stmt::K_Do: {
    const auto *Do = cast<DoStmt>(S);
    header("DoStmt", S->getLoc()) << '\n';
    Indent I(*this);
    dump(Do->getBody());
    dump(Do->getCond());
    return;
  }
  case Stmt::K_For: {
    // Children: init, condition, increment, body.
    const auto *For = cast<ForStmt>(S);
    header("ForStmt", S->getLoc()) << '\n';
    Indent I(*this);
    dumpOrNull(For->getInit());
    dumpOrNull(For->getCond());
    dumpOrNull(For->getInc());
    dump(For->getBody());
    return;
  }
  case Stmt::K_RangeFor: {
    // Children: the three hidden variables and the loop they are for.
    const auto *For = cast<RangeForStmt>(S);
    header("RangeForStmt", S->getLoc()) << '\n';
    Indent I(*this);
    if (For->getInit())
      dump(For->getInit());
    dump(For->getRangeVar());
    dump(For->getBeginVar());
    dump(For->getEndVar());
    dump(For->getLoop());
    return;
  }
  case Stmt::K_Return: {
    header("ReturnStmt", S->getLoc()) << '\n';
    Indent I(*this);
    if (const Expr *Value = cast<ReturnStmt>(S)->getValue())
      dump(Value);
    return;
  }
  case Stmt::K_Switch: {
    // Children: the value, then per section its labels and its block.
    const auto *Sw = cast<SwitchStmt>(S);
    header("SwitchStmt", S->getLoc()) << '\n';
    Indent I(*this);
    if (Sw->getInit())
      dump(Sw->getInit());
    dump(Sw->getCond());
    for (const UsingEnumStmt *U : Sw->getUsings())
      dump(U);
    for (const SwitchSection &Section : Sw->getSections()) {
      for (const CaseLabel &L : Section.Labels) {
        header(L.Value ? "Case" : "Default", L.Loc) << '\n';
        if (L.Value) {
          Indent Inner(*this);
          dump(L.Value);
        }
      }
      dump(Section.Body);
    }
    return;
  }
  case Stmt::K_Fallthrough:
    header("FallthroughStmt", S->getLoc()) << '\n';
    return;
  case Stmt::K_Break:
    header("BreakStmt", S->getLoc()) << '\n';
    return;
  case Stmt::K_Continue:
    header("ContinueStmt", S->getLoc()) << '\n';
    return;
  case Stmt::K_Null:
    header("NullStmt", S->getLoc()) << '\n';
    return;
  case Stmt::K_StaticAssert: {
    const auto *A = cast<StaticAssertStmt>(S);
    header("StaticAssertStmt", S->getLoc());
    if (!A->getMessage().empty())
      OS << " \"" << A->getMessage() << '"';
    OS << '\n';
    Indent I(*this);
    dump(A->getCond());
    return;
  }
  }
}

void Dumper::dumpExpr(const Expr *E) {
  switch (E->getKind()) {
  case Expr::K_IntegerLiteral:
    header("IntegerLiteral", E->getLoc())
        << ' ' << cast<IntegerLiteral>(E)->getText();
    exprType(E) << '\n';
    return;
  case Expr::K_FloatLiteral:
    header("FloatLiteral", E->getLoc())
        << ' ' << cast<FloatLiteral>(E)->getText();
    exprType(E) << '\n';
    return;
  case Expr::K_BoolLiteral:
    header("BoolLiteral", E->getLoc())
        << ' ' << (cast<BoolLiteral>(E)->getValue() ? "true" : "false");
    exprType(E) << '\n';
    return;
  case Expr::K_CharLiteral:
    header("CharLiteral", E->getLoc())
        << ' ' << cast<CharLiteral>(E)->getText();
    exprType(E) << '\n';
    return;
  case Expr::K_StringLiteral:
    header("StringLiteral", E->getLoc())
        << ' ' << cast<StringLiteral>(E)->getText();
    exprType(E) << '\n';
    return;
  case Expr::K_NullptrLiteral:
    header("NullptrLiteral", E->getLoc());
    exprType(E) << '\n';
    return;
  case Expr::K_DeclRef:
    header("DeclRefExpr", E->getLoc()) << ' ';
    if (!cast<DeclRefExpr>(E)->getQualifier().empty())
      OS << cast<DeclRefExpr>(E)->getQualifier() << "::";
    OS << cast<DeclRefExpr>(E)->getName();
    if (cast<DeclRefExpr>(E)->hasTemplateArgs()) {
      OS << '<';
      for (size_t I = 0; I != cast<DeclRefExpr>(E)->getTemplateArgs().size();
           ++I) {
        if (I)
          OS << ", ";
        printTypeRepr(cast<DeclRefExpr>(E)->getTemplateArgs()[I], OS);
      }
      OS << '>';
    }
    exprType(E) << '\n';
    return;
  case Expr::K_Paren: {
    header("ParenExpr", E->getLoc());
    exprType(E) << '\n';
    Indent I(*this);
    dump(cast<ParenExpr>(E)->getInner());
    return;
  }
  case Expr::K_Lambda: {
    const auto *L = cast<LambdaExpr>(E);
    header("LambdaExpr", E->getLoc()) << " [";
    const char *Sep = "";
    if (L->getDefault() != LambdaExpr::Default::None) {
      OS << (L->getDefault() == LambdaExpr::Default::Copy ? "=" : "&");
      Sep = ", ";
    }
    for (const LambdaCapture &C : L->getCaptures()) {
      OS << Sep;
      Sep = ", ";
      switch (C.TheKind) {
      case LambdaCapture::This:
        OS << "this";
        continue;
      case LambdaCapture::CopyThis:
        OS << "*this";
        continue;
      case LambdaCapture::Ref:
        OS << '&';
        break;
      case LambdaCapture::Copy:
        break;
      }
      OS << C.Name << (C.Init ? " = ..." : "");
    }
    OS << ']';
    if (L->isMutable())
      OS << " mutable";
    exprType(E) << '\n';
    Indent I(*this);
    for (const LambdaCapture &C : L->getCaptures())
      if (C.Init)
        dump(C.Init);
    dump(L->getCall());
    return;
  }
  case Expr::K_Try: {
    header("TryExpr", E->getLoc());
    exprType(E) << '\n';
    Indent I(*this);
    dump(cast<TryExpr>(E)->getOperand());
    return;
  }
  case Expr::K_Unary: {
    const auto *U = cast<UnaryExpr>(E);
    header("UnaryExpr", E->getLoc())
        << (isPostfix(U->getOp()) ? " postfix '" : " prefix '")
        << getSpelling(U->getOp()) << "'";
    if (Info && Info->operatorOf(U))
      OS << " overloaded";
    exprType(E) << '\n';
    Indent I(*this);
    dump(U->getOperand());
    return;
  }
  case Expr::K_Binary: {
    const auto *B = cast<BinaryExpr>(E);
    header("BinaryExpr", E->getLoc()) << " '" << getSpelling(B->getOp()) << "'";
    if (Info && Info->operatorOf(B))
      OS << " overloaded";
    exprType(E) << '\n';
    Indent I(*this);
    dump(B->getLHS());
    dump(B->getRHS());
    return;
  }
  case Expr::K_Conditional: {
    const auto *C = cast<ConditionalExpr>(E);
    header("ConditionalExpr", E->getLoc());
    exprType(E) << '\n';
    Indent I(*this);
    dump(C->getCond());
    dump(C->getThen());
    dump(C->getElse());
    return;
  }
  case Expr::K_Call: {
    // Children: the callee, then the arguments.
    const auto *C = cast<CallExpr>(E);
    header("CallExpr", E->getLoc());
    exprType(E) << '\n';
    Indent I(*this);
    dump(C->getCallee());
    for (const Expr *Arg : Info ? Info->argsOf(C, C->getArgs()) : C->getArgs())
      dump(Arg);
    return;
  }
  case Expr::K_Subscript: {
    const auto *Sub = cast<SubscriptExpr>(E);
    header("SubscriptExpr", E->getLoc());
    if (Info && Info->operatorOf(Sub))
      OS << " overloaded";
    exprType(E) << '\n';
    Indent I(*this);
    dump(Sub->getBase());
    for (const Expr *Arg :
         Info ? Info->argsOf(Sub, Sub->getArgs()) : Sub->getArgs())
      dump(Arg);
    return;
  }
  case Expr::K_Cast: {
    const auto *C = cast<CastExpr>(E);
    header("CastExpr", E->getLoc()) << ' ' << getCastKindName(C->getCastKind());
    type(C->getTypeRepr());
    exprType(E) << '\n';
    Indent I(*this);
    dump(C->getOperand());
    return;
  }
  case Expr::K_Member: {
    const auto *M = cast<MemberExpr>(E);
    header("MemberExpr", E->getLoc())
        << ' ' << (M->isArrow() ? "->" : ".") << M->getName();
    exprType(E) << '\n';
    Indent I(*this);
    dump(M->getBase());
    return;
  }
  case Expr::K_InitList: {
    const auto *L = cast<InitListExpr>(E);
    header("InitListExpr", E->getLoc());
    if (L->getTypeRepr())
      type(L->getTypeRepr());
    exprType(E);
    if (Info && Info->constructorOf(L))
      OS << " constructor";
    if (Info && Info->isCopy(L))
      OS << " copy";
    OS << '\n';
    Indent I(*this);
    for (const Expr *Arg : Info && !L->isDesignated()
                               ? Info->argsOf(L, L->getArgs())
                               : L->getArgs())
      dump(Arg);
    return;
  }
  case Expr::K_ObjectArg:
    header("ObjectArgExpr", E->getLoc());
    exprType(E) << '\n';
    return;
  case Expr::K_This:
    header("ThisExpr", E->getLoc());
    exprType(E) << '\n';
    return;
  case Expr::K_Move: {
    const auto *M = cast<MoveExpr>(E);
    header("MoveExpr", E->getLoc());
    if (const TypeRepr *T = M->getForwardType()) {
      OS << " forward<";
      printTypeRepr(T, OS);
      OS << '>';
    }
    exprType(E) << '\n';
    Indent I(*this);
    dump(M->getOperand());
    return;
  }
  case Expr::K_Requires: {
    const auto *R = cast<RequiresExpr>(E);
    header("RequiresExpr", E->getLoc());
    if (Info && Info->get(E).Ty)
      OS << " = " << (Info->isSatisfied(E) ? "true" : "false");
    exprType(E) << '\n';
    Indent I(*this);
    for (const ParamDecl *P : R->getParams())
      dump(P);
    for (const Requirement &Req : R->getRequirements()) {
      static const char *const Kinds[] = {"simple", "type", "compound",
                                          "nested"};
      header("Requirement", Req.Range.Start) << ' ' << Kinds[Req.TheKind];
      if (Req.Repr)
        type(Req.Repr);
      OS << '\n';
      if (Req.E) {
        Indent Inner(*this);
        dump(Req.E);
      }
    }
    return;
  }
  case Expr::K_Designated: {
    const auto *D = cast<DesignatedExpr>(E);
    header("DesignatedExpr", E->getLoc()) << " ." << D->getName() << '\n';
    Indent I(*this);
    dump(D->getValue());
    return;
  }
  case Expr::K_PackExpansion: {
    header("PackExpansionExpr", E->getLoc()) << '\n';
    Indent I(*this);
    dump(cast<PackExpansionExpr>(E)->getPattern());
    return;
  }
  case Expr::K_PackElement: {
    const auto *P = cast<PackElementExpr>(E);
    header("PackElementExpr", E->getLoc()) << ' ' << P->getIndex();
    exprType(E) << '\n';
    Indent I(*this);
    // The pattern as it is for this element.
    const BodyInfo *Outer = Info;
    Info = P->getInfo();
    dump(P->getPattern());
    Info = Outer;
    return;
  }
  case Expr::K_PackIndex: {
    const auto *X = cast<PackIndexExpr>(E);
    header("PackIndexExpr", E->getLoc());
    exprType(E) << '\n';
    Indent I(*this);
    dump(X->getPack());
    dump(X->getIndex());
    return;
  }
  case Expr::K_SizeofPack:
    header("SizeofPackExpr", E->getLoc())
        << ' ' << cast<SizeofPackExpr>(E)->getName();
    exprType(E) << '\n';
    return;
  case Expr::K_Fold: {
    const auto *F = cast<FoldExpr>(E);
    header("FoldExpr", E->getLoc())
        << " '" << (F->getOp() ? getSpelling(*F->getOp()) : ",") << "' "
        << (F->isPackOnLeft() ? "pack-left" : "pack-right");
    exprType(E) << '\n';
    Indent I(*this);
    // Checked: what it was written out as.
    if (Info && Info->hasExpansion(E)) {
      for (const Expr *Element : Info->expansionOf(E))
        dump(Element);
      return;
    }
    dump(F->getPattern());
    if (F->getInit())
      dump(F->getInit());
    return;
  }
  case Expr::K_Enumerator: {
    const auto *N = cast<EnumeratorExpr>(E);
    header("EnumeratorExpr", E->getLoc()) << ' ';
    printTypeRepr(N->getTypeRepr(), OS);
    OS << "::" << N->getName();
    exprType(E) << '\n';
    return;
  }
  case Expr::K_TypeTrait: {
    const auto *T = cast<TypeTraitExpr>(E);
    header("TypeTraitExpr", E->getLoc()) << ' ' << getSpelling(T->getTrait());
    for (const TypeRepr *Type : T->getTypes())
      type(Type);
    if (Info && Info->get(E).Ty)
      OS << " = " << Info->valueOf(T);
    exprType(E) << '\n';
    return;
  }
  case Expr::K_BuiltinCall: {
    const auto *B = cast<BuiltinCallExpr>(E);
    header("BuiltinCallExpr", E->getLoc())
        << ' ' << getBuiltinName(B->getFn());
    exprType(E) << '\n';
    Indent I(*this);
    // Once checked, the values a new object is created from are the
    // arguments of the initializer.
    if (const Expr *Init = Info ? Info->builtinOf(B).Init : nullptr) {
      dump(B->getArgs()[0]);
      dump(Init);
    } else {
      for (const Expr *Arg : B->getArgs())
        dump(Arg);
    }
    return;
  }
  }
}

} // namespace

void kern::dumpAST(const TranslationUnit &TU, const llvm::SourceMgr &SM,
                   llvm::raw_ostream &OS) {
  Dumper(SM, OS).dump(TU);
}
