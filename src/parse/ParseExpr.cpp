#include "ast/ASTContext.h"
#include "parse/Parser.h"
#include "basic/Diagnostic.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/ADT/SmallVector.h"
#include <optional>

using namespace kern;

// Expression grammar, lowest precedence first. It follows C++ except that
// there is no comma operator (spec §7.1).
//
//   expression:  assignment
//   assignment:  binary
//                binary '?' expression ':' assignment
//                binary assignment-op assignment
//   binary:      unary (binary-op unary)*      -- see the precedence table
//   unary:       prefix-op unary | postfix
//   postfix:     primary ('(' args ')' | '[' expression ']' | '++' | '--')*
//   primary:     literal | name | '(' expression ')' | cast

namespace {

struct BinaryOpInfo {
  BinaryOp Op;
  unsigned Prec; // higher binds tighter
};

} // namespace

// The C++ precedence of the left-associative binary operators. Note that <=>
// sits between the shifts and the relational operators.
static std::optional<BinaryOpInfo> getBinaryOpInfo(tok::TokenKind Kind) {
  switch (Kind) {
  case tok::pipepipe:
    return BinaryOpInfo{BinaryOp::LogicalOr, 1};
  case tok::ampamp:
    return BinaryOpInfo{BinaryOp::LogicalAnd, 2};
  case tok::pipe:
    return BinaryOpInfo{BinaryOp::BitOr, 3};
  case tok::caret:
    return BinaryOpInfo{BinaryOp::BitXor, 4};
  case tok::amp:
    return BinaryOpInfo{BinaryOp::BitAnd, 5};
  case tok::equalequal:
    return BinaryOpInfo{BinaryOp::Equal, 6};
  case tok::exclaimequal:
    return BinaryOpInfo{BinaryOp::NotEqual, 6};
  case tok::less:
    return BinaryOpInfo{BinaryOp::Less, 7};
  case tok::greater:
    return BinaryOpInfo{BinaryOp::Greater, 7};
  case tok::lessequal:
    return BinaryOpInfo{BinaryOp::LessEqual, 7};
  case tok::greaterequal:
    return BinaryOpInfo{BinaryOp::GreaterEqual, 7};
  case tok::spaceship:
    return BinaryOpInfo{BinaryOp::Spaceship, 8};
  case tok::lessless:
    return BinaryOpInfo{BinaryOp::Shl, 9};
  case tok::greatergreater:
    return BinaryOpInfo{BinaryOp::Shr, 9};
  case tok::plus:
    return BinaryOpInfo{BinaryOp::Add, 10};
  case tok::minus:
    return BinaryOpInfo{BinaryOp::Sub, 10};
  case tok::star:
    return BinaryOpInfo{BinaryOp::Mul, 11};
  case tok::slash:
    return BinaryOpInfo{BinaryOp::Div, 11};
  case tok::percent:
    return BinaryOpInfo{BinaryOp::Rem, 11};
  default:
    return std::nullopt;
  }
}

static const unsigned LowestBinaryPrec = 1;

static const char *const CalledConversion =
    "a conversion operator is not called by its name; write 'T(object)' to "
    "convert an object to a T";

static std::optional<BinaryOp> getAssignmentOp(tok::TokenKind Kind) {
  switch (Kind) {
  case tok::equal:
    return BinaryOp::Assign;
  case tok::starequal:
    return BinaryOp::MulAssign;
  case tok::slashequal:
    return BinaryOp::DivAssign;
  case tok::percentequal:
    return BinaryOp::RemAssign;
  case tok::plusequal:
    return BinaryOp::AddAssign;
  case tok::minusequal:
    return BinaryOp::SubAssign;
  case tok::lesslessequal:
    return BinaryOp::ShlAssign;
  case tok::greatergreaterequal:
    return BinaryOp::ShrAssign;
  case tok::ampequal:
    return BinaryOp::AndAssign;
  case tok::caretequal:
    return BinaryOp::XorAssign;
  case tok::pipeequal:
    return BinaryOp::OrAssign;
  default:
    return std::nullopt;
  }
}

static std::optional<UnaryOp> getPrefixOp(tok::TokenKind Kind) {
  switch (Kind) {
  case tok::plus:
    return UnaryOp::Plus;
  case tok::minus:
    return UnaryOp::Minus;
  case tok::exclaim:
    return UnaryOp::LogicalNot;
  case tok::tilde:
    return UnaryOp::BitNot;
  case tok::star:
    return UnaryOp::Deref;
  case tok::amp:
    return UnaryOp::AddrOf;
  case tok::plusplus:
    return UnaryOp::PreInc;
  case tok::minusminus:
    return UnaryOp::PreDec;
  default:
    return std::nullopt;
  }
}

// A built-in type that can head a functional cast such as int64_t(x).
// 'auto' names no type of its own, so it cannot.
static std::optional<BuiltinTypeKind> getCastableBuiltin(tok::TokenKind Kind) {
  std::optional<BuiltinTypeKind> BK = getBuiltinTypeKind(Kind);
  if (BK == BuiltinTypeKind::Auto)
    return std::nullopt;
  return BK;
}

// "(int32_t)x" is a C-style cast, which Kern does not have (spec §4.3).
// "(int32_t(x))" is fine: parentheses around a functional cast. It is one
// when the type is all there is before the ')': "(Box<T>{})",
// "(sz<T>::value * ... * 1)" and "(T::k + 1)" start with a type, but are
// values.
unsigned Parser::cStyleCastLength() const {
  unsigned End = 1;
  if (peek(End).is(tok::kw_const))
    ++End;
  if (peek(End).isOneOf(tok::kw_struct, tok::kw_class, tok::kw_enum,
                        tok::kw_union))
    ++End;
  unsigned Name = getCastableBuiltin(peek(End).getKind()) ||
                          isTypeName(peek(End))
                      ? std::max(1u, typeNameLength(End))
                      : typeNameLength(End);
  if (Name == 0 || peek(End).is(tok::kw_auto))
    return 0;
  End += Name;
  auto SkipSuffix = [&] {
    while (peek(End).isOneOf(tok::star, tok::amp, tok::ampamp, tok::kw_const))
      ++End;
  };
  SkipSuffix();
  // "(int32_t(*)(int32_t))p": a pointer to a function.
  if (peek(End).is(tok::l_paren) && peek(End + 1).is(tok::star) &&
      peek(End + 2).is(tok::r_paren) && peek(End + 3).is(tok::l_paren)) {
    unsigned Depth = 0;
    End += 3;
    do {
      if (peek(End).isOneOf(tok::eof, tok::semi, tok::l_brace, tok::r_brace))
        return 0;
      Depth += peek(End).is(tok::l_paren);
      Depth -= peek(End).is(tok::r_paren);
      ++End;
    } while (Depth != 0);
  }
  return peek(End).is(tok::r_paren) ? End + 1 : 0;
}

Expr *Parser::parseCStyleCast() {
  llvm::SMLoc Start = cur().getLocation();
  unsigned Length = cStyleCastLength();
  // The last token of the type, and whether it is one of a pointer to a
  // function.
  const Token &Last = peek(Length - 2);
  bool ToFunction = Last.is(tok::r_paren) && peek(1).isNot(tok::kw_decltype);
  if (peek(Length).is(tok::l_brace))
    errorAtCur("'(T){...}' is a compound literal of C, which is not part of "
               "Kern; write 'T{...}'");
  else if (ToFunction || Last.isOneOf(tok::star, tok::amp, tok::ampamp) ||
           (Last.is(tok::kw_const) && peek(Length - 3).is(tok::star)))
    errorAtCur("C-style casts are not part of Kern; write "
               "'static_cast<T>(x)', or 'const_cast' or 'reinterpret_cast' "
               "if that is what it does");
  else
    errorAtCur("C-style casts are not part of Kern; write "
               "'static_cast<T>(x)' or 'T(x)'");
  consume();
  // Parse it anyway, so that the rest of the expression is still checked.
  // A pointer to a function, which takes a 'using' in Kern, is left out.
  TypeRepr *Type = nullptr;
  if (ToFunction) {
    for (unsigned I = 2; I < Length; ++I)
      consume();
  } else {
    // "(struct S)x", "(const struct S)x": S names the class by itself.
    if (peek(cur().is(tok::kw_const) ? 1 : 0)
            .isOneOf(tok::kw_struct, tok::kw_class, tok::kw_enum,
                     tok::kw_union)) {
      tryConsume(tok::kw_const);
      consume();
    }
    Type = parseType();
  }
  if (!expect(tok::r_paren, "to close the cast"))
    return nullptr;
  if (Type && cur().is(tok::l_brace))
    return parseInitList(Type, Start);
  Expr *Operand = parseUnary();
  if (!Operand || !Type)
    return Type ? nullptr : Operand;
  return Ctx.create<CastExpr>(CastKind::CStyle, Type, Operand,
                              rangeFrom(Start));
}

Expr *Parser::parseExpression() {
  llvm::SaveAndRestore<bool> Nested(GreaterEndsValue, false);
  return parseAssignment();
}

Expr *Parser::parseTemplateValue() {
  llvm::SaveAndRestore<bool> Ends(GreaterEndsValue, true);
  Expr *Cond = parseBinary(LowestBinaryPrec);
  if (!Cond || cur().isNot(tok::question))
    return Cond;
  // "N > 0 ? 1 : 2" is not one, but "N != 0 ? 1 : 2" is: a '?:' is a
  // constant expression, assignment is not.
  llvm::SMLoc Start = Cond->getRange().Start;
  consume();
  Expr *Then = parseTemplateValue();
  if (!Then || !expect(tok::colon, "in conditional expression"))
    return nullptr;
  Expr *Else = parseTemplateValue();
  if (!Else)
    return nullptr;
  return Ctx.create<ConditionalExpr>(Cond, Then, Else, rangeFrom(Start));
}

// Assignment and ?: are right-associative and share the lowest precedence.
// As in C++, "a ? b : c = d" parses as "a ? b : (c = d)".
Expr *Parser::parseAssignment() {
  Expr *LHS = parseBinary(LowestBinaryPrec);
  if (!LHS)
    return nullptr;
  llvm::SMLoc Start = LHS->getRange().Start;

  if (tryConsume(tok::question)) {
    Expr *Then = parseExpression();
    if (!Then)
      return nullptr;
    Then = rejectComma(Then, "a branch of '?:' is one expression");
    if (!Then)
      return nullptr;
    if (!expect(tok::colon, "in conditional expression"))
      return nullptr;
    Expr *Else = parseAssignment();
    if (!Else)
      return nullptr;
    return Ctx.create<ConditionalExpr>(LHS, Then, Else, rangeFrom(Start));
  }

  if (std::optional<BinaryOp> Op = getAssignmentOp(cur().getKind())) {
    llvm::SMLoc OpLoc = consume().getLocation();
    Expr *RHS = parseAssignment();
    if (!RHS)
      return nullptr;
    return Ctx.create<BinaryExpr>(*Op, LHS, RHS, OpLoc, rangeFrom(Start));
  }

  return LHS;
}

