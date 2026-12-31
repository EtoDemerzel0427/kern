// What TypedChecker says when a call or a conversion does not work out.
//
// Nothing is decided here. The checker answers with what it found
// (Choice, Conversion), and these functions only read that and put it in
// words, asking again for the few details nobody needs otherwise.

#include "sema/TypedChecker.h"

#include "ast/ASTContext.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

namespace {

std::string quoted(QualType T) {
  return "'" + toString(T.withoutConst()) + "'";
}

std::string counted(size_t N, const char *Of) {
  return std::to_string(N) + " " + Of + (N == 1 ? "" : "s");
}

/// The advice after the ';' fits a name with a single template only.
std::string withoutAdvice(llvm::StringRef Message) {
  return Message.split(';').first.str();
}

bool isNumeric(QualType T) {
  return T->isArithmetic() || T->isBool() || T->isChar();
}

} // namespace

//===----------------------------------------------------------------------===//
// Where a call is, and what it is called
//===----------------------------------------------------------------------===//

TypedChecker::Places TypedChecker::placesOf(const Candidates &C) {
  Expr *E = C.Site;
  Places P;
  P.Loc = P.Name = E->getLoc();
  P.Range = P.NameRange = P.Object = E->getRange();
  switch (C.As) {
  case Candidates::Constructor:
    break;
  case Candidates::Operator:
    if (auto *B = dyn_cast<BinaryExpr>(E)) {
      P.Loc = B->getOpLoc();
      P.Object = B->getLHS()->getRange();
    } else if (auto *U = dyn_cast<UnaryExpr>(E)) {
      P.Loc = U->getOpLoc();
      P.Object = U->getOperand()->getRange();
    } else if (auto *I = dyn_cast<SubscriptExpr>(E)) {
      P.Loc = I->getLBracketLoc();
      P.Object = I->getBase()->getRange();
    }
    P.Name = P.Loc;
    break;
  case Candidates::Function:
  case Candidates::Object: {
    Expr *Callee = withoutParens(cast<CallExpr>(E)->getCallee());
    P.Name = Callee->getLoc();
    P.NameRange = P.Object = Callee->getRange();
    if (C.As == Candidates::Object)
      break;
    if (auto *M = dyn_cast<MemberExpr>(Callee)) {
      P.Name = M->getNameLoc();
      P.NameRange = M->getNameRange();
      P.Object = M->getBase()->getRange();
    } else if (auto *Q = dyn_cast<EnumeratorExpr>(Callee)) {
      P.Name = Q->getNameLoc();
    }
    break;
  }
  }
  return P;
}

std::string TypedChecker::nameOf(const Candidates &C) {
  std::string Before;
  if (C.As == Candidates::Function) {
    Expr *Callee = withoutParens(cast<CallExpr>(C.Site)->getCallee());
    if (auto *Ref = dyn_cast<DeclRefExpr>(Callee);
        Ref && !Ref->getQualifier().empty())
      Before = Ref->getQualifier().str() + "::";
    else if (auto *Q = dyn_cast<EnumeratorExpr>(Callee))
      Before = toString(S.resolveType(Q->getTypeRepr()).withoutConst()) + "::";
  }
  return "'" + Before + C.Name.str() + "'";
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

/// A call that failed, in words.
struct TypedChecker::CallReport {
  TypedChecker &T;
  Sema &S;
  const Candidates &C;
  const Choice &Failed;
  const Operands &Args;
  Places At = placesOf(C);
  std::string Name = T.nameOf(C);
  bool IsOperator = C.As == Candidates::Operator;
  /// Those that came furthest: the ones that may have been meant.
  llvm::SmallVector<const Candidate *, 4> Closest;

  CallReport(TypedChecker &T, const Candidates &C, const Choice &Failed,
             const Operands &Args)
      : T(T), S(T.S), C(C), Failed(Failed), Args(Args) {
    // One that is written the same either way is named once.
    auto Seen = [&](const Candidate &F) {
      return F.Reversed && llvm::any_of(Closest, [&](const Candidate *Other) {
               return Other->F == F.F;
             });
    };
    for (const Candidate &F : Failed.All)
      if (F.Reached == Failed.Reached && !Seen(F))
        Closest.push_back(&F);
  }

  void say();

  // The errors.
  void ambiguous();
  void noConstructor();
  void noOperator();
  void notExported();
  void noTemplate();
  void oneTemplate();
  void constraint();
  void count();
  void object(const std::string &Why);
  void arguments();
  bool operands();
  void nothingFits();
  bool elements();

  // The notes after them.
  using Detail = llvm::function_ref<std::string(const Candidate &)>;
  void noteCandidates(Detail Of = nullptr);
  void noteOthers();
  void noteTemplates();
  void noteHidden();
  /// The one that is to blame.
  void noteFirst() {
    S.note(Closest[0]->F->getNameLoc(), Name + " is declared here");
  }

  std::string takes(const FunctionDecl *F);
  std::string misfit(const Candidate &F);
  std::string whyNoObject();
};

void TypedChecker::explain(const Candidates &C, const Choice &Failed,
                           const Operands &Args) {
  CallReport(*this, C, Failed, Args).say();
  if (!C.Refused.empty())
    noteWholeRange(C, C.Refused[0].first, Args);
}

void TypedChecker::noteWholeRange(const Candidates &C, const TemplateDecl *T,
                                  const Operands &Args) {
  if (C.Made || C.HasObject || C.As == Candidates::Operator ||
      !T->getModule() || T->getModule()->getNamespace() != "std")
    return;
  // What the name of the range is in a call of Name on it.
  auto RangeOf = [](const Operand &O, llvm::StringRef Name) -> llvm::StringRef {
    const auto *Call = llvm::dyn_cast_if_present<CallExpr>(O.Syntax);
    const auto *M = Call ? dyn_cast<MemberExpr>(Call->getCallee()) : nullptr;
    if (!M || M->getName() != Name || M->isArrow() || !Call->getArgs().empty())
      return {};
    llvm::SMRange R = M->getBase()->getRange();
    return {R.Start.getPointer(),
            size_t(R.End.getPointer() - R.Start.getPointer())};
  };
  for (size_t I = 0; I + 1 < Args.size(); ++I) {
    llvm::StringRef Range = RangeOf(Args[I], "begin");
    if (Range.empty() || Range != RangeOf(Args[I + 1], "end"))
      continue;
    return S.note(Args[I].Syntax->getLoc(),
                  "the algorithms of Kern take the range itself, not two "
                  "iterators; write '" +
                      Range.str() + "' for these two arguments");
  }
}

void TypedChecker::CallReport::say() {
  if (Failed.K == Choice::Ambiguous)
    return ambiguous();
  if (elements())
    return;
  if (C.Made && C.Templates.empty() &&
      (Failed.All.empty() || Failed.Reached == Stage::Count))
    return noConstructor();
  if (Failed.All.empty()) {
    if (C.Hidden)
      return notExported();
    if (C.Scope && C.TemplatesOnly && C.Templates.empty())
      return noTemplate();
    if (!IsOperator && !C.Made && C.NumClosest == 1)
      return oneTemplate();
    IsOperator ? noOperator() : nothingFits();
    return noteOthers();
  }
  switch (Failed.Reached) {
  case Stage::Broken: // reported where it is declared
    return;
  case Stage::Unasked: // compare() goes on with those as if they were asked
    llvm_unreachable("a call that stopped at an argument");
  case Stage::Constraint:
    return constraint();
  case Stage::Count:
    return count();
  case Stage::NeedsObject:
    return object(
        " here: it is not static, so it is called on an object, and " +
        whyNoObject());
  case Stage::ConstObject:
    return object(C.OnThis ? " from the const member function '" +
                                 S.CurFunction->getName().str() +
                                 "' because " + Name + " is not const"
                           : " on a const object because it is not a const "
                             "member function");
  case Stage::Qualifier:
    return object(Closest[0]->F->getRefQualifier() ==
                          FunctionDecl::RefQualifier::RValue
                      ? " on an object that is still in use, because it is "
                        "declared '&&'; give the object up with 'std::move' "
                        "if that is meant"
                  : Closest[0]->F->getRefQualifier() ==
                          FunctionDecl::RefQualifier::LValue
                      ? " on a temporary, because it is declared '&'"
                      : " on a temporary: the value would be lost with it");
  case Stage::Literal:
  case Stage::Arguments:
  case Stage::Fits:
    return arguments();
  }
}

void TypedChecker::CallReport::ambiguous() {
  std::string Msg =
      IsOperator ? "this use of operator '" + C.Name.substr(8).str() +
                       "' is ambiguous: more than one " + Name +
                       " fits equally well"
      : C.Made   ? "this call to a constructor of " + Name +
                     " is ambiguous: more than one fits equally well"
                 : "this call to " + Name +
                     " is ambiguous: more than one overload fits equally well";
  S.error(At.Loc, Msg, At.Range);
  noteCandidates();
  noteOthers();
}

void TypedChecker::CallReport::nothingFits() {
  S.error(At.Loc,
          IsOperator ? "no " + Name + " accepts these operands"
          : C.Made   ? "no constructor of " + Name + " accepts these arguments"
                     : "no overload of " + Name + " accepts these arguments",
          At.Range);
}

void TypedChecker::CallReport::notExported() {
  S.error(At.Name,
          Name + " is not exported from " +
              (C.Hidden->getModule()->isRoot()
                   ? "the root module"
                   : "module '" + C.Hidden->getModule()->getName() + "'") +
              "; only declarations marked 'export' can be used from another "
              "module",
          At.NameRange);
  S.note(C.Hidden->getNameLoc(), Name + " is declared here");
}

void TypedChecker::CallReport::noTemplate() {
  S.error(At.Name,
          "'" + C.Name + "' is not a member template of '" +
              C.Scope->getQualifiedName() +
              "', so it takes no template arguments",
          At.NameRange);
  if (const FunctionDecl *M = C.Scope->findMethod(C.Name))
    S.note(M->getNameLoc(), "'" + C.Name + "' is declared here");
}

/// All are templates, and one takes this many arguments and got further
/// than any other that does: that is the one that was meant, so what is
/// wrong with it is what is wrong.
void TypedChecker::CallReport::oneTemplate() {
  const auto &[Meant, Why] = C.Refused[C.LastClosest];
  S.error(At.Loc, "cannot call " + Name + ": " + Why, At.Range);
  S.note(Meant->getNameLoc(),
         C.NumMeant == 1
             ? "this " + Name + " is the one that takes " +
                   counted(Args.size() - C.HasObject, "argument")
             : "of the declarations of " + Name + ", this one comes closest");
}

void TypedChecker::CallReport::constraint() {
  // One for "const K&" and one for "K&&" are refused for the same reason.
  std::string Why = T.whyRefused(Closest[0]->F);
  if (llvm::all_of(Closest, [&](const Candidate *Other) {
        return Other == Closest[0] || T.whyRefused(Other->F) == Why;
      })) {
    S.error(At.Loc,
            Name + " cannot be called: its constraint is not satisfied: " + Why,
            At.Range);
    noteFirst();
    return noteTemplates();
  }
  S.error(At.Loc,
          Name + " cannot be called: the constraint of none of its overloads "
                 "is satisfied",
          At.Range);
  noteOthers();
}

void TypedChecker::CallReport::count() {
  if (IsOperator) {
    nothingFits();
    noteCandidates();
    return noteOthers();
  }
  // The object is not counted as one, whichever way it is passed.
  size_t Given = Args.size() - C.HasObject;
  if (Closest.size() == 1) {
    S.error(At.Loc,
            Name + " takes " + takes(Closest[0]->F) + ", but " +
                std::to_string(Given) + (Given == 1 ? " was" : " were") +
                " given",
            At.Range);
    noteFirst();
    return noteHidden();
  }
  if (C.Refused.empty())
    S.error(At.Loc,
            "no overload of " + Name + " takes " + counted(Given, "argument"),
            At.Range);
  else // a template that was left out may take this many
    nothingFits();
  noteCandidates([&](const Candidate &F) { return "it takes " + takes(F.F); });
  noteOthers();
  noteHidden();
}

/// It cannot be called on the object there is.
void TypedChecker::CallReport::object(const std::string &Why) {
  S.error(At.Name, "cannot call " + Name + Why, At.Object);
  noteFirst();
}

/// One template takes these operands but for its constraint, or no
/// operator has to do with either of them.
bool TypedChecker::CallReport::operands() {
  if (C.NumClosest == 1 && (C.Closest == Sema::DeductionFailure::Constraint ||
                            C.Closest == Sema::DeductionFailure::Kind)) {
    const auto &[Meant, Why] = C.Refused[C.LastClosest];
    S.error(At.Loc, "no " + Name + " accepts these operands: " + Why, At.Range);
    S.note(Meant->getNameLoc(),
           "this " + Name + " is the one that comes closest");
    return true;
  }
  if (llvm::any_of(Closest, [](const Candidate *F) {
        return llvm::any_of(F->Fit,
                            [](const Conversion &C) { return bool(C); });
      }))
    return false;
  // "v | std::views::filter"
  for (const Operand &O : Args)
    if (O.K == Operand::Functions) {
      S.error(O.Syntax->getLoc(),
              "this is the name of a function, which is not called: write "
              "its arguments behind it, '(...)'",
              O.Syntax->getRange());
      return true;
    }
  if (!C.Refused.empty())
    return false;
  noOperator();
  return true;
}

void TypedChecker::CallReport::arguments() {
  if (IsOperator && operands())
    return;
  nothingFits();
  noteCandidates([&](const Candidate &F) { return misfit(F); });
  noteOthers();
  noteHidden();
}

void TypedChecker::CallReport::noteCandidates(Detail Of) {
  for (const Candidate *F : Closest)
    S.note(F->F->getNameLoc(),
           (F->Reversed ? "candidate, with the operands turned round: '"
                        : "candidate: '") +
               describeFunction(F->F) + "'" + (Of ? ": " + Of(*F) : ""));
}

void TypedChecker::CallReport::noteOthers() {
  for (const Candidate &F : Failed.All)
    if (F.Reached == Stage::Constraint)
      S.note(F.F->getNameLoc(),
             std::string(F.F->isConstructor() ? "this constructor"
                                              : "this member function") +
                 " is not a candidate: its constraint is not satisfied: " +
                 T.whyRefused(F.F));
  noteTemplates();
}

void TypedChecker::CallReport::noteTemplates() {
  for (const auto &[Template, Why] : C.Refused)
    S.note(Template->getNameLoc(),
           "this template is not a candidate: " + withoutAdvice(Why));
}

/// A function of a base that takes this many arguments and is not looked
/// at: the class declares the name itself, which hides it.
void TypedChecker::CallReport::noteHidden() {
  if (!C.Scope || C.Made || C.Name == "operator=")
    return;
  for (const FieldDecl *Base : C.Scope->getBaseFields()) {
    const RecordDecl *B = RecordDecl::classOf(Base);
    if (!B)
      continue;
    llvm::SmallVector<FunctionDecl *, 4> Functions;
    S.collectMethods(B, C.Name, Functions);
    for (const FunctionDecl *F : Functions) {
      size_t Given = Args.size() - C.HasObject + F->isExplicitObject();
      if (Given < F->getMinArgs() || Given > F->getParams().size() ||
          llvm::any_of(Failed.All,
                       [&](const Candidate &Seen) { return Seen.F == F; }))
        continue;
      std::string From = F->getParent()->getName().str() + "::" + C.Name.str();
      return S.note(F->getNameLoc(),
                    "'" + From + "' is not looked at: '" +
                        C.Scope->getName().str() + "' declares '" +
                        C.Name.str() + "' itself, which hides it; 'using " +
                        From + ";' in '" + C.Scope->getName().str() +
                        "' brings it in");
    }
  }
}

std::string TypedChecker::CallReport::takes(const FunctionDecl *F) {
  size_t Most = F->getParams().size() - C.Markers - F->isExplicitObject();
  size_t Least =
      std::min<size_t>(F->getMinArgs() - F->isExplicitObject(), Most);
  if (F->isVariadic())
    return "at least " + counted(Least, "argument");
  return (Least != Most ? std::to_string(Least) + " to " : "") +
         counted(Most, "argument");
}

/// The first argument F does not take.
std::string TypedChecker::CallReport::misfit(const Candidate &F) {
  size_t I = 0;
  while (F.Fit[I])
    ++I;
  std::string Which = IsOperator ? "operand " + std::to_string(I + 1)
                      : C.HasObject && I == 0
                          ? "the object"
                          : "argument " + std::to_string(I + 1 - C.HasObject);
  return Which +
         (Args[I].Plain ? " is an integer literal"
          : Args[I].K == Operand::Functions
              ? " is the name of several functions"
              : " has type " + quoted(Args[I].type())) +
         ", which does not convert to '" + toString(C.paramOf(F, I)) + "'";
}

void TypedChecker::CallReport::noConstructor() {
  size_t Given = Args.size();
  const RecordDecl *R = C.Made;
  if (llvm::any_of(Failed.All, [](const Candidate &F) {
        return F.Reached == Stage::Broken;
      }))
    return; // the missing one was reported
  Expr *E = C.Site;
  S.error(E->getLoc(),
          Given == 0 ? "'" + R->getName() + "' has no default constructor; it "
                       "must be created with arguments"
                     : "'" + R->getName() + "' has no constructor taking " +
                           counted(Given, "argument"),
          E->getRange());
  bool Declares = false;
  for (const FunctionDecl *F : R->getUsableConstructors())
    if (!F->isImplicit()) {
      Declares = true;
      S.note(F->getNameLoc(), "candidate: '" + describeFunction(F) + "'");
    }
  std::string Class = toString(R->getType());
  if (Given && S.takesList(R->getType()))
    S.note(E->getLoc(), "for a '" + Class + "' of these elements write '" +
                            Class + "{{...}}' or 'x = {...}'");
  if (R->hasVirtualBases() && !Declares)
    S.note(R->getNameLoc(),
           "'" + R->getName() + "' has a virtual base, so it is not an "
           "aggregate: its members are not given one by one, and only "
           "constructors make its objects (spec §5.7)");
}

bool TypedChecker::areElements(const Candidates &C, const Operands &Args) {
  if (!C.Made || Args.empty() || !isa<InitListExpr>(C.Site) ||
      cast<InitListExpr>(C.Site)->isParenthesized())
    return false;
  QualType Element;
  for (const FunctionDecl *F : C.Made->getUsableConstructors())
    if (QualType T = S.listConstructorElement(F))
      Element = T.withoutConst();
  return Element && llvm::all_of(Args, [&](const Operand &O) {
           return O.Plain ? Element->isArithmetic()
                          : O.K == Operand::Typed && bool(convert(O, Element));
         });
}

bool TypedChecker::CallReport::elements() {
  if (!T.areElements(C, Args))
    return false;
  bool One = Args.size() == 1;
  S.error(C.Site->getLoc(),
          "'T{...}' calls a constructor, and '" + C.Made->getName() +
              "' has none that takes " + (One ? "this value" : "these values") +
              "; if " + (One ? "it is an element" : "they are elements") +
              ", write 'T x = {...}' or 'T{{...}}'",
          C.Site->getRange());
  return true;
}

/// There is no operator function of the name at all.
void TypedChecker::CallReport::noOperator() {
  llvm::SMRange First = Args[0].Syntax->getRange();
  if (isa<SubscriptExpr>(C.Site)) {
    S.error(Args[0].Syntax->getLoc(),
            "cannot index a value of type " + quoted(Args[0].type()) + ": '" +
                Args[0].type()->getRecordDecl()->getName() +
                "' has no 'operator[]'",
            First);
    return;
  }
  auto TypeOf = [&](const Operand &O) {
    return quoted(O.type() ? O.type() : T.Ctx.getInt32Type());
  };
  llvm::StringRef Asked = C.Name.substr(8);
  llvm::StringRef Written = Asked;
  if (auto *B = dyn_cast<BinaryExpr>(C.Site);
      B && Asked == "<=>") // "a < b" asks for it
    Written = getSpelling(B->getOp());
  std::string Msg = "operator '" + Written.str() + "' cannot be applied to " +
                    TypeOf(Args[0]);
  if (Args.size() == 1)
    return S.error(At.Loc, Msg + ": no '" + C.Name + "' is declared for it",
                   First);
  Msg += " and " + TypeOf(Args[1]) + ": ";
  // "(a <=> b) < 0", as in C++.
  if (QualType Ord = Args[0].type();
      Written != Asked && Ord && Ord->isEnum() &&
      Ord->getEnumDecl()->getName().ends_with("_ordering")) {
    llvm::StringRef Fn = llvm::StringSwitch<llvm::StringRef>(Written)
                             .Case("<", "is_lt")
                             .Case("<=", "is_lteq")
                             .Case(">", "is_gt")
                             .Default("is_gteq");
    S.error(At.Loc, Msg + "write 'std::" + Fn + "(...)'",
            {First, Args[1].Syntax->getRange()});
    return;
  }
  Msg += Written == Asked ? "no '" + C.Name.str() + "' is declared for them"
                          : "'" + Written.str() + "' is worked out from '" +
                                C.Name.str() +
                                "', and none is declared for them";
  S.error(At.Loc, Msg, {First, Args[1].Syntax->getRange()});
}

std::string TypedChecker::CallReport::whyNoObject() {
  const RecordDecl *Here = S.implicitObjectClass();
  bool Qualified =
      isa<EnumeratorExpr>(withoutParens(cast<CallExpr>(C.Site)->getCallee()));
  if (Qualified && !S.inStaticMember() && S.currentClosure() && Here &&
      Here->derivesFrom(C.StaticOnly))
    return "the lambda does not capture 'this'";
  if (Qualified)
    return "the code here has no 'this' of '" + C.StaticOnly->getName().str() +
           "'";
  if (S.inStaticMember())
    return S.noThisFunction().str() + " has none";
  if (Here && Here != C.StaticOnly)
    return "'" + Here->getName().str() + "' is not a '" +
           C.StaticOnly->getName().str() + "' and has no 'this' of one";
  return "the lambda does not capture 'this'";
}

/// "= {a, b}" that makes no T: none of the constructors that take a list
/// takes this one, or several do.
void TypedChecker::explainList(QualType T, InitListExpr *E,
                               llvm::ArrayRef<const FunctionDecl *> Closest,
                               bool Ambiguous) {
  std::string Name = quoted(T);
  auto Say = [&](const std::string &Msg) {
    S.error(E->getLoc(), Msg, E->getRange());
  };
  if (Closest.empty())
    return Say(T->isRecord()
                   ? Name + " has no constructor that takes a "
                            "'std::initializer_list', which is the only kind "
                            "'= {...}' calls (spec §3.2); write 'x{...}' to "
                            "call another constructor, or to give the members "
                            "of a class without constructors their values"
                   : "a value of type " + Name + " is not created from a list; "
                     "write '= value'");
  if (Closest.size() == 1) {
    Say("the constructor of " + Name + " that takes a "
        "'std::initializer_list' cannot be called: its constraint is not "
        "satisfied: " + whyRefused(Closest[0]));
    S.note(Closest[0]->getNameLoc(), "it is declared here");
    return;
  }
  Say(Ambiguous ? "this list fits more than one constructor of " + Name +
                      " that takes a 'std::initializer_list' equally well"
                : "no constructor of " + Name + " that takes a "
                  "'std::initializer_list' accepts these elements");
  for (const FunctionDecl *F : Closest)
    S.note(F->getNameLoc(), "candidate: '" + describeFunction(F) + "'");
}

/// The name of several functions, where Want does not say which.
void TypedChecker::explainFunctions(const Operand &O, QualType Want,
                                    bool Ambiguous) {
  Expr *E = O.Syntax;
  const FunctionNames &Names = *O.Names;
  auto *Ref = dyn_cast<DeclRefExpr>(E);
  std::string Name =
      Ref ? Ref->getName().str() : cast<EnumeratorExpr>(E)->getName().str();
  std::string Say = "by giving the pointer a type: 'using Fn = "
                    "R(*)(Args...); Fn p = " +
                    Name + ";'";
  size_t Count = Names.Functions.size() + Names.Templates.size();
  std::string Message;
  if (Want && Want->isFunctionPointer()) {
    std::string T = "'" + toString(Want->getPointee().withoutConst()) + "'";
    Message = Ambiguous ? "more than one '" + Name + "' has the type " + T +
                              ", and none of them is the most specialized"
              : Count == 1
                  ? "the template '" + Name + "' makes no function of type " + T
                  : "no overload of '" + Name + "' has the type " + T;
  } else if (Count != 1) {
    Message = "'" + Name + "' names " + std::to_string(Count) +
              " overloaded functions; say which one " + Say;
  } else {
    Message = "'" + Name +
              "' is a function template; say which function of "
              "it is meant with its template arguments, '" +
              Name + "<...>', or " + Say;
  }
  S.error(E->getLoc(), Message, E->getRange());
  for (const FunctionDecl *F : Names.Functions)
    S.note(F->getNameLoc(),
           "candidate: '" + toString(S.functionTypeOf(F)) + "'");
  for (const TemplateDecl *T : Names.Templates)
    S.note(T->getNameLoc(),
           Count == 1 ? "'" + T->getName() + "' is declared here"
                      : "candidate: the template '" + T->getName() + "'");
}

std::string TypedChecker::whyRefused(const FunctionDecl *F) {
  std::string Why;
  S.checkMemberConstraint(F, &Why);
  return Why;
}

//===----------------------------------------------------------------------===//
// Conversions
//===----------------------------------------------------------------------===//

void TypedChecker::explain(const Operand &From, const Conversion &C,
                           ConversionSite Site) {
  QualType To = C.To;
  if (To->isReference()) {
    if (explainReference(From, To))
      return;
    // What was missing is a value for the temporary it would refer to.
    To = To->getReferent();
  }
  std::string F = quoted(From.type()), T = quoted(To);
  llvm::SMLoc Loc = From.Syntax->getLoc();
  llvm::SMRange Range = From.Syntax->getRange();
  if (slices(From, To))
    return S.error(Loc, "a " + F + " is not converted to its base class " + T +
                            " implicitly: the copy would keep only the " + T +
                            " part of it; write '" +
                            toString(To.withoutConst()) +
                            "{...}' if that is what is meant, or use a "
                            "reference",
                   Range);
  if (C.K == Conversion::Ambiguous)
    return S.error(Loc, "converting " + F + " to " + T + " is ambiguous: more "
                        "than one 'implicit' constructor or conversion "
                        "operator does it equally well; write the conversion "
                        "out",
                   Range);
  std::string Msg;
  switch (Site) {
  case ConversionSite::Initialization:
    Msg = "cannot initialize a variable of type " + T +
          " with a value of type " + F;
    break;
  case ConversionSite::Enumerator:
    Msg = "the value of a name of an enum is an integer, and a value of type " +
          F + " does not convert to " + T;
    break;
  case ConversionSite::Assignment:
    Msg = "cannot assign a value of type " + F + " to an object of type " + T;
    break;
  case ConversionSite::Argument:
    Msg = "cannot pass a value of type " + F + " to a parameter of type " + T;
    break;
  case ConversionSite::Return:
    Msg = "cannot return a value of type " + F + " from a function returning " +
          T;
    break;
  }
  if (std::string Advice = adviceFor(From, To); !Advice.empty())
    Msg += "; " + Advice;

  // Asked for before the error, since looking may report something itself.
  std::vector<std::pair<const TemplateDecl *, std::string>> Refused;
  if (To->isRecord())
    for (const TemplateDecl *CT :
         To->getRecordDecl()->getUsableConstructorTemplates()) {
      const auto *Ctor = cast<FunctionDecl>(CT->getPattern());
      if (!Ctor->isConverting() || !Ctor->takesOneArgument())
        continue;
      Sema::TemplateCall Call;
      Call.NameLoc = Call.Loc = Loc;
      Call.NameRange = Call.Range = Range;
      Call.Args = From;
      llvm::SmallVector<TemplateArg, 2> Deduced;
      Sema::DeductionFailure Failure;
      if (!S.findCallTemplateArgs(CT, Call, /*Quiet=*/true, Deduced, Failure) &&
          !Failure.Reported && !Failure.Message.empty())
        Refused.push_back({CT, withoutAdvice(Failure.Message)});
    }
  S.error(Loc, Msg, Range);
  for (const auto &[CT, Why] : Refused)
    S.note(CT->getNameLoc(),
           "the constructor template is not a candidate: " + Why);
}

/// Why the reference To cannot refer to From itself. False if that is not
/// what it was to do: it takes a temporary made from From as well.
bool TypedChecker::explainReference(const Operand &From, QualType To) {
  QualType Ty = From.type(), Referent = To->getReferent();
  bool Related = Ty.getType() == Referent.getType() ||
                 Sema::baseDistance(Ty, Referent) > 0;
  bool Takes = To->isRValueReference() || Referent.isConst();
  // "T&& r = o;" where o gives out a T that is still in use.
  bool InUse = !Related && To->isRValueReference() && !Referent.isConst() &&
               findReferenceFunction(From, Referent.withConst());
  if (!Related && Takes && !InUse)
    return false;
  std::string Why;
  if (InUse)
    Why = "what the conversion operator of " + quoted(Ty) +
          " gives: a reference to an object that is still in use";
  else if (To->isRValueReference() && From.isLValue())
    Why = "an object that is still in use; write 'std::move(...)' to give its "
          "value up";
  else if (!To->isRValueReference() && !From.isLValue())
    Why = "a temporary value; it needs an object to refer to. Use '" +
          toString(Ctx.getReferenceType(Referent.withConst())) +
          "' to accept temporaries";
  else if (Related)
    Why = "a const object; that would allow modifying it";
  else
    Why = "an object of type " + quoted(Ty) + "; the types must be the same";
  S.error(From.Syntax->getLoc(),
          "cannot bind a reference of type '" + toString(To) + "' to " + Why,
          From.Syntax->getRange());
  return true;
}

/// How to get a To from From after all, or why there is no way. Empty if
/// there is nothing to say.
std::string TypedChecker::adviceFor(const Operand &From, QualType To) {
  QualType Ty = From.type();
  std::string F = quoted(Ty), T = quoted(To);
  std::string Bare = toString(To.withoutConst());
  if (To->isRecord()) {
    if (hasExplicitConstructor(From, To->getRecordDecl()))
      return T + " has a constructor that takes this value, but it is not "
                 "marked 'implicit', so write '" + Bare + "{...}'";
    if (needsName(From, To->getRecordDecl()))
      return T + " is made from a " + F + " only if it has a name, and this "
                 "one is a temporary; store it in a variable first";
    return "";
  }
  if (const auto *Text = dyn_cast<StringLiteral>(From.Syntax);
      Text && !Text->isCString() && To->isPointer() &&
      To->getPointee()->isChar())
    return "a string literal is a 'std::string_view', whose characters do not "
           "end with a '\\0'; write c\"...\" for a C string";
  if (Ty->isRecord() && To->isPointer() && To->getPointee()->isChar()) {
    llvm::StringRef Name = Sema::nameInStd(Ty->getRecordDecl());
    if (Name == "string")
      return "write '.c_str()' for a C string";
    if (Name == "string_view")
      return "its characters do not end with a '\\0'; a 'std::string' made "
             "from it has a 'c_str()'";
  }
  if (Ty->isRecord()) {
    const RecordDecl *R = Ty->getRecordDecl();
    if (R->isClosure() && To->isFunctionPointer()) {
      if (!R->getFields().empty())
        return "only a lambda that captures nothing converts to a pointer to "
               "a function";
      if (!R->getMemberTemplates().empty())
        return "no instance of its 'operator()' has that type";
      for (const FunctionDecl *M : R->getMethods())
        if (M->isClosureConversion() && M->getReturnType())
          return "the lambda converts to '" + toString(M->getReturnType()) +
                 "'";
    }
    bool Ambiguous = false;
    if (findFunction(From, To, AnyFunctions, Ambiguous))
      return F + " has a conversion operator for this, but it is not marked "
                 "'implicit', so write '" + Bare + "(...)'";
    return "";
  }
  if (To->isEnum() && Ty->isInteger())
    return "a number becomes a value of an enum only when that is written "
           "out: '" + Bare + "(...)'";
  // "double d = n;": an int32_t fits, but the rule is by kind (§4.2).
  if ((Ty->isInteger() && To->isFloating()) ||
      (Ty->isFloating() && To->isInteger()))
    return std::string("integers and floating-point numbers never convert "
                       "implicitly") +
           (Ty->isInteger() ? ", even where every value fits" : "") +
           ", so write this one out: '" + Bare + "(...)'";
  if (isNumeric(Ty) && isNumeric(To))
    return "only conversions that keep every value happen implicitly, so "
           "write this one out: '" + Bare + "(...)'";
  return "";
}

/// Whether R has a constructor that takes From but has to be asked for.
bool TypedChecker::hasExplicitConstructor(const Operand &From,
                                          const RecordDecl *R) {
  auto Takes = [&](const FunctionDecl *F) {
    return F && !F->isConverting() && F->takesOneArgument() &&
           F->getReturnType() &&
           convert(From, F->getParams()[0]->getType(), NoFunctions);
  };
  if (llvm::any_of(R->getUsableConstructors(), Takes))
    return true;
  return llvm::any_of(R->getUsableConstructorTemplates(),
                      [&](const TemplateDecl *T) {
                        if (cast<FunctionDecl>(T->getPattern())->isConverting())
                          return false;
                        return Takes(S.deduceConversion(T, From));
                      });
}

/// "std::span<int32_t> s = make_vector();": "span(R&& range)" requires
/// that R be "X&", an object with a name, and From is a temporary.
bool TypedChecker::needsName(const Operand &From, const RecordDecl *R) {
  if (From.isLValue() || !From.isRecord())
    return false;
  return llvm::any_of(
      R->getUsableConstructorTemplates(), [&](const TemplateDecl *T) {
        const auto *Ctor = cast<FunctionDecl>(T->getPattern());
        if (!Ctor->isConverting() || T->getParams().size() != 1 ||
            !Ctor->takesOneArgument())
          return false;
        const auto *Ref = llvm::dyn_cast_or_null<ReferenceTypeRepr>(
            Ctor->getParams()[0]->getTypeRepr());
        const auto *Named = Ref && Ref->isRValue()
                                ? dyn_cast<NamedTypeRepr>(Ref->getReferent())
                                : nullptr;
        if (!Named || Named->isConst() || Named->hasTemplateArgs() ||
            Named->getName() != T->getParams()[0].Name)
          return false;
        auto Accepts = [&](QualType Ty) {
          return S.checkTemplateConstraint(T, {TemplateArg(Ty)}, nullptr);
        };
        return !Accepts(From.type()) &&
               Accepts(Ctx.getReferenceType(From.type(), false));
      });
}