// Precedence climbing. Parses a chain of binary operators whose precedence is
// at least MinPrec. For "a + b * c - d" with MinPrec = 1:
//
//   parse a; see '+' (10): its right operand is parseBinary(11),
//     which parses b, sees '*' (11) and takes c, then stops at '-' (10 < 11);
//   the tree so far is a + (b * c); see '-' (10): right operand d;
//   result: (a + (b * c)) - d.
//
// Asking for Prec + 1 on the right is what makes operators left-associative.
Expr *Parser::parseBinary(unsigned MinPrec) {
  Expr *LHS = parseUnary();
  if (!LHS)
    return nullptr;
  llvm::SMLoc Start = LHS->getRange().Start;

  while (true) {
    std::optional<BinaryOpInfo> Info = getBinaryOpInfo(cur().getKind());
    if (!Info || Info->Prec < MinPrec)
      return LHS;
    if (GreaterEndsValue &&
        cur().isOneOf(tok::greater, tok::greatergreater, tok::greaterequal))
      return LHS;
    // "(args + ...)": the operator belongs to the fold.
    if (peek().is(tok::ellipsis))
      return LHS;

    llvm::SMLoc OpLoc = consume().getLocation();
    Expr *RHS = parseBinary(Info->Prec + 1);
    if (!RHS)
      return nullptr;
    LHS = Ctx.create<BinaryExpr>(Info->Op, LHS, RHS, OpLoc, rangeFrom(Start));
  }
}

Expr *Parser::parseUnary() {
  llvm::SMLoc Start = cur().getLocation();

  if (std::optional<UnaryOp> Op = getPrefixOp(cur().getKind())) {
    llvm::SMLoc OpLoc = consume().getLocation();
    Expr *Operand = parseUnary();
    if (!Operand)
      return nullptr;
    if (*Op == UnaryOp::AddrOf) {
      const Expr *Inner = Operand;
      while (const auto *P = llvm::dyn_cast<ParenExpr>(Inner))
        Inner = P->getInner();
      if (auto *Ref = llvm::dyn_cast<DeclRefExpr>(const_cast<Expr *>(Inner));
          Ref && Ref->getQualifier().empty()) {
        Ref->setAddressOperand();
        noteAddressTaken(Ref->getName());
      }
      if (auto *Member =
              llvm::dyn_cast<EnumeratorExpr>(const_cast<Expr *>(Inner)))
        Member->setAddressOperand();
    }
    return Ctx.create<UnaryExpr>(*Op, Operand, OpLoc, rangeFrom(Start));
  }

  // "co_await x": the lexer reported the word; the operand is checked.
  if (cur().is(tok::identifier) && cur().getText() == "co_await") {
    consume();
    return parseUnary();
  }
  // "throw x", "co_yield x": reported as well. The statement has no
  // meaning without them and is dropped.
  if (cur().is(tok::identifier) &&
      (cur().getText() == "throw" || cur().getText() == "co_yield"))
    return nullptr;

  switch (cur().getKind()) {
  case tok::kw_sizeof:
  case tok::kw_alignof:
    return parseTypeTrait(Start);
  case tok::kw_requires:
    return parseRequiresExpr();
  case tok::kw_try: {
    // A prefix operator: "try f() + 1" is "(try f()) + 1".
    llvm::SMLoc TryLoc = consume().getLocation();
    Expr *Operand = parseUnary();
    if (!Operand)
      return nullptr;
    return Ctx.create<TryExpr>(Operand, TryLoc, rangeFrom(Start));
  }
  default:
    break;
  }

  size_t Around = std::exchange(DeepestLocal, 0);
  llvm::scope_exit Join([&] { DeepestLocal = std::max(DeepestLocal, Around); });
  Expr *Primary = parsePrimary();
  if (!Primary)
    return nullptr;
  return parsePostfix(Primary);
}

Expr *Parser::parsePostfix(Expr *Base) {
  llvm::SMLoc Start = Base->getRange().Start;

  while (true) {
    switch (cur().getKind()) {
    case tok::l_paren: {
      llvm::SMLoc LParen = cur().getLocation();
      consume();
      llvm::SmallVector<Expr *, 8> Args;
      if (!parseCallArgs(Args))
        return nullptr;
      Base = Ctx.create<CallExpr>(Base, Ctx.copyArray<Expr *>(Args),
                                  rangeFrom(Start), LParen);
      break;
    }
    case tok::l_square: {
      llvm::SMLoc LBracket = cur().getLocation();
      consume();
      llvm::SmallVector<Expr *, 2> Args;
      if (cur().isNot(tok::r_square))
        do {
          Expr *Arg = parseArgument();
          if (!Arg)
            return nullptr;
          Args.push_back(Arg);
        } while (tryConsume(tok::comma));
      if (!expect(tok::r_square, "to close the subscript"))
        return nullptr;
      Base = Ctx.create<SubscriptExpr>(Base, Ctx.copyArray<Expr *>(Args),
                                       rangeFrom(Start), LBracket);
      break;
    }
    case tok::plusplus:
    case tok::minusminus: {
      UnaryOp Op =
          cur().is(tok::plusplus) ? UnaryOp::PostInc : UnaryOp::PostDec;
      llvm::SMLoc OpLoc = consume().getLocation();
      Base = Ctx.create<UnaryExpr>(Op, Base, OpLoc, rangeFrom(Start));
      break;
    }
    case tok::period:
    case tok::arrow: {
      bool IsArrow = consume().is(tok::arrow);
      // "o.template get<0>()": what C++ asks for when the type of o
      // depends on a template parameter. Kern decides by the name, so it
      // is never needed, but it may be written.
      bool SaysTemplate = tryConsume(tok::kw_template);
      // "p->~T()", "x.~T()": an object is ended with std::destroy_at,
      // which the compiler knows (spec §5.3).
      if (cur().is(tok::tilde)) {
        errorAtCur(llvm::Twine("Kern has no explicit destructor call; end "
                               "the object with 'std::destroy_at(") +
                   (IsArrow ? "p" : "&x") + ")'");
        return nullptr;
      }
      // "a.operator+(b)", "p->operator()(x)": the operator function named
      // ([over.oper.general]/1).
      if (cur().is(tok::kw_operator)) {
        Base = parseMemberOperator(Base, IsArrow, Start, SaysTemplate);
        if (!Base)
          return nullptr;
        break;
      }
      // "o.*m", "p->*m": in C++ one operator each, for a pointer to a
      // member ([expr.mptr.oper]).
      if (cur().is(tok::star) && !SaysTemplate) {
        errorAtCur(llvm::Twine("Kern has no pointers to members, and no "
                               "operator '") +
                   (IsArrow ? "->*" : ".*") +
                   "'; keep a lambda that takes the object instead, as in "
                   "'[](S& o) -> int32_t& { return o.x; }'");
        return nullptr;
      }
      if (cur().isNot(tok::identifier)) {
        errorAtCur(llvm::Twine("expected a member name after '") +
                   (IsArrow ? "->" : ".") + (SaysTemplate ? "template" : "") +
                   "'");
        return nullptr;
      }
      TypeRepr *QualifierType = nullptr;
      // "s.geom::Shape::area()", "s.Outer::Shape::area()": all but the last
      // name of the class, the rest is read below.
      unsigned Before = 0;
      if (QualifiedName Q; !SaysTemplate && peekQualifiedName(Q) &&
                           Q.ModuleKnown && Q.IsType &&
                           peek(Q.NumTokens).is(tok::coloncolon)) {
        QualifierType = Ctx.create<NamedTypeRepr>(
            Q.Name.getText(), /*IsConst=*/false, Q.Name.getRange(),
            Ctx.copyString(Q.Qualifier));
        Before = Q.NumTokens - 1;
      }
      for (unsigned I = 0; I != Before; ++I)
        consume();
      Token Name = consume();
      while (!SaysTemplate && cur().is(tok::coloncolon) &&
             peek().is(tok::identifier) && peek(2).is(tok::coloncolon)) {
        if (!QualifierType)
          QualifierType = Ctx.create<NamedTypeRepr>(
              Name.getText(), /*IsConst=*/false, Name.getRange());
        consume(); // '::'
        Name = consume();
        QualifierType = Ctx.create<NamedTypeRepr>(
            Name.getText(), /*IsConst=*/false, Name.getRange(),
            llvm::StringRef(), llvm::ArrayRef<TypeRepr *>(),
            /*HasTemplateArgs=*/false, QualifierType);
      }
      // "s.Shape::area()": a member of the named class of the object.
      // "b.Box<int32_t>::get()": of the base made from a template with
      // these arguments.
      Token Qualifier;
      if (!SaysTemplate && cur().is(tok::less) &&
          isTemplateName({}, Name.getText())) {
        unsigned Length = templateArgsLength(0);
        if (Length && peek(Length).is(tok::coloncolon) &&
            peek(Length + 1).is(tok::identifier)) {
          llvm::SmallVector<TypeRepr *, 2> QualArgs;
          if (!parseTemplateArgs(QualArgs))
            return nullptr;
          QualifierType = Ctx.create<NamedTypeRepr>(
              Name.getText(), /*IsConst=*/false, rangeFrom(Name.getLocation()),
              llvm::StringRef(), Ctx.copyArray<TypeRepr *>(QualArgs),
              /*HasTemplateArgs=*/true, nullptr);
        }
      }
      // "o.Base::operator=(x)"
      if (!SaysTemplate && cur().is(tok::coloncolon) &&
          peek().is(tok::kw_operator)) {
        consume(); // '::'
        MemberExpr *Member = parseMemberOperator(Base, IsArrow, Start);
        if (!Member)
          return nullptr;
        Member->setQualifier(Name.getText(), Name.getLocation());
        Member->setQualifierType(QualifierType);
        Base = Member;
        break;
      }
      bool IsQualified = !SaysTemplate && cur().is(tok::coloncolon) &&
                         peek().is(tok::identifier);
      if (IsQualified) {
        Qualifier = Name;
        consume(); // '::'
        Name = consume();
      }
      // "o.get<0>()": the type of o is not known here, so the name says
      // whether '<' begins template arguments: it does if some template of
      // a module this file can see has this name and what follows reads
      // as template arguments.
      llvm::SmallVector<TypeRepr *, 2> Args;
      bool HasArgs = cur().is(tok::less) &&
                     (SaysTemplate || (templateArgsLength(0) != 0 &&
                                       isMemberTemplateName(Name.getText())));
      if (SaysTemplate && cur().isNot(tok::less)) {
        errorAtCur("expected template arguments after 'template " +
                   Name.getText() + "'");
        return nullptr;
      }
      if (HasArgs && !parseTemplateArgs(Args))
        return nullptr;
      auto *Member = Ctx.create<MemberExpr>(Base, IsArrow, Name.getText(),
                                            Name.getLocation(),
                                            rangeFrom(Start));
      if (HasArgs)
        Member->setTemplateArgs(Ctx.copyArray<TypeRepr *>(Args),
                                rangeFrom(Name.getLocation()));
      if (IsQualified)
        Member->setQualifier(Qualifier.getText(), Qualifier.getLocation());
      Member->setQualifierType(QualifierType);
      Base = Member;
      // "t.elems" can be a member pack.
      PackUses.push_back({llvm::StringRef(), Base, DeepestLocal});
      break;
    }
    case tok::ellipsis: {
      // "args...[I]": one element of a pack. Any other "..." belongs to
      // what is around this expression.
      if (peek().isNot(tok::l_square))
        return Base;
      const auto *Ref = llvm::dyn_cast<DeclRefExpr>(Base);
      if (!llvm::isa<MemberExpr>(Base) &&
          !(Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs())) {
        errorAtCur("'...[' takes one element of a parameter pack; the pack "
                   "is a name or a member, as in 'args...[0]' and "
                   "'t.elems...[0]'");
        return nullptr;
      }
      // The pack is not expanded by a "..." further out.
      if (!PackUses.empty() &&
          (PackUses.back().Candidate == Base ||
           (Ref && !PackUses.back().Candidate &&
            PackUses.back().Name == Ref->getName())))
        PackUses.pop_back();
      if (Ref)
        noteExpanded(Ref->getName());
      llvm::SMLoc Ellipsis = consume().getLocation();
      consume();
      Expr *Index = parseExpression();
      if (!Index || !expect(tok::r_square, "to close the index of the pack"))
        return nullptr;
      Base = Ctx.create<PackIndexExpr>(Base, Index, Ellipsis, rangeFrom(Start));
      break;
    }
    default:
      return Base;
    }
  }
}

MemberExpr *Parser::parseMemberOperator(Expr *Object, bool IsArrow,
                                        llvm::SMLoc Start, bool SaysTemplate) {
  llvm::SMLoc NameLoc = cur().getLocation();
  llvm::StringRef Name = parseOperatorName(CalledConversion);
  if (Name.empty())
    return nullptr;
  // "f.operator()<int32_t>(x)": nothing is compared with an operator
  // function, so '<' begins template arguments.
  llvm::SmallVector<TypeRepr *, 2> Args;
  bool HasArgs = cur().is(tok::less);
  if (SaysTemplate && !HasArgs) {
    errorAtCur("expected template arguments after 'template " + Name + "'");
    return nullptr;
  }
  if (HasArgs && !parseTemplateArgs(Args))
    return nullptr;
  auto *Member =
      Ctx.create<MemberExpr>(Object, IsArrow, Name, NameLoc, rangeFrom(Start));
  if (HasArgs)
    Member->setTemplateArgs(Ctx.copyArray<TypeRepr *>(Args),
                            rangeFrom(NameLoc));
  return Member;
}

Expr *Parser::parseArgument() {
  size_t Mark = PackUses.size();
  llvm::SMLoc Start = cur().getLocation();
  Expr *Arg = parseExpression();
  if (!Arg || cur().isNot(tok::ellipsis))
    return Arg;
  // "f(args)...": the expression once for each element of the packs.
  llvm::SMLoc Ellipsis = consume().getLocation();
  llvm::ArrayRef<llvm::StringRef> Packs = takePackUses(Mark);
  if (!checkNamesPack(Packs, Ellipsis))
    return nullptr;
  return Ctx.create<PackExpansionExpr>(Arg, Packs, TakenCandidates, Ellipsis,
                                       rangeFrom(Start));
}

bool Parser::parseCallArgs(llvm::SmallVectorImpl<Expr *> &Args) {
  if (tryConsume(tok::r_paren))
    return true;
  do {
    Expr *Arg = parseArgument();
    if (!Arg)
      return false;
    Args.push_back(Arg);
  } while (tryConsume(tok::comma));
  return expect(tok::r_paren, "to close the argument list");
}

Expr *Parser::parseBracedList() {
  llvm::SMLoc Start = consume().getLocation(); // '{'
  llvm::SmallVector<Expr *, 8> Elems;
  if (!parseInitListArgs(Elems, /*InBracedList=*/true))
    return nullptr;
  auto *List = Ctx.create<InitListExpr>(nullptr, Ctx.copyArray<Expr *>(Elems),
                                        rangeFrom(Start));
  List->setBracedList();
  return List;
}

static constexpr llvm::StringLiteral UntypedBraces =
    "a '{...}' here needs its type written in front of it: 'T{...}', or "
    "'T{{...}}' for a container made from a list of elements; only an "
    "initializer, 'T x = {...}', goes without";

bool Parser::parseInitListArgs(llvm::SmallVectorImpl<Expr *> &Args,
                               bool InBracedList) {
  // After an error inside the list, move past the list's own '}'. Left in
  // place, statement-level recovery would take it for the end of the
  // enclosing block and misread everything after it.
  auto Fail = [this] {
    unsigned Depth = 0;
    while (cur().isNot(tok::eof) && cur().isNot(tok::semi)) {
      if (cur().is(tok::l_brace)) {
        ++Depth;
      } else if (cur().is(tok::r_brace)) {
        if (Depth == 0) {
          consume();
          break;
        }
        --Depth;
      }
      consume();
    }
    return false;
  };

  if (cur().isNot(tok::r_brace)) {
    do {
      // ".x = value": the member it is for, by name.
      std::optional<Token> Member;
      llvm::SMLoc Start = cur().getLocation();
      if (tryConsume(tok::period)) {
        if (cur().isNot(tok::identifier)) {
          errorAtCur("expected the name of a member after '.'");
          return Fail();
        }
        Member = consume();
        if (cur().isNot(tok::equal)) {
          errorAtCur("expected '=' after '." + Member->getText() +
                     "': a member is given its value as '." +
                     Member->getText() + " = value'");
          return Fail();
        }
        consume();
      }
      if (!Args.empty() &&
          Member.has_value() != llvm::isa<DesignatedExpr>(Args[0])) {
        error(Start, "a list gives either every value with the name of its "
                     "member, '.x = value', or none");
        return Fail();
      }
      // "T{{1, 2, 3}}" makes a T from a list, the only argument.
      Expr *Arg;
      if (cur().is(tok::l_brace) &&
          (InBracedList || (Args.empty() && !Member))) {
        Arg = parseBracedList();
        if (Arg && !InBracedList && cur().is(tok::comma) &&
            peek().isNot(tok::r_brace)) {
          error(Start, UntypedBraces);
          return Fail();
        }
      } else {
        Arg = parseArgument();
      }
      if (!Arg)
        return Fail();
      if (Member) {
        if (const auto *X = llvm::dyn_cast<PackExpansionExpr>(Arg)) {
          error(X->getEllipsisLoc(), "a member takes one value, not a pack");
          return Fail();
        }
        Arg = Ctx.create<DesignatedExpr>(Member->getText(),
                                         Member->getLocation(), Arg,
                                         rangeFrom(Start));
      }
      Args.push_back(Arg);
      // "{a, b,}": a comma may end the list, as in C++.
    } while (tryConsume(tok::comma) && cur().isNot(tok::r_brace));
  }
  if (!expect(tok::r_brace, "to close the initializer list"))
    return Fail();
  return true;
}

// T{a, b, ...}. The current token is the '{'.
Expr *Parser::parseInitList(TypeRepr *Type, llvm::SMLoc Start) {
  consume(); // '{'
  llvm::SmallVector<Expr *, 8> Args;
  if (!parseInitListArgs(Args))
    return nullptr;
  return Ctx.create<InitListExpr>(Type, Ctx.copyArray<Expr *>(Args),
                                  rangeFrom(Start));
}

// static_cast<T>(x), reinterpret_cast<T>(x), const_cast<T>(x)
Expr *Parser::parseNamedCast(CastKind Kind) {
  llvm::SMLoc Start = cur().getLocation();
  llvm::StringRef Keyword = consume().getText();

  if (!expect(tok::less, "after '" + Keyword + "'"))
    return nullptr;
  TypeRepr *Type = parseTypeId();
  if (!Type)
    return nullptr;
  if (!consumeTemplateClose("after the target type"))
    return nullptr;
  if (!expect(tok::l_paren, "after '" + Keyword + "<...>'"))
    return nullptr;
  Expr *Operand = parseExpression();
  if (!Operand)
    return nullptr;
  if (!expect(tok::r_paren, "to close the cast"))
    return nullptr;
  return Ctx.create<CastExpr>(Kind, Type, Operand, rangeFrom(Start));
}

Expr *Parser::parseValueOfType(TypeRepr *Type, llvm::SMLoc Start,
                               const llvm::Twine &TypeName) {
  if (cur().is(tok::l_brace))
    return parseInitList(Type, Start);
  if (tryConsume(tok::l_paren)) {
    // T(args) creates a T, the same as T{args} (spec §4.3).
    llvm::SmallVector<Expr *, 4> Args;
    if (!parseCallArgs(Args))
      return nullptr;
    auto *List = Ctx.create<InitListExpr>(Type, Ctx.copyArray<Expr *>(Args),
                                          rangeFrom(Start));
    List->setParenthesized();
    return List;
  }
  error(Start, "'" + TypeName + "' is a type, not a value; to create one "
               "write '" + TypeName + "{...}'");
  return nullptr;
}

TypeRepr *Parser::parseMemberTypes(TypeRepr *Type, llvm::StringRef Qualifier,
                                   llvm::StringRef Name, llvm::SMLoc Start) {
  // "Token::Kind::Ident", "Token::Kind{}": Kind is a type declared inside
  // Token. With another "::" behind it it cannot be anything else, which
  // is how "T::Kind::Ident" is read for a template parameter T.
  // After 'typename' so is one that a value is made of: "T::Kind{}".
  bool Typename = std::exchange(ExprTypename, false);
  std::string Path = Name.str();
  while (cur().is(tok::coloncolon)) {
    // "Outer::Box<int32_t>", "T::template Box<int32_t>::make()": a class
    // made from a template declared inside the class.
    bool SaysTemplate = peek().is(tok::kw_template);
    const Token &Member = peek(1 + SaysTemplate);
    unsigned After = 2 + SaysTemplate;
    unsigned Args = SaysTemplate || isMemberTemplateName(Member.getText())
                        ? templateArgsLength(After)
                        : 0;
    After += Args;
    if (Member.isNot(tok::identifier) || (SaysTemplate && Args == 0) ||
        !(peek(After).is(tok::coloncolon) ||
          (Typename && peek(After).isOneOf(tok::l_brace, tok::l_paren)) ||
          isMemberTypeName(Qualifier, Path, Member.getText())))
      break;
    consume(); // '::'
    if (SaysTemplate)
      consume();
    Name = consume().getText();
    Path += "::" + Name.str();
    llvm::SmallVector<TypeRepr *, 2> TemplateArgs;
    if (Args != 0 && !parseTemplateArgs(TemplateArgs))
      return nullptr;
    Type = Ctx.create<NamedTypeRepr>(Name, /*IsConst=*/false, rangeFrom(Start),
                                     llvm::StringRef(),
                                     Ctx.copyArray<TypeRepr *>(TemplateArgs),
                                     /*HasTemplateArgs=*/Args != 0, Type);
  }
  return Type;
}

Expr *Parser::parseEnumerator(TypeRepr *Type, llvm::SMLoc Start) {
  consume(); // '::'
  // "Base::operator=(o)", "S::operator()(x)"
  if (cur().is(tok::kw_operator)) {
    llvm::SMLoc NameLoc = cur().getLocation();
    llvm::StringRef OpName = parseOperatorName(CalledConversion);
    if (OpName.empty())
      return nullptr;
    llvm::SmallVector<TypeRepr *, 2> Args;
    bool HasArgs = cur().is(tok::less);
    if (HasArgs && !parseTemplateArgs(Args))
      return nullptr;
    auto *E =
        Ctx.create<EnumeratorExpr>(Type, OpName, NameLoc, rangeFrom(Start));
    if (HasArgs)
      E->setTemplateArgs(Ctx.copyArray<TypeRepr *>(Args));
    return noteQualifiedUse(E);
  }
  // "T::template make<int32_t>(x)": the word is allowed, not needed.
  bool SaysTemplate = tryConsume(tok::kw_template);
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a name after '::'");
    return nullptr;
  }
  Token Name = consume();
  if (SaysTemplate && cur().isNot(tok::less)) {
    errorAtCur("expected template arguments after 'template " + Name.getText() +
               "'");
    return nullptr;
  }
  // "Box::make<int32_t>(x)", "&Box::make<int32_t>": as in "o.get<0>()".
  llvm::SmallVector<TypeRepr *, 2> TemplateArgs;
  bool HasTemplateArgs =
      SaysTemplate ||
      (cur().is(tok::less) && isMemberTemplateName(Name.getText()) &&
       templateArgsLength(0) != 0);
  if (HasTemplateArgs && !parseTemplateArgs(TemplateArgs))
    return nullptr;
  auto *E = Ctx.create<EnumeratorExpr>(Type, Name.getText(),
                                       Name.getLocation(), rangeFrom(Start));
  if (HasTemplateArgs)
    E->setTemplateArgs(Ctx.copyArray<TypeRepr *>(TemplateArgs));
  return noteQualifiedUse(E);
}

// type-trait:
//   ('sizeof' | 'alignof') '(' type ')'
//   'sizeof' unary
//   'is_trivially_copyable_v' '<' type '>'       (after 'std' '::')
//   'is_trivially_destructible_v' '<' type '>'
//   'is_same_v' '<' type ',' type '>'
Expr *Parser::parseTypeTrait(llvm::SMLoc Start) {
  Token Name = consume();
  llvm::SmallVector<TypeRepr *, 2> Types;
  if (Name.is(tok::kw_sizeof) && cur().is(tok::ellipsis)) {
    // "sizeof...(Ts)": how many elements the pack has.
    consume();
    if (!expect(tok::l_paren, "after 'sizeof...'"))
      return nullptr;
    if (cur().isNot(tok::identifier)) {
      errorAtCur("expected the name of a parameter pack");
      return nullptr;
    }
    size_t Mark = PackUses.size();
    Token Pack = consume();
    PackUses.resize(std::min(Mark, PackUses.size()));
    if (!expect(tok::r_paren, "to close 'sizeof...('"))
      return nullptr;
    return Ctx.create<SizeofPackExpr>(Pack.getText(), Pack.getLocation(),
                                      rangeFrom(Start));
  }
  if (Name.is(tok::kw_sizeof) || Name.is(tok::kw_alignof)) {
    bool IsSizeOf = Name.is(tok::kw_sizeof);
    bool HasParen = cur().is(tok::l_paren);
    // Also "geom::Point", a type of another module.
    unsigned Length = typeNameLength(HasParen ? 1 : 0);
    const Token &Next = peek((HasParen ? 1 : 0) + Length);
    const Token &AfterNext = peek((HasParen ? 1 : 0) + Length + 1);
    // "sizeof(T{})", "sizeof(T(x))", "sizeof(T::n)": a value, though a
    // type comes first. "T(*)(U)" is still a type.
    bool IsType =
        (Length != 0 && !Next.isOneOf(tok::l_brace, tok::coloncolon) &&
         !(Next.is(tok::l_paren) &&
           !(AfterNext.isOneOf(tok::star, tok::amp) &&
             peek((HasParen ? 1 : 0) + Length + 2).is(tok::r_paren)))) ||
        peek(HasParen ? 1 : 0).is(tok::kw_const);
    if (!HasParen && (IsType || !IsSizeOf)) {
      errorAtCur("expected '(' after '" + Name.getText() +
                 "': a type is written in parentheses");
      return nullptr;
    }
    // C++ reads "T()" here as the type of a function ([dcl.ambig.res]/2).
    if (HasParen && Length != 0 && Next.is(tok::l_paren) &&
        AfterNext.is(tok::r_paren) && peek(Length + 3).is(tok::r_paren)) {
      error(peek().getLocation(),
            "'" + Name.getText() + "(T())' asks about the type of a function "
            "that returns a T, as in C++; write '" + Name.getText() +
            "(T)', or 'T{}' for a value");
      return nullptr;
    }
    if (!IsType && !IsSizeOf) {
      error(peek().getLocation(),
            "'alignof' takes a type; for that of a value write "
            "'alignof(decltype(x))'");
      return nullptr;
    }
    if (!IsType) {
      // "sizeof x" is "sizeof(decltype(x))": of a type T& it is the size
      // of T, so what kind of value x is makes no difference.
      llvm::SMLoc OperandStart = cur().getLocation();
      llvm::SaveAndRestore<bool> NotEvaluated(InUnevaluated, true);
      Expr *Operand = parseUnary();
      if (!Operand)
        return nullptr;
      Types.push_back(Ctx.create<DecltypeTypeRepr>(Operand, /*IsConst=*/false,
                                                   rangeFrom(OperandStart)));
      return Ctx.create<TypeTraitExpr>(TypeTrait::SizeOf,
                                       Ctx.copyArray<TypeRepr *>(Types),
                                       rangeFrom(Start));
    }
    consume(); // '('
    TypeRepr *Type = parseTypeId();
    if (!Type || !expect(tok::r_paren, "after the type"))
      return nullptr;
    Types.push_back(Type);
    return Ctx.create<TypeTraitExpr>(Name.is(tok::kw_sizeof)
                                         ? TypeTrait::SizeOf
                                         : TypeTrait::AlignOf,
                                     Ctx.copyArray<TypeRepr *>(Types),
                                     rangeFrom(Start));
  }

  TypeTrait Trait = *findTypeTrait(Name.getText());
  unsigned Wanted = getNumTypes(Trait);
  if (!expect(tok::less, "after 'std::" + Name.getText() +
                             "': the type it is asked about"))
    return nullptr;
  do {
    llvm::SMLoc ArgStart = cur().getLocation();
    TypeRepr *Type = parseTypeId();
    if (Type && cur().is(tok::l_paren))
      Type = parseFunctionTypeSuffix(Type, ArgStart);
    if (!Type)
      return nullptr;
    Types.push_back(Type);
  } while (tryConsume(tok::comma));
  if (!consumeTemplateClose("after the type"))
    return nullptr;
  if (Types.size() != Wanted) {
    error(Name.getLocation(),
          "'std::" + Name.getText() + "' takes " +
              (Wanted == 1 ? "one type" : "two types") + ", not " +
              llvm::Twine(Types.size()));
    return nullptr;
  }
  return Ctx.create<TypeTraitExpr>(Trait, Ctx.copyArray<TypeRepr *>(Types),
                                   rangeFrom(Start));
}

// requires-expr:
//   'requires' ('(' param (',' param)* ')')? '{' requirement+ '}'
// requirement:
//   expr ';'
//   'typename' type ';'
//   '{' expr '}' ('->' concept-name ('<' args '>')?)? ';'
//   'requires' constraint ';'
// An operand of a fold is a cast-expression ([expr.prim.fold]/1): one
// term, not "args * 2" or "c ? a : b", which need parentheses. Whether
// "(args * 2 + ...)" folds "args * 2" or "2 + ..." is not obvious, so
// C++ makes it an error rather than pick one.
bool Parser::checkFoldOperand(const Expr *E) {
  if (!llvm::isa<BinaryExpr>(E) && !llvm::isa<ConditionalExpr>(E))
    return true;
  error(E->getLoc(), "an operand of a fold is a single term, such as 'args' "
                     "or 'f(args)'; put this one in parentheses");
  return false;
}

Expr *Parser::parseRequiresExpr() {
  llvm::SMLoc Start = consume().getLocation(); // 'requires'
  llvm::SmallVector<ParamDecl *, 4> Params;
  if (tryConsume(tok::l_paren)) {
    if (cur().isNot(tok::r_paren)) {
      do {
        if (cur().is(tok::ellipsis)) {
          errorAtCur("the parameters of 'requires' cannot end with '...': "
                     "they name values of their types, and a C variadic "
                     "argument has none");
          return nullptr;
        }
        ParamDecl *P = parseParam();
        if (!P)
          return nullptr;
        if (P->getDefaultArg()) {
          error(P->getNameLoc(), "a parameter of 'requires' only names a "
                                 "value of its type; it has no default");
          return nullptr;
        }
        Params.push_back(P);
      } while (tryConsume(tok::comma));
    }
    if (!expect(tok::r_paren, "to close the parameters of 'requires'"))
      return nullptr;
  }
  if (!expect(tok::l_brace, "to open the requirements: 'requires { ... }'"))
    return nullptr;
  llvm::SaveAndRestore<bool> NotEvaluated(InUnevaluated, true);
  llvm::SmallVector<Requirement, 4> Requirements;
  while (cur().isNot(tok::r_brace)) {
    if (cur().is(tok::eof)) {
      errorAtCur("expected '}' to close the requirements");
      return nullptr;
    }
    Requirement Req;
    llvm::SMLoc ReqStart = cur().getLocation();
    if (tryConsume(tok::kw_requires)) {
      Req.TheKind = Requirement::Nested;
      Req.E = parseBinary(1);
    } else if (tryConsume(tok::kw_typename)) {
      Req.TheKind = Requirement::Type;
      Req.Repr = parseType();
      if (!Req.Repr)
        return nullptr;
    } else if (tryConsume(tok::l_brace)) {
      Req.TheKind = Requirement::Compound;
      Req.E = parseExpression();
      if (!Req.E || !expect(tok::r_brace, "after the expression"))
        return nullptr;
      // "{ e } noexcept": the lexer has said that Kern has no 'noexcept'
      // (no function throws); the requirement holds without it.
      if (cur().getText() == "noexcept")
        consume();
      if (tryConsume(tok::arrow)) {
        // The name of a concept: "std::same_as<bool>", "Hashable",
        // "core::Number".
        llvm::SMLoc TypeStart = cur().getLocation();
        llvm::StringRef Qualifier;
        if (atStd()) {
          Qualifier = "std";
          consume();
          consume();
        } else if (isUsedStdName()) {
          Qualifier = "std";
        } else if (QualifiedName Q; peekQualifiedName(Q)) {
          for (unsigned I = 0; I + 1 != Q.NumTokens; ++I)
            consume();
          Qualifier = Ctx.copyString(Q.Qualifier);
        }
        if (cur().isNot(tok::identifier)) {
          errorAtCur("expected the name of a concept after '->'; the type "
                     "of the expression is said with one, as in "
                     "'-> std::same_as<bool>'");
          return nullptr;
        }
        llvm::StringRef Name = consume().getText();
        llvm::SmallVector<TypeRepr *, 2> Args;
        bool HasArgs = cur().is(tok::less);
        if (HasArgs && !parseTemplateArgs(Args))
          return nullptr;
        Req.Repr = Ctx.create<NamedTypeRepr>(
            Name, /*IsConst=*/false, rangeFrom(TypeStart), Qualifier,
            Ctx.copyArray<TypeRepr *>(Args), HasArgs);
      }
    } else {
      Req.TheKind = Requirement::Simple;
      Req.E = parseExpression();
    }
    if (Req.TheKind != Requirement::Type && !Req.E)
      return nullptr;
    Req.Range = rangeFrom(ReqStart);
    if (!expect(tok::semi, "after a requirement"))
      return nullptr;
    Requirements.push_back(Req);
  }
  consume(); // '}'
  if (Requirements.empty()) {
    error(Start, "'requires { }' has to require something");
    return nullptr;
  }
  return Ctx.create<RequiresExpr>(Ctx.copyArray<ParamDecl *>(Params),
                                  Ctx.copyArray<Requirement>(Requirements),
                                  rangeFrom(Start));
}

// constraint-clause:
//   constraint-and ('||' constraint-and)*
// constraint-and:
//   constraint-primary ('&&' constraint-primary)*
// constraint-primary:
//   '(' expr ')' | requires-expr | name ('<' args '>')? | literal | trait
//
// As in C++, anything else has to be in parentheses: what follows the
// clause is a declaration, and "requires C<T> * p" must not read on.
Expr *Parser::parseConstraintClause() {
  auto Primary = [&]() -> Expr * {
    // "(sizeof(T) <= 8)", and the folds: "(Small<Ts> && ...)".
    // "requires requires(T v) { v.f(); }"
    if (cur().is(tok::kw_requires))
      return parseRequiresExpr();
    auto NeedsParens = [&](llvm::SMLoc Loc) {
      error(Loc, "in a requires-clause, put this in parentheses, as in "
                 "'requires (sizeof(T) > 4)'; without them it is only a "
                 "concept, a constant, a 'requires' expression, and those "
                 "with '&&' and '||' between them");
      return nullptr;
    };
    llvm::SMLoc Start = cur().getLocation();
    if (cur().isOneOf(tok::exclaim, tok::kw_sizeof, tok::minus, tok::tilde))
      return NeedsParens(Start);
    Expr *E = parsePrimary();
    if (!E)
      return nullptr;
    // "requires N > 4", "requires fits(T{})". What a lambda has behind its
    // clause, "requires C<T> (T x)", is no call.
    auto *Name = llvm::dyn_cast<DeclRefExpr>(E);
    std::optional<BinaryOpInfo> Op = getBinaryOpInfo(cur().getKind());
    if ((Op && Op->Op != BinaryOp::LogicalAnd &&
         Op->Op != BinaryOp::LogicalOr) ||
        (Name && !Name->hasTemplateArgs() && cur().is(tok::l_paren)))
      return NeedsParens(Start);
    return E;
  };
  auto And = [&]() -> Expr * {
    Expr *LHS = Primary();
    while (LHS && cur().is(tok::ampamp)) {
      llvm::SMLoc OpLoc = consume().getLocation();
      Expr *RHS = Primary();
      if (!RHS)
        return nullptr;
      LHS = Ctx.create<BinaryExpr>(BinaryOp::LogicalAnd, LHS, RHS, OpLoc,
                                   rangeFrom(LHS->getRange().Start));
    }
    return LHS;
  };
  Expr *LHS = And();
  while (LHS && cur().is(tok::pipepipe)) {
    llvm::SMLoc OpLoc = consume().getLocation();
    Expr *RHS = And();
    if (!RHS)
      return nullptr;
    LHS = Ctx.create<BinaryExpr>(BinaryOp::LogicalOr, LHS, RHS, OpLoc,
                                 rangeFrom(LHS->getRange().Start));
  }
  return LHS;
}

// builtin-call:
//   'std' '::' name ('<' type '>')? '(' args ')'
Expr *Parser::parseBuiltinCall(llvm::SMLoc Start) {
  llvm::StringRef Name = consume().getText();
  BuiltinFn Fn = *findBuiltinFn(Name);
  TypeRepr *TypeArg = nullptr;
  if (Fn == BuiltinFn::Allocate || Fn == BuiltinFn::BitCast) {
    // What is allocated, or made, cannot be told from the arguments.
    if (!expect(tok::less,
                Fn == BuiltinFn::Allocate
                    ? "after 'std::allocate': the type to allocate memory "
                      "for, as in 'std::allocate<T>(n)'"
                    : "after 'std::bit_cast': the type to make, as in "
                      "'std::bit_cast<uint64_t>(x)'"))
      return nullptr;
    TypeArg = parseTypeId();
    if (!TypeArg || !consumeTemplateClose("after the type"))
      return nullptr;
  } else if (cur().is(tok::less)) {
    errorAtCur("'std::" + Name + "' takes no template arguments; the type "
               "is that of the pointer it is given");
    return nullptr;
  }
  if (!expect(tok::l_paren, "after 'std::" + Name + "'"))
    return nullptr;
  llvm::SmallVector<Expr *, 4> Args;
  if (!parseCallArgs(Args))
    return nullptr;
  return Ctx.create<BuiltinCallExpr>(Fn, TypeArg, Ctx.copyArray<Expr *>(Args),
                                     rangeFrom(Start));
}

/// "geom::area(s)", "geom::Point{1, 2}", "::f()": a name with the module it
/// is in. Q is what peekQualifiedName read at the cursor.
Expr *Parser::parseQualifiedPrimary(const QualifiedName &Q, llvm::SMLoc Start) {
  // Without the module nothing says whether the name is a type or a
  // template, and so what the tokens after it mean.
  if (!Q.ModuleKnown && Q.Qualifier == "::") {
    // Only the root module is in the global namespace, and no module can
    // import it.
    errorAtCur("a name starting with '::' is one of the root module's, and "
               "only the root module can use them");
    return nullptr;
  }
  if (!Q.ModuleKnown) {
    errorNotImported(Q.Qualifier, cur().getLocation());
    return nullptr;
  }
  // "std::map<int32_t, bool> m;" where the module has no such
  // template: what follows the '<' is a type, so this is no comparison.
  if (!Q.IsType && peek(Q.NumTokens).is(tok::less) &&
      !isTemplateName(Q.Qualifier, Q.Name.getText()))
    if (unsigned Length = typeNameLength(Q.NumTokens + 1);
        Length != 0 &&
        peek(Q.NumTokens + 1 + Length)
            .isOneOf(tok::comma, tok::greater, tok::greatergreater,
                     tok::star, tok::amp)) {
      reportNotAType(Q);
      return nullptr;
    }
  for (unsigned I = 0; I != Q.NumTokens; ++I)
    consume();
  llvm::StringRef Qualifier = Ctx.copyString(Q.Qualifier);
  // "geom::max<int32_t>(a, b)" and "geom::Pair<int32_t>{1, 2}"
  llvm::SmallVector<TypeRepr *, 2> TemplateArgs;
  bool HasTemplateArgs =
      cur().is(tok::less) && isTemplateName(Qualifier, Q.Name.getText());
  if (HasTemplateArgs && !parseTemplateArgs(TemplateArgs))
    return nullptr;
  if (!Q.IsType)
    return Ctx.create<DeclRefExpr>(Q.Name.getText(), rangeFrom(Start),
                                   Qualifier,
                                   Ctx.copyArray<TypeRepr *>(TemplateArgs),
                                   HasTemplateArgs);
  TypeRepr *Type = Ctx.create<NamedTypeRepr>(
      Q.Name.getText(), /*IsConst=*/false, rangeFrom(Start), Qualifier,
      Ctx.copyArray<TypeRepr *>(TemplateArgs), HasTemplateArgs);
  Type = parseMemberTypes(Type, Qualifier, Q.Name.getText(), Start);
  if (!Type)
    return nullptr;
  if (cur().is(tok::coloncolon))
    return parseEnumerator(Type, Start);
  return parseValueOfType(
      Type, Start,
      (Q.Qualifier == "::" ? "" : Q.Qualifier) + "::" + Q.Name.getText());
}

Expr *Parser::parsePrimary() {
  llvm::SMLoc Start = cur().getLocation();
  // What a primary expression has inside it, "(a > b)", "[&] { ... }",
  // "{a > b}", is nested: '>' is an operator there.
  llvm::SaveAndRestore<bool> Nested(GreaterEndsValue, false);

  // "new T(x)": the lexer reported the word, and what follows it is no
  // expression.
  if (cur().is(tok::identifier) && cur().getText() == "new" &&
      peek().isNot(tok::r_paren) && peek().isNot(tok::comma))
    return nullptr;

  switch (cur().getKind()) {
  case tok::integer_literal: {
    llvm::StringRef Text = consume().getText();
    return Ctx.create<IntegerLiteral>(Text, rangeFrom(Start));
  }
  case tok::float_literal: {
    llvm::StringRef Text = consume().getText();
    return Ctx.create<FloatLiteral>(Text, rangeFrom(Start));
  }
  case tok::char_literal: {
    llvm::StringRef Text = consume().getText();
    return Ctx.create<CharLiteral>(Text, rangeFrom(Start));
  }
  case tok::string_literal:
  case tok::c_string_literal: {
    bool IsCString = cur().is(tok::c_string_literal);
    llvm::StringRef Text = consume().getText();
    // C++ joins adjacent literals ([lex.phases]/6); Kern does not (spec §1).
    if (cur().isOneOf(tok::string_literal, tok::c_string_literal)) {
      errorAtCur("Kern does not join adjacent string literals; write them "
                 "as one");
      while (cur().isOneOf(tok::string_literal, tok::c_string_literal))
        consume();
    }
    return Ctx.create<StringLiteral>(Text, IsCString, rangeFrom(Start));
  }
  case tok::kw_true:
  case tok::kw_false: {
    bool Value = cur().is(tok::kw_true);
    consume();
    return Ctx.create<BoolLiteral>(Value, rangeFrom(Start));
  }
  case tok::kw_nullptr:
    consume();
    return Ctx.create<NullptrLiteral>(rangeFrom(Start));
  case tok::kw_decltype: {
    // "decltype(x){}", "decltype(x)(y)": a value of that type, as "T{}"
    // and "T(y)" are.
    consume();
    if (!expect(tok::l_paren, "after 'decltype'"))
      return nullptr;
    if (cur().is(tok::kw_auto)) {
      errorAtCur("'decltype(auto)' is worked out from an initializer or "
                 "from what is returned; it does not name a type a value "
                 "can be made of");
      return nullptr;
    }
    Expr *Operand;
    {
      llvm::SaveAndRestore<bool> NotEvaluated(InUnevaluated, true);
      Operand = parseExpression();
    }
    if (!Operand || !expect(tok::r_paren, "to close 'decltype('"))
      return nullptr;
    TypeRepr *Type = Ctx.create<DecltypeTypeRepr>(Operand, /*IsConst=*/false,
                                                  rangeFrom(Start));
    if (cur().is(tok::coloncolon))
      return parseEnumerator(Type, Start);
    return parseValueOfType(Type, Start, "decltype(...)");
  }
  case tok::kw_typename: {
    // "typename T::Kind{}": Kind is a type, which the parser cannot see
    // for a template parameter or an alias.
    consume();
    QualifiedName Q;
    if (!isTypeName(cur()) && !(peekQualifiedName(Q) && Q.IsType)) {
      error(Start, "'typename' goes in front of a type declared inside "
                   "another one, as in 'typename T::Kind'");
      return nullptr;
    }
    ExprTypename = true;
    Expr *E = parsePrimary();
    ExprTypename = false;
    return E;
  }
  case tok::coloncolon: {
    // "::std::move(x)": the same as without the "::", as for every module.
    if (atStd(1) && isBuiltinStdName(peek(3))) {
      consume();
      return parsePrimary();
    }
    if (QualifiedName Q; peekQualifiedName(Q))
      return parseQualifiedPrimary(Q, Start);
    errorAtCur("expected a name after '::'");
    return nullptr;
  }
  case tok::identifier: {
    // What the library is made with.
    if (peek().is(tok::l_paren)) {
      llvm::StringRef Text = cur().getText();
      std::optional<BuiltinFn> Fn;
      if (Text == "__builtin_popcountg")
        Fn = BuiltinFn::PopCount;
      else if (Text == "__builtin_clzg")
        Fn = BuiltinFn::CountLeadingZeros;
      else if (Text == "__builtin_ctzg")
        Fn = BuiltinFn::CountTrailingZeros;
      else if (Text == "__builtin_bswapg")
        Fn = BuiltinFn::ByteSwap;
      else if (Text == "__builtin_mul_high")
        Fn = BuiltinFn::MulHigh;
      else if (Text == "__builtin_sqrt")
        Fn = BuiltinFn::Sqrt;
      else if (Text == "__builtin_floor")
        Fn = BuiltinFn::Floor;
      else if (Text == "__builtin_ceil")
        Fn = BuiltinFn::Ceil;
      else if (Text == "__builtin_trunc")
        Fn = BuiltinFn::Trunc;
      else if (Text == "__builtin_round")
        Fn = BuiltinFn::Round;
      else if (Text == "__builtin_fabs")
        Fn = BuiltinFn::FAbs;
      else if (Text == "__builtin_source_location")
        Fn = BuiltinFn::SourceLocation;
      else if (Text == "__builtin_argument_text")
        Fn = BuiltinFn::ArgumentText;
      else if (Text == "__builtin_target_os")
        Fn = BuiltinFn::TargetOS;
      else if (Text == "__builtin_target_arch")
        Fn = BuiltinFn::TargetArch;
      else if (Text == "__builtin_to_underlying")
        Fn = BuiltinFn::ToUnderlying;
      if (Fn) {
        consume();
        consume();
        llvm::SmallVector<Expr *, 1> Args;
        if (!parseCallArgs(Args))
          return nullptr;
        return Ctx.create<BuiltinCallExpr>(
            *Fn, nullptr, Ctx.copyArray<Expr *>(Args), rangeFrom(Start));
      }
    }
    // A data member x hides a class template x in "x < y".
    bool IsMember = !peek().isOneOf(tok::l_brace, tok::coloncolon) &&
                    llvm::is_contained(MemberNames, cur().getText());
    if ((isTypeName(cur()) && !IsMember) ||
        isTypeNameBeforeColons(cur(), peek())) {
      // A class name in an expression starts a value of that class.
      llvm::StringRef TypeName = consume().getText();
      // "Ts...[I]{}", "Ts...[I](x)": a value of one element of a pack of
      // types, as in C++26.
      if (cur().is(tok::ellipsis) && peek().is(tok::l_square) &&
          findPackName(TypeName)) {
        dropPackUse(TypeName);
        consume();
        consume();
        Expr *Index = parseExpression();
        if (!Index || !expect(tok::r_square, "to close the index of the pack"))
          return nullptr;
        TypeRepr *Type = Ctx.create<PackIndexTypeRepr>(
            TypeName, /*IsConst=*/false, Index, rangeFrom(Start));
        return parseValueOfType(Type, Start, TypeName + "...[...]");
      }
      // "vector<int32_t>{}"
      llvm::SmallVector<TypeRepr *, 2> TemplateArgs;
      bool HasTemplateArgs =
          cur().is(tok::less) && isTemplateName("", TypeName);
      if (HasTemplateArgs && !parseTemplateArgs(TemplateArgs))
        return nullptr;
      TypeRepr *Type = Ctx.create<NamedTypeRepr>(
          TypeName, /*IsConst=*/false, rangeFrom(Start), llvm::StringRef(),
          Ctx.copyArray<TypeRepr *>(TemplateArgs), HasTemplateArgs);
      Type = parseMemberTypes(Type, "", TypeName, Start);
      if (!Type)
        return nullptr;
      if (cur().is(tok::coloncolon))
        return parseEnumerator(Type, Start);
      return parseValueOfType(Type, Start, TypeName);
    }
    // std::move is the one piece of the standard library the language
    // itself depends on. Until modules and templates exist to write it in
    // Kern, the compiler provides it.
    // Without "std::", after a using-declaration, a call of one is an
    // ordinary call for now: a member function of that name comes first,
    // and only semantic analysis knows (TypedChecker::stdBuiltin).
    bool WithStd = atStd() && isBuiltinStdName(peek(2));
    bool IsUsed = !WithStd && isUsedStdName();
    bool IsUsedFn = IsUsed && isStdFunctionName(cur().getText());
    if (WithStd || (IsUsed && !IsUsedFn)) {
      if (WithStd) {
        consume();
        consume();
      } else {
        rejectTwoMeanings(cur());
      }
      if (cur().is(tok::identifier) && findBuiltinFn(cur().getText()))
        return parseBuiltinCall(Start);
      if (cur().is(tok::identifier) && findTypeTrait(cur().getText()))
        return parseTypeTrait(Start);
      if (cur().is(tok::identifier) && cur().getText() == "forward") {
        consume();
        if (!expect(tok::less, "after 'std::forward': the template parameter "
                               "the argument was declared with, as in "
                               "'std::forward<T>(x)'"))
          return nullptr;
        TypeRepr *Type = parseTypeId();
        if (!Type || !consumeTemplateClose("after the type") ||
            !expect(tok::l_paren, "after 'std::forward<...>'"))
          return nullptr;
        Expr *Operand = parseExpression();
        if (!Operand || !expect(tok::r_paren, "to close 'std::forward<...>('"))
          return nullptr;
        return Ctx.create<MoveExpr>(Operand, rangeFrom(Start), Type);
      }
      if (cur().isNot(tok::identifier)) {
        errorAtCur("expected a name after 'std::'");
        return nullptr;
      }
      consume(); // move
      if (!expect(tok::l_paren, "after 'std::move'"))
        return nullptr;
      Expr *Operand = parseExpression();
      if (!Operand)
        return nullptr;
      if (cur().is(tok::comma)) {
        errorAtCur("'std::move' takes one argument; to move the elements of "
                   "a container somewhere else, write 'std::copy(v | "
                   "std::views::as_rvalue, out)'");
        return nullptr;
      }
      if (!expect(tok::r_paren, "to close 'std::move('"))
        return nullptr;
      return Ctx.create<MoveExpr>(Operand, rangeFrom(Start));
    }
    // "geom::area(s)" and "geom::Point{1, 2}": a name from another
    // module.
    if (QualifiedName Q; peekQualifiedName(Q))
      return parseQualifiedPrimary(Q, Start);
    llvm::StringRef Name = consume().getText();
    // "max<int32_t>(a, b)": the name of a function template followed by
    // '<' starts template arguments. Not where nothing closes them and no
    // type follows: "x < y" with a member x of a base of the class around,
    // which is not known here.
    llvm::SmallVector<TypeRepr *, 2> TemplateArgs;
    bool HasTemplateArgs =
        cur().is(tok::less) && !isLocalName(Name) &&
        !llvm::is_contained(MemberNames, Name) &&
        (IsUsedFn || isTemplateName("", Name)) &&
        (templateArgsLength(0) != 0 || typeNameLength(1) != 0 ||
         peek(1).isNot(tok::identifier));
    if (HasTemplateArgs && !parseTemplateArgs(TemplateArgs))
      return nullptr;
    auto *Ref =
        Ctx.create<DeclRefExpr>(Name, rangeFrom(Start), llvm::StringRef(),
                                Ctx.copyArray<TypeRepr *>(TemplateArgs),
                                HasTemplateArgs);
    if (IsUsedFn && cur().is(tok::l_paren))
      Ref->setStdBuiltin();
    noteNameUse(Name, Ref->getRange());
    // A name that is not a pack of the template can be a member pack of
    // the class.
    size_t Depth = localDepth(Name);
    DeepestLocal = std::max(DeepestLocal, Depth);
    if (const PackName *P = findPackName(Name); !P && !HasTemplateArgs)
      PackUses.push_back({llvm::StringRef(), Ref, Depth});
    else if (P && P->IsVariable)
      PackUses.push_back({Name, nullptr, Depth});
    return Ref;
  }
  case tok::kw_static_cast:
    return parseNamedCast(CastKind::Static);
  case tok::kw_reinterpret_cast:
    return parseNamedCast(CastKind::Reinterpret);
  case tok::kw_const_cast:
    return parseNamedCast(CastKind::Const);
  case tok::kw_dynamic_cast:
    return parseNamedCast(CastKind::Dynamic);
  case tok::kw_this:
    consume();
    if (!InUnevaluated)
      noteThisUse(Start);
    return Ctx.create<ThisExpr>(rangeFrom(Start));
  case tok::l_square:
    return parseLambda();
  case tok::l_paren: {
    if (cStyleCastLength() != 0)
      return parseCStyleCast();

    consume();
    size_t Mark = PackUses.size();
    if (cur().is(tok::ellipsis)) {
      // "(... + args)"
      consume();
      std::optional<BinaryOpInfo> Info = getBinaryOpInfo(cur().getKind());
      if (!Info) {
        errorAtCur("expected a binary operator after '...' in a fold, as in "
                   "'(... + args)'");
        return nullptr;
      }
      llvm::SMLoc OpLoc = consume().getLocation();
      Expr *Pattern = parseBinary(Info->Prec + 1);
      if (!Pattern || !checkFoldOperand(Pattern) ||
          !expect(tok::r_paren, "to close the fold"))
        return nullptr;
      llvm::ArrayRef<llvm::StringRef> Packs = takePackUses(Mark);
      if (!checkNamesPack(Packs, Start))
        return nullptr;
      return Ctx.create<FoldExpr>(Info->Op, Pattern, nullptr,
                                  /*PackOnLeft=*/false, Packs, TakenCandidates,
                                  OpLoc, rangeFrom(Start));
    }
    Expr *Inner = parseExpression();
    if (!Inner)
      return nullptr;
    if (((cur().is(tok::comma) && peek().is(tok::ellipsis)) ||
         (getBinaryOpInfo(cur().getKind()) && peek().is(tok::ellipsis))) &&
        !checkFoldOperand(Inner))
      return nullptr;
    if (cur().is(tok::comma) && peek().is(tok::ellipsis)) {
      // "(f(args), ...)": one after the other.
      llvm::SMLoc OpLoc = consume().getLocation();
      llvm::SMLoc Ellipsis = consume().getLocation();
      if (!expect(tok::r_paren, "to close the fold; with a comma only "
                                "'(expression, ...)' can be written"))
        return nullptr;
      llvm::ArrayRef<llvm::StringRef> Packs = takePackUses(Mark);
      if (!checkNamesPack(Packs, Ellipsis))
        return nullptr;
      return Ctx.create<FoldExpr>(std::nullopt, Inner, nullptr,
                                  /*PackOnLeft=*/true, Packs, TakenCandidates,
                                  OpLoc, rangeFrom(Start));
    }
    if (std::optional<BinaryOpInfo> Info = getBinaryOpInfo(cur().getKind());
        Info && peek().is(tok::ellipsis)) {
      // "(args + ...)", "(args + ... + x)", "(x + ... + args)"
      llvm::ArrayRef<llvm::StringRef> Left = takePackUses(Mark);
      llvm::ArrayRef<Expr *> LeftCandidates = TakenCandidates, RightCandidates;
      llvm::SMLoc OpLoc = consume().getLocation();
      llvm::SMLoc Ellipsis = consume().getLocation();
      Expr *Other = nullptr;
      llvm::ArrayRef<llvm::StringRef> Right;
      if (cur().isNot(tok::r_paren)) {
        std::optional<BinaryOpInfo> Second = getBinaryOpInfo(cur().getKind());
        if (!Second || Second->Op != Info->Op) {
          errorAtCur("the operator on both sides of '...' in a fold must be "
                     "the same");
          return nullptr;
        }
        consume();
        Other = parseBinary(Info->Prec + 1);
        if (!Other || !checkFoldOperand(Other))
          return nullptr;
        Right = takePackUses(Mark);
        RightCandidates = TakenCandidates;
      }
      if (!expect(tok::r_paren, "to close the fold"))
        return nullptr;
      // The side that names a pack is the one that is expanded.
      bool PackOnLeft = !Left.empty() || !Other;
      if (Other && !Left.empty() && !Right.empty()) {
        error(OpLoc, "only one side of '...' in a fold can name a parameter "
                     "pack");
        return nullptr;
      }
      // Neither side names a pack of the template: one of them can have
      // a member pack in it, which semantic analysis finds.
      bool SideOpen = Other && Left.empty() && Right.empty();
      if (SideOpen)
        PackOnLeft = true;
      TakenCandidates = SideOpen || PackOnLeft ? LeftCandidates : RightCandidates;
      if (SideOpen && LeftCandidates.empty())
        TakenCandidates = RightCandidates; // only for the check below
      if (!checkNamesPack(PackOnLeft ? Left : Right, Ellipsis))
        return nullptr;
      auto *Fold = Ctx.create<FoldExpr>(
          Info->Op, PackOnLeft ? Inner : Other, PackOnLeft ? Other : Inner,
          PackOnLeft, PackOnLeft ? Left : Right,
          PackOnLeft ? LeftCandidates : RightCandidates, OpLoc,
          rangeFrom(Start));
      if (SideOpen)
        Fold->setSideOpen(RightCandidates);
      return Fold;
    }
    Inner = rejectComma(
        Inner, "evaluate the first expression in a statement of its own");
    if (!Inner)
      return nullptr;
    if (!expect(tok::r_paren, "to close the parenthesized expression"))
      return nullptr;
    return Ctx.create<ParenExpr>(Inner, rangeFrom(Start));
  }
  default:
    break;
  }

  // int64_t(x): a functional cast to a built-in type.
  if (std::optional<BuiltinTypeKind> BK = getCastableBuiltin(cur().getKind())) {
    llvm::StringRef TypeName = consume().getText();
    TypeRepr *Type =
        Ctx.create<BuiltinTypeRepr>(*BK, /*IsConst=*/false, rangeFrom(Start));
    if (cur().is(tok::l_brace)) // int32_t{}, double{x}
      return parseInitList(Type, Start);
    if (!expect(tok::l_paren, "after '" + TypeName +
                                  "'; a type in an expression must be a cast "
                                  "such as '" + TypeName + "(x)'"))
      return nullptr;
    llvm::SmallVector<Expr *, 1> Args;
    if (!parseCallArgs(Args))
      return nullptr;
    if (Args.size() == 1 && !llvm::isa<PackExpansionExpr>(Args[0]))
      return Ctx.create<CastExpr>(CastKind::Functional, Type, Args[0],
                                  rangeFrom(Start));
    // "int32_t()" is zero, as "int32_t{}" is.
    auto *List = Ctx.create<InitListExpr>(Type, Ctx.copyArray<Expr *>(Args),
                                          rangeFrom(Start));
    List->setParenthesized();
    return List;
  }

  // "auto(x)", "auto{x}": a copy of x, of its type without const and
  // reference (C++23).
  if (cur().is(tok::kw_auto) && peek().isOneOf(tok::l_paren, tok::l_brace)) {
    consume();
    TypeRepr *Type = Ctx.create<BuiltinTypeRepr>(
        BuiltinTypeKind::Auto, /*IsConst=*/false, rangeFrom(Start));
    return parseValueOfType(Type, Start, "auto");
  }

  // "operator+(a, b)": the operator function named, as any function is.
  if (cur().is(tok::kw_operator)) {
    llvm::StringRef Name = parseOperatorName(CalledConversion);
    if (Name.empty())
      return nullptr;
    noteNameUse(Name, rangeFrom(Start));
    // "operator+<int64_t>(a, b)"
    llvm::SmallVector<TypeRepr *, 2> Args;
    if (cur().isNot(tok::less))
      return Ctx.create<DeclRefExpr>(Name, rangeFrom(Start));
    if (!parseTemplateArgs(Args))
      return nullptr;
    return Ctx.create<DeclRefExpr>(Name, rangeFrom(Start), llvm::StringRef(),
                                   Ctx.copyArray<TypeRepr *>(Args),
                                   /*HasTemplateArgs=*/true);
  }
  if (cur().is(tok::l_brace)) {
    // "x = {1, 2}", "f({})", "return {a, b};" (spec §3.2).
    errorAtCur(UntypedBraces);
    skipBalanced();
    return nullptr;
  }
  if (cur().is(tok::kw_delete))
    errorAtCur("'delete' is not part of Kern as an operator; "
               "'std::unique_ptr' destroys and frees what it owns, "
               "'std::destroy_at' and 'std::deallocate' do one of the two");
  else if (tok::isKeyword(cur().getKind()))
    errorAtCur("expected an expression; '" + cur().getText() +
               "' is a keyword in Kern, not a name");
  else
    errorAtCur("expected an expression");
  return nullptr;
}

//===----------------------------------------------------------------------===//
// Lambdas
//===----------------------------------------------------------------------===//

void Parser::noteNameUse(llvm::StringRef Name, llvm::SMRange Range) {
  if (OpenLambdas.empty())
    return;
  // The innermost declaration of the name, if one of the open lambdas
  // declares it: every lambda opened after that uses a name from outside.
  size_t DeclaredAt = localDepth(Name);
  for (OpenLambda &L : OpenLambdas) {
    if (L.LocalsBase < DeclaredAt)
      continue;
    auto *Seen =
        llvm::find_if(L.Uses, [&](const NameUse &U) { return U.Name == Name; });
    bool Unevaluated = InUnevaluated || L.InLocalClass;
    if (Seen == L.Uses.end())
      L.Uses.push_back({Name, Range, /*AddressTaken=*/false, Unevaluated});
    else if (Seen->Unevaluated && !Unevaluated) {
      // Reported, if it is not captured, where the variable is needed.
      Seen->Unevaluated = false;
      Seen->Range = Range;
    }
  }
}

void Parser::noteExpanded(llvm::StringRef Name) {
  size_t DeclaredAt = localDepth(Name);
  for (OpenLambda &L : OpenLambdas) {
    if (L.LocalsBase < DeclaredAt)
      continue;
    for (NameUse &U : L.Uses)
      if (U.Name == Name)
        U.Expanded = true;
  }
}

void Parser::noteAddressTaken(llvm::StringRef Name) {
  size_t DeclaredAt = localDepth(Name);
  for (OpenLambda &L : OpenLambdas) {
    if (L.LocalsBase < DeclaredAt || L.InLocalClass)
      continue;
    for (NameUse &U : L.Uses)
      if (U.Name == Name)
        U.AddressTaken = true;
  }
}

void Parser::noteThisUse(llvm::SMLoc Loc) {
  for (OpenLambda &L : OpenLambdas)
    if (!L.ThisUse.isValid() && !L.InLocalClass)
      L.ThisUse = Loc;
}

EnumeratorExpr *Parser::noteQualifiedUse(EnumeratorExpr *E) {
  if (!InUnevaluated)
    for (OpenLambda &L : OpenLambdas)
      if (!L.InLocalClass)
        L.QualifiedUses.push_back(E);
  return E;
}

// The initializer of an init-capture: "= e", "{e}" or "(e)". The type
// of the member is deduced from e, as for "auto x = e;", "auto x{e};"
// and "auto x(e);", which all give the same type and value here: a
// deduced type has no narrowing, and the copy is never 'explicit'.
Expr *Parser::parseCaptureInitializer() {
  if (tryConsume(tok::equal))
    return parseAssignment();
  bool Brace = cur().is(tok::l_brace);
  tok::TokenKind Close = Brace ? tok::r_brace : tok::r_paren;
  llvm::SMLoc Open = consume().getLocation();
  if (cur().is(Close)) {
    error(Open, "a capture needs a value to deduce its type from; write "
                "one between the brackets");
    return nullptr;
  }
  Expr *Init = parseAssignment();
  if (!Init)
    return nullptr;
  if (cur().is(tok::comma)) {
    errorAtCur("a capture is initialized from one value, and its type is "
               "deduced from it");
    // Go on with the first value, so the lambda is still checked.
    while (cur().isNot(Close) && cur().isNot(tok::eof)) {
      if (cur().isOneOf(tok::l_paren, tok::l_square, tok::l_brace))
        skipBalanced();
      else
        consume();
    }
  }
  if (!expect(Close, "after the value of the capture"))
    return nullptr;
  return Init;
}

// capture:
//   identifier ('=' expression | '{' expression '}' | '(' expression ')')?
//   '&' identifier ('=' expression)?
//   'this'
//   '*' 'this'
bool Parser::parseLambdaCapture(
    llvm::SmallVectorImpl<LambdaCapture> &Captures) {
  llvm::SMLoc Start = cur().getLocation();
  if (cur().is(tok::kw_this)) {
    consume();
    noteThisUse(Start);
    Captures.push_back({LambdaCapture::This, {}, rangeFrom(Start)});
    return true;
  }
  if (cur().is(tok::star) && peek().is(tok::kw_this)) {
    consume();
    consume();
    noteThisUse(Start);
    Captures.push_back({LambdaCapture::CopyThis, {}, rangeFrom(Start)});
    return true;
  }
  bool ByRef = tryConsume(tok::amp);
  // "...ys = std::move(xs)": a pack made from a pack (C++20).
  llvm::SMLoc InitPack;
  if (cur().is(tok::ellipsis))
    InitPack = consume().getLocation();
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a capture: a variable's name, '&' and a name, "
               "'this' or '*this'");
    return false;
  }
  size_t Mark = PackUses.size();
  Token Name = consume();
  LambdaCapture C{ByRef ? LambdaCapture::Ref : LambdaCapture::Copy,
                  Name.getText(), Name.getRange()};
  // "xs...", "&xs...": a parameter pack, each element captured.
  if (cur().is(tok::ellipsis)) {
    llvm::SMLoc Ellipsis = consume().getLocation();
    PackUses.resize(std::min(Mark, PackUses.size()));
    if (InitPack.isValid() || !findPackName(Name.getText())) {
      error(Ellipsis, InitPack.isValid()
                          ? llvm::Twine("'...' is written once, in front of "
                                        "the name: '...") +
                                Name.getText() + " = ...'"
                          : "'" + Name.getText() +
                                "' is not a parameter pack, so '...' cannot "
                                "follow it");
      return false;
    }
    C.IsPack = true;
    noteNameUse(Name.getText(), Name.getRange());
    noteExpanded(Name.getText());
    C.Range = rangeFrom(Start);
    Captures.push_back(C);
    return true;
  }
  // "[x]" with x a pack: one element, inside an expansion of the pack
  // around the lambda, so the use stays for that expansion.
  if (InitPack.isValid()) {
    PackUses.resize(std::min(Mark, PackUses.size()));
    if (!cur().isOneOf(tok::equal, tok::l_brace, tok::l_paren)) {
      errorAtCur("expected '=', '{' or '(' after the name of a pack made in "
                 "the capture list: '..." + Name.getText().str() + " = ...'");
      return false;
    }
    Mark = PackUses.size();
    C.Init = parseCaptureInitializer();
    if (!C.Init)
      return false;
    C.Packs = takePackUses(Mark);
    C.Candidates = TakenCandidates;
    if (!checkNamesPack(C.Packs, InitPack))
      return false;
    C.IsPack = true;
    C.Range = rangeFrom(Start);
    Captures.push_back(C);
    return true;
  }
  if (cur().isOneOf(tok::equal, tok::l_brace, tok::l_paren)) {
    // "x = e", "x{e}", "x(e)": e belongs to the enclosing code.
    C.Init = parseCaptureInitializer();
    if (!C.Init)
      return false;
  } else {
    noteNameUse(Name.getText(), Name.getRange());
    if (const PackName *P = findPackName(Name.getText()); P && P->IsVariable)
      PackUses.push_back({Name.getText(), nullptr, localDepth(Name.getText())});
  }
  C.Range = rangeFrom(Start);
  Captures.push_back(C);
  return true;
}

// lambda:
//   '[' captures? ']' ('<' template-params '>')? ('(' params? ')')?
//   'mutable'? ('->' type)? compound-stmt
// captures:
//   ('=' | '&') (',' capture)*
//   capture (',' capture)*
Expr *Parser::parseLambda() {
  llvm::SMLoc Start = consume().getLocation(); // '['
  auto Default = LambdaExpr::Default::None;
  llvm::SMLoc DefaultLoc;
  if ((cur().is(tok::equal) || cur().is(tok::amp)) &&
      (peek().is(tok::comma) || peek().is(tok::r_square))) {
    Default = cur().is(tok::equal) ? LambdaExpr::Default::Copy
                                   : LambdaExpr::Default::Ref;
    DefaultLoc = consume().getLocation();
    if (cur().is(tok::comma))
      consume();
    else if (cur().isNot(tok::r_square)) {
      errorAtCur("expected ',' or ']' after the default capture");
      return nullptr;
    }
  }
  llvm::SmallVector<LambdaCapture, 4> Captures;
  if (cur().isNot(tok::r_square)) {
    do {
      if ((cur().is(tok::equal) || cur().is(tok::amp)) &&
          (peek().is(tok::comma) || peek().is(tok::r_square))) {
        errorAtCur("the default capture, '=' or '&', comes first in the "
                   "capture list");
        return nullptr;
      }
      if (!parseLambdaCapture(Captures))
        return nullptr;
    } while (tryConsume(tok::comma));
  }
  if (!expect(tok::r_square, "to close the capture list"))
    return nullptr;

  // From here on the names belong to the lambda.
  OpenLambdas.emplace_back(LambdaLocals.size());
  llvm::SaveAndRestore<bool> Evaluated(InUnevaluated, false);
  llvm::scope_exit Close([this, Locals = LocalNames.size()] {
    LocalNames.truncate(Locals);
    LambdaLocals.truncate(OpenLambdas.back().LocalsBase);
    OpenLambdas.pop_back();
  });
  // A pack made in the capture list is a pack in the body: "ys...".
  size_t OuterPackNames = PackNames.size();
  llvm::scope_exit DropPacks(
      [this, OuterPackNames] { PackNames.truncate(OuterPackNames); });
  for (const LambdaCapture &C : Captures) {
    if (C.Init)
      noteLocalName(C.Name);
    if (C.Init && C.IsPack)
      PackNames.push_back({C.Name, /*IsVariable=*/true});
  }
  unsigned Index = NumLambdas++;
  llvm::SaveAndRestore<unsigned> Locals(NumLocals, 0);
  size_t FirstInvented = InventedParams.size();
  size_t OuterPacks = PackUses.size();
  llvm::SmallVector<llvm::StringRef, 4> OuterTypeNames(TemplateParams.begin(),
                                                       TemplateParams.end());
  llvm::scope_exit Restore([&] {
    TemplateParams.assign(OuterTypeNames.begin(), OuterTypeNames.end());
    InventedParams.resize(std::min(FirstInvented, InventedParams.size()));
    // What the lambda declares itself is no pack for an expansion around
    // it.
    size_t Inner = OpenLambdas.back().LocalsBase;
    DeepestLocal = std::min(DeepestLocal, Inner);
    PackUses.erase(
        std::remove_if(PackUses.begin() + std::min(OuterPacks, PackUses.size()),
                       PackUses.end(),
                       [&](const PackUse &U) { return U.Depth > Inner; }),
        PackUses.end());
  });

  // "[]<typename T>(T x)"
  llvm::SmallVector<TemplateParam, 2> Params;
  Expr *Requires = nullptr;
  bool Explicit = false;
  if (cur().is(tok::less)) {
    llvm::SMLoc Less = consume().getLocation();
    llvm::SmallVector<llvm::StringRef, 2> TypeParams;
    if (!parseTemplateParams(Less, Params, TypeParams, Requires))
      return nullptr;
    TemplateParams.append(TypeParams.begin(), TypeParams.end());
    for (const TemplateParam &P : Params)
      noteLocalName(P.Name);
    Explicit = true;
    // "[]<typename T> requires C<T> (T x)"
    if (tryConsume(tok::kw_requires)) {
      llvm::SaveAndRestore<bool> InTemplateNow(InTemplate, true);
      Expr *Clause = parseConstraintClause();
      if (!Clause)
        return nullptr;
      Requires = makeConjunction(Requires, Clause);
    }
  }
  llvm::SaveAndRestore<bool> InTemplateNow(InTemplate, InTemplate || Explicit);

  llvm::SmallVector<ParamDecl *, 4> CallParams;
  llvm::SMLoc ParamsLoc = cur().getLocation();
  bool ExplicitObject = false;
  if (tryConsume(tok::l_paren)) {
    llvm::SaveAndRestore<const char *> AutoParams(NoAutoParams, nullptr);
    ObjectParamAllowed = true;
    ObjectParamSeen = false;
    if (cur().isNot(tok::r_paren)) {
      do {
        if (cur().is(tok::ellipsis)) {
          errorAtCur("a lambda cannot take C variadic arguments; to take any "
                     "number of arguments write 'auto... args'");
          consume();
          break;
        }
        ParamDecl *P = parseParam();
        if (!P)
          return nullptr;
        CallParams.push_back(P);
        noteLocalName(P->getName());
      } while (tryConsume(tok::comma));
      ExplicitObject = std::exchange(ObjectParamSeen, false);
      if (!checkDefaultArgOrder(CallParams))
        return nullptr;
    }
    ObjectParamAllowed = false;
    if (!expect(tok::r_paren, "to close the parameter list"))
      return nullptr;
  } else if (Explicit) {
    errorAtCur("expected '(' and the parameters after the template "
               "parameters");
    return nullptr;
  }
  // The specifiers, in any order, each once (C++23). "constexpr" says
  // what every lambda is already (spec §10); "static" what one that
  // captures nothing is already, and makes a generic one so too.
  // "consteval" makes its operator() an immediate function (C++20).
  bool Mutable = false, Static = false, Constexpr = false, Consteval = false;
  llvm::SMLoc StaticLoc;
  while (cur().isOneOf(tok::kw_mutable, tok::kw_static, tok::kw_constexpr,
                       tok::kw_consteval)) {
    bool &Seen = cur().is(tok::kw_mutable)    ? Mutable
                 : cur().is(tok::kw_static)   ? Static
                 : cur().is(tok::kw_consteval) ? Consteval
                                               : Constexpr;
    if (Seen) {
      errorAtCur("'" + cur().getText() + "' is written twice");
      return nullptr;
    }
    if (cur().is(tok::kw_static))
      StaticLoc = cur().getLocation();
    Seen = true;
    llvm::SMLoc At = consume().getLocation();
    if (Constexpr && Consteval) {
      error(At, "a consteval lambda is constexpr too: write one of "
                "'consteval' and 'constexpr'");
      return nullptr;
    }
  }
  if (ExplicitObject && (Static || Mutable)) {
    error(ParamsLoc, llvm::Twine("a lambda with an explicit object parameter "
                                 "cannot be '") +
                         (Static ? "static" : "mutable") +
                         "': the type of that parameter says how the lambda "
                         "is used");
    return nullptr;
  }
  if (Static && Mutable) {
    error(StaticLoc, "a static lambda has no object for 'mutable' to "
                     "change; write one of the two");
    return nullptr;
  }
  if (Static && (!Captures.empty() || Default != LambdaExpr::Default::None)) {
    error(StaticLoc, "a static lambda has no object to hold what it "
                     "captures; leave out 'static' or the captures");
    return nullptr;
  }
  dropNoexcept();
  if (cur().is(tok::kw_const)) {
    errorAtCur("the operator() of a lambda is const unless the lambda is "
               "'mutable'; 'const' is not written");
    return nullptr;
  }
  // Without "-> T" the body says what the lambda returns.
  TypeRepr *ReturnType = nullptr;
  if (tryConsume(tok::arrow)) {
    ReturnType = parseTypeId();
    if (!ReturnType)
      return nullptr;
  } else {
    ReturnType = Ctx.create<BuiltinTypeRepr>(BuiltinTypeKind::Auto,
                                             /*IsConst=*/false,
                                             llvm::SMRange(ParamsLoc,
                                                           ParamsLoc));
  }
  // "[](auto x) requires C<decltype(x)> { ... }": a constraint on the
  // operator() template, after the template's own requires-clause.
  Expr *Trailing = nullptr;
  if (cur().is(tok::kw_requires)) {
    if (!Explicit && InventedParams.size() == FirstInvented && !InTemplate) {
      errorAtCur("a requires-clause is for a generic lambda or a lambda in "
                 "a template; there are no template arguments here to "
                 "require anything of");
      return nullptr;
    }
    consume();
    Trailing = parseConstraintClause();
    if (!Trailing)
      return nullptr;
  }
  if (cur().isNot(tok::l_brace)) {
    errorAtCur(cur().is(tok::l_square) && peek().is(tok::l_square)
                   ? "a lambda has no attributes"
                   : "expected '{' to start the body of the lambda");
    return nullptr;
  }
  CompoundStmt *Body;
  {
    llvm::SaveAndRestore<bool> ParseBody(SkipBodies, false);
    unsigned Before = Diags.getNumErrors() + NumDropped;
    Body = parseCompoundStmt();
    if (Body && Diags.getNumErrors() + NumDropped != Before)
      Body->setParseErrors();
  }
  if (!Body)
    return nullptr;

  auto *Call = Ctx.create<FunctionDecl>(
      ReturnType, "operator()", Start, Ctx.copyArray<ParamDecl *>(CallParams),
      Body, /*IsExternC=*/false, /*IsVariadic=*/false, rangeFrom(Start));
  // A static operator() has no object to be const.
  // With "this const auto& self" the parameter says whether it is.
  Call->setConst(!Mutable && !Static && !ExplicitObject);
  if (ExplicitObject)
    Call->setExplicitObject();
  if (Static)
    Call->setStatic();
  if (Consteval)
    Call->setConsteval();
  Call->setRequiresClause(Trailing);
  Call->setNumLocals(NumLocals);
  Decl *CallDecl = Call;
  if (Explicit && !checkPacksDeducible(Start, Params, Call, /*Lambda=*/true))
    return nullptr;
  if (Explicit || InventedParams.size() != FirstInvented)
    CallDecl = wrapInventedParams(Call, Params, Requires, FirstInvented, Start);

  OpenLambda &Own = OpenLambdas.back();
  auto *E = Ctx.create<LambdaExpr>(
      Default, DefaultLoc, Ctx.copyArray<LambdaCapture>(Captures), CallDecl,
      Mutable, Ctx.copyArray<NameUse>(Own.Uses), Own.ThisUse, Index,
      rangeFrom(Start));
  E->setQualifiedUses(Ctx.copyArray<EnumeratorExpr *>(Own.QualifiedUses));
  return E;
}
