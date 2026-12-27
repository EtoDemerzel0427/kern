#include "parse/Parser.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/raw_ostream.h"
#include <algorithm>

using namespace kern;

Parser::Parser(llvm::MutableArrayRef<Token> Tokens, ASTContext &Ctx,
               DiagnosticEngine &Diags)
    : Tokens(Tokens), PrevEnd(Tokens.front().getLocation()), Ctx(Ctx),
      Diags(Diags) {
  assert(!Tokens.empty() && Tokens.back().is(tok::eof) &&
         "token array must end with eof");
  prescanTypeNames();
}

// "struct [[nodiscard]] Name": where the name is.
size_t Parser::afterAttributes(llvm::ArrayRef<Token> Tokens, size_t I) {
  // "alignas(16)": the lexer reports it, and it is dropped.
  if (I + 1 < Tokens.size() && Tokens[I].getText() == "alignas" &&
      Tokens[I + 1].is(tok::l_paren))
    while (I < Tokens.size() && Tokens[I++].isNot(tok::r_paren))
      ;
  while (I + 1 < Tokens.size() && Tokens[I].is(tok::l_square) &&
         Tokens[I + 1].is(tok::l_square)) {
    while (I < Tokens.size() &&
           !Tokens[I].isOneOf(tok::r_square, tok::eof, tok::semi))
      ++I;
    while (I < Tokens.size() && Tokens[I].is(tok::r_square))
      ++I;
  }
  return I;
}

// "template<typename T, typename D = del<T>>": Open is the '<'; the
// result is the '>' or '>>' that closes the parameters. A default that
// compares values is in parentheses, which are skipped whole.
static size_t endOfTemplateParams(llvm::ArrayRef<Token> Tokens, size_t Open) {
  int Angles = 0;
  unsigned Parens = 0;
  size_t I = Open;
  // The value parameters declared so far, "size_t N": after one, '<' is
  // less-than, as in "bool B = N < 4".
  llvm::SmallVector<llvm::StringRef, 4> Values;
  for (; I + 1 < Tokens.size(); ++I) {
    const Token &Tok = Tokens[I];
    if (Tok.is(tok::identifier) && I > Open && Angles == 1 &&
        getBuiltinTypeKind(Tokens[I - 1].getKind()))
      Values.push_back(Tok.getText());
    if (Tok.isOneOf(tok::l_paren, tok::l_square))
      ++Parens;
    else if (Tok.isOneOf(tok::r_paren, tok::r_square) && Parens != 0)
      --Parens;
    else if (Parens != 0)
      continue;
    else if (Tok.isOneOf(tok::semi, tok::l_brace, tok::eof))
      break; // not a parameter list; the parser reports it
    else if (Tok.is(tok::less) && I > Open &&
             (Tokens[I - 1].isOneOf(tok::integer_literal, tok::r_paren) ||
              (Tokens[I - 1].is(tok::identifier) &&
               llvm::is_contained(Values, Tokens[I - 1].getText()))))
      continue;
    else if (Tok.is(tok::less))
      ++Angles;
    else if (Tok.is(tok::greater))
      --Angles;
    else if (Tok.is(tok::greatergreater))
      Angles -= 2;
    if (Angles <= 0)
      break;
  }
  return I;
}

// After "template<...>": the name the template declares, or an empty
// string for a specialization of another module's template. J is the
// first token after the parameters.
static llvm::StringRef templateHeadName(llvm::ArrayRef<Token> Tokens,
                                        size_t J) {
  // "concept Name = ...;"
  if (J + 1 < Tokens.size() && Tokens[J].is(tok::kw_concept))
    return Tokens[J + 1].is(tok::identifier) ? Tokens[J + 1].getText()
                                             : llvm::StringRef();
  // "using Name = ...;" with or without a requires-clause in front.
  for (size_t K = J; K + 1 < Tokens.size() &&
                     !Tokens[K].isOneOf(tok::semi, tok::l_brace, tok::eof,
                                        tok::kw_struct, tok::kw_class,
                                        tok::kw_union);
       ++K)
    if (Tokens[K].is(tok::kw_using))
      return Tokens[K + 1].is(tok::identifier) ? Tokens[K + 1].getText()
                                               : llvm::StringRef();
  auto SkipBalanced = [&](tok::TokenKind Open, tok::TokenKind Close) {
    unsigned Depth = 0;
    for (; J < Tokens.size() && Tokens[J].isNot(tok::eof); ++J) {
      if (Tokens[J].is(Open))
        ++Depth;
      else if (Tokens[J].is(Close) && --Depth == 0) {
        ++J;
        return;
      }
    }
  };
  // Up to the body or the ';'. A requires-clause may come first, and has
  // parentheses and braces of its own: "requires (A<T> || B<T>)",
  // "requires requires(T x) { x.f(); }".
  while (J < Tokens.size() &&
         !Tokens[J].isOneOf(tok::semi, tok::l_brace, tok::eof)) {
    if (Tokens[J].is(tok::kw_requires)) {
      ++J;
      if (J < Tokens.size() && Tokens[J].is(tok::l_paren))
        SkipBalanced(tok::l_paren, tok::r_paren);
      if (J < Tokens.size() && Tokens[J].is(tok::l_brace))
        SkipBalanced(tok::l_brace, tok::r_brace);
      continue;
    }
    // "[[deprecated("why")]]" has parentheses of its own.
    if (size_t After = Parser::afterAttributes(Tokens, J); After != J) {
      J = After;
      continue;
    }
    if (Tokens[J].isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union)) {
      size_t Name = Parser::afterAttributes(Tokens, J + 1);
      if (Name >= Tokens.size() || Tokens[Name].isNot(tok::identifier))
        return {};
      // "struct std::hash<Box<T>>" is a template of another module.
      if (Name + 1 < Tokens.size() && Tokens[Name + 1].is(tok::coloncolon))
        return {};
      return Tokens[Name].getText();
    }
    if (Tokens[J].is(tok::l_paren)) {
      // The parameter list of a function comes after its name.
      if (Tokens[J - 1].is(tok::identifier))
        return Tokens[J - 1].getText();
      SkipBalanced(tok::l_paren, tok::r_paren);
      continue;
    }
    // "constexpr bool x_v = ...;": a variable template, also a partial
    // specialization of one, "x_v<T*> = ...". Not "operator=".
    if (Tokens[J].is(tok::equal) && Tokens[J - 1].isNot(tok::kw_operator))
      break;
    ++J;
  }
  // A variable has no '(' before its '=' or its '{'; a function has.
  if (J >= Tokens.size() || !Tokens[J].isOneOf(tok::equal, tok::l_brace) ||
      Tokens[J - 1].is(tok::kw_operator))
    return {};
  size_t K = J - 1;
  if (Tokens[K].isOneOf(tok::greater, tok::greatergreater)) {
    int Depth = 0;
    for (; K > 0; --K) {
      if (Tokens[K].is(tok::greater))
        ++Depth;
      else if (Tokens[K].is(tok::greatergreater))
        Depth += 2;
      else if (Tokens[K].is(tok::less) && --Depth == 0)
        break;
    }
    --K;
  }
  return Tokens[K].is(tok::identifier) ? Tokens[K].getText()
                                       : llvm::StringRef();
}

// One pass over the tokens, keeping track of which class body each brace
// opens. A declaration that brings in a name announces itself with a
// keyword ("struct", "enum class", "using", "template", "concept"), so only
// those are read; everything else, function bodies included, is stepped
// over. Nothing here needs to know what a name is, so '<' is only ever
// read in "template<...>", where it can only open the parameters.
void Parser::skimDeclarations(llvm::ArrayRef<Token> Tokens,
                              DeclSkeleton &Out) {
  // What each open brace belongs to: the path of the class for the body
  // of a class ("Outer::Inner"), nothing for every other brace.
  llvm::SmallVector<std::string, 8> Braces;
  // The class whose "struct Name" has been seen and whose '{' has not.
  std::string Opening;
  // Where a declaration names something: at namespace scope, or directly
  // inside the body of a class. Inside a function a type is a name of the
  // block it is in, which the parser learns when it gets there.
  auto InClass = [&] { return !Braces.empty() && !Braces.back().empty(); };
  auto Scope = [&] { return InClass() ? Braces.back() : std::string(); };
  auto AddType = [&](llvm::StringRef Name) {
    if (Braces.empty())
      Out.Types.push_back(Name.str());
    else if (InClass())
      Out.Types.push_back(Braces.back() + "::" + Name.str());
  };
  for (size_t I = 0; I + 1 < Tokens.size(); ++I) {
    if (Tokens[I].is(tok::l_brace)) {
      // "export { ... }" is an error, and what is in it is declared.
      if (I && Tokens[I - 1].is(tok::kw_export))
        continue;
      Braces.push_back(Opening);
      Opening = {};
    } else if (Tokens[I].is(tok::r_brace) && !Braces.empty()) {
      Braces.pop_back();
    } else if (Tokens[I].is(tok::semi)) {
      Opening = {};
    }
    if (Tokens[I].is(tok::kw_enum) && Tokens[I + 1].is(tok::kw_class)) {
      size_t Name = afterAttributes(Tokens, I + 2);
      if (Name < Tokens.size() && Tokens[Name].is(tok::identifier))
        AddType(Tokens[Name].getText());
      ++I;
      continue;
    }
    // "template<class T>" does not define a class named T. What follows
    // the parameters is read on from there.
    if (Tokens[I].is(tok::kw_template) && Tokens[I + 1].is(tok::less)) {
      bool Explicit = I + 2 < Tokens.size() && Tokens[I + 2].is(tok::greater);
      I = endOfTemplateParams(Tokens, I + 1);
      // "template<>": a specialization of a template declared elsewhere.
      if (!Explicit)
        if (llvm::StringRef Name = templateHeadName(Tokens, I + 1);
            !Name.empty()) {
          Out.Templates.push_back(Name.str());
          if (!Braces.empty())
            Out.Templates.push_back("." + Name.str());
        }
      continue;
    }
    // "friend class X;" names a class declared elsewhere.
    if (size_t Name = afterAttributes(Tokens, I + 1);
        Tokens[I].isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union) &&
        !(I > 0 && Tokens[I - 1].is(tok::kw_friend)) &&
        Name < Tokens.size() && Tokens[Name].is(tok::identifier)) {
      // "struct std::hash<Point>" specializes a template of another
      // module; it defines no name here. What is declared inside it is
      // still filed under the name of the template.
      size_t Last = Name;
      while (Last + 2 < Tokens.size() && Tokens[Last + 1].is(tok::coloncolon) &&
             Tokens[Last + 2].is(tok::identifier))
        Last += 2;
      std::string Around = Scope();
      if (Last != Name)
        Opening = Tokens[Last].getText().str();
      else if (Braces.empty() || InClass())
        // "struct Node" inside a class: "List::Node".
        Opening = Around.empty() ? Tokens[Name].getText().str()
                                 : Around + "::" + Tokens[Name].getText().str();
      else
        Opening = {}; // inside a function
      if (Last == Name && !Opening.empty())
        Out.Types.push_back(Opening);
      // The bases: "Shape", "Outer::Inner", "Box<T>". Those that are
      // classes of this module bring their member types along.
      size_t B = Last + 1;
      // Past "<...>" of a specialization, which names no base.
      if (B < Tokens.size() && Tokens[B].is(tok::less)) {
        int Depth = 0;
        for (; B < Tokens.size() && !Tokens[B].isOneOf(tok::l_brace,
                                                       tok::semi, tok::eof);
             ++B) {
          Depth += Tokens[B].is(tok::less) - Tokens[B].is(tok::greater) -
                   2 * Tokens[B].is(tok::greatergreater);
          if (Depth <= 0) {
            ++B;
            break;
          }
        }
      }
      if (B < Tokens.size() && Tokens[B].is(tok::identifier) &&
          Tokens[B].getText() == "final")
        ++B;
      if (!Opening.empty() && B + 1 < Tokens.size() &&
          Tokens[B].is(tok::colon)) {
        ++B;
        while (B + 1 < Tokens.size()) {
          while (Tokens[B].isOneOf(tok::kw_public, tok::kw_virtual))
            ++B;
          std::string Base;
          while (B < Tokens.size() && Tokens[B].is(tok::identifier)) {
            Base += Tokens[B].getText();
            if (B + 2 < Tokens.size() && Tokens[B + 1].is(tok::coloncolon) &&
                Tokens[B + 2].is(tok::identifier)) {
              Base += "::";
              B += 2;
              continue;
            }
            ++B;
            break;
          }
          if (!Base.empty())
            Out.Bases.push_back({Opening, Around, std::move(Base),
                                 B < Tokens.size() && Tokens[B].is(tok::less)});
          // On to the ',' before the next base, past template arguments.
          int Depth = 0;
          while (B < Tokens.size() && Tokens[B].isNot(tok::l_brace) &&
                 Tokens[B].isNot(tok::semi) &&
                 !(Depth == 0 && Tokens[B].is(tok::comma))) {
            Depth += Tokens[B].is(tok::less) - Tokens[B].is(tok::greater);
            ++B;
          }
          if (B == Tokens.size() || Tokens[B].isNot(tok::comma))
            break;
          ++B;
        }
      }
    }
    // "using Id = uint64_t;", also after "template<...>". Directly
    // inside a class, "Class::Id".
    if (Tokens[I].is(tok::kw_using) && Tokens[I + 1].is(tok::identifier) &&
        afterAttributes(Tokens, I + 2) < Tokens.size() &&
        Tokens[afterAttributes(Tokens, I + 2)].is(tok::equal))
      AddType(Tokens[I + 1].getText());
    // "using geom::Point;", "namespace h = net::http;"
    if (Braces.empty() && Tokens[I].is(tok::kw_using)) {
      size_t At = I + 1;
      At += Tokens[At].is(tok::coloncolon);
      std::string Qualifier;
      while (At + 2 < Tokens.size() && Tokens[At].is(tok::identifier) &&
             Tokens[At + 1].is(tok::coloncolon)) {
        Qualifier +=
            (Qualifier.empty() ? "" : "::") + Tokens[At].getText().str();
        At += 2;
      }
      if (!Qualifier.empty() && Tokens[At].is(tok::identifier))
        Out.Usings.push_back(
            {std::move(Qualifier), Tokens[At].getText().str()});
    }
    if (Braces.empty() && Tokens[I].is(tok::kw_namespace) &&
        Tokens[I + 1].is(tok::identifier) && I + 3 < Tokens.size() &&
        Tokens[I + 2].is(tok::equal)) {
      // The text is put together where it is used (expandAlias).
      size_t First = I + 3 + Tokens[I + 3].is(tok::coloncolon), Last = First;
      while (Last + 2 < Tokens.size() && Tokens[Last + 1].is(tok::coloncolon))
        Last += 2;
      if (Tokens[First].is(tok::identifier) && Tokens[Last].is(tok::identifier))
        Out.Aliases.push_back(
            {Tokens[I + 1].getText(),
             llvm::StringRef(Tokens[First].getText().data(),
                             Tokens[Last].getText().end() -
                                 Tokens[First].getText().data()),
             Tokens[I + 1].getLocation()});
    }
    // "void show(const Printable auto& v)": a function at namespace scope
    // or in a class with 'auto' among its parameters is a template too.
    if ((Braces.empty() || InClass()) && Tokens[I].is(tok::identifier) &&
        Tokens[I + 1].is(tok::l_paren)) {
      unsigned Parens = 0;
      for (size_t J = I + 1; J < Tokens.size(); ++J) {
        if (Tokens[J].is(tok::l_paren))
          ++Parens;
        else if (Tokens[J].is(tok::r_paren) && --Parens == 0)
          break;
        else if (Tokens[J].isOneOf(tok::eof, tok::semi, tok::l_brace))
          break;
        else if (Tokens[J].is(tok::kw_auto) && Parens == 1) {
          Out.Templates.push_back(Tokens[I].getText().str());
          if (InClass())
            Out.Templates.push_back("." + Tokens[I].getText().str());
          break;
        }
      }
    }
  }
}

void Parser::DeclSkeleton::append(const DeclSkeleton &Other) {
  llvm::append_range(Types, Other.Types);
  llvm::append_range(Templates, Other.Templates);
  llvm::append_range(Bases, Other.Bases);
  llvm::append_range(Usings, Other.Usings);
  llvm::append_range(Aliases, Other.Aliases);
}

void Parser::namesOf(const DeclSkeleton &S, llvm::StringSet<> &Types,
                     llvm::StringSet<> &Templates) {
  for (const std::string &Name : S.Types)
    Types.insert(Name);
  for (const std::string &Name : S.Templates)
    Templates.insert(Name);
  // Inside "struct B : geom::Shape" the base is also called "Shape".
  for (const DeclSkeleton::Base &D : S.Bases)
    if (size_t At = D.Name.rfind("::"); At != std::string::npos && !D.Template)
      Types.insert(D.Derived + D.Name.substr(At));
  // Copy the member types of each base into the class derived from it,
  // until nothing changes: the base may itself have one. The bases of the
  // whole module are known by now, whichever file declares them.
  //
  // In "struct E { struct I : E {}; };" that has no end: E::I has the
  // members of E, so E::I::I is E::I again, and has them too. Of a base
  // in such a circle nothing is taken that was copied into one of its
  // members which is in a circle itself.
  llvm::StringMap<std::string> Copies; // to the name that is declared
  llvm::StringSet<> InCircle;
  auto OriginalOf = [&](llvm::StringRef Name) {
    auto It = Copies.find(Name);
    return It == Copies.end() ? Name.str() : It->second;
  };
  auto IsEndless = [&](llvm::StringRef Name, size_t Base) {
    if (!Copies.contains(Name))
      return false;
    for (size_t At = Name.find("::", Base); At != llvm::StringRef::npos;
         At = Name.find("::", At + 2))
      if (InCircle.contains(OriginalOf(Name.take_front(At))))
        return true;
    return false;
  };
  std::vector<std::string> BaseOf(S.Bases.size()); // found so far
  // Whether To is From, a base of it, or in one of them, however deep.
  auto Reaches = [&](llvm::StringRef From, llvm::StringRef To) {
    llvm::SmallVector<std::string, 8> Work{From.str()};
    llvm::StringSet<> Seen;
    while (!Work.empty()) {
      std::string At = Work.pop_back_val();
      if (!Seen.insert(At).second)
        continue;
      if (At == To || To.starts_with(At + "::"))
        return true;
      for (size_t I = 0; I != S.Bases.size(); ++I)
        if (!BaseOf[I].empty() &&
            (S.Bases[I].Derived == At ||
             llvm::StringRef(S.Bases[I].Derived).starts_with(At + "::")))
          Work.push_back(BaseOf[I]);
    }
    return false;
  };
  for (bool Changed = true; Changed;) {
    Changed = false;
    for (size_t I = 0; I != S.Bases.size(); ++I) {
      const DeclSkeleton::Base &D = S.Bases[I];
      // The base is looked for as the name is: in the classes around the
      // derived one, innermost first, then at namespace scope.
      std::string BasePath;
      for (llvm::StringRef Scope = D.Scope;;) {
        std::string Try =
            Scope.empty() ? D.Name : (Scope + "::" + D.Name).str();
        if (Types.contains(Try)) {
          BasePath = OriginalOf(Try);
          break;
        }
        if (Scope.empty())
          break;
        size_t At = Scope.rfind("::");
        Scope = At == llvm::StringRef::npos ? llvm::StringRef()
                                            : Scope.take_front(At);
      }
      if (BasePath.empty() || BasePath == D.Derived)
        continue;
      BaseOf[I] = BasePath;
      std::string Prefix = BasePath + "::";
      llvm::SmallVector<std::string, 4> Add;
      for (const auto &Entry : Types)
        if (Entry.getKey().starts_with(Prefix))
          Add.push_back(Entry.getKey().str());
      if (Add.empty())
        continue;
      bool Circle = Reaches(BasePath, D.Derived);
      if (Circle)
        InCircle.insert(D.Derived);
      for (const std::string &Name : Add) {
        if (Circle && IsEndless(Name, Prefix.size()))
          continue;
        std::string New = D.Derived + "::" + Name.substr(Prefix.size());
        if (!Types.insert(New).second)
          continue;
        Changed = true;
        Copies[New] = OriginalOf(Name);
      }
    }
  }
}

std::string Parser::describeOtherAttribute(llvm::StringRef Name) const {
  std::string Shown = "'[[" + Name.str() + "]]'";
  if (Name == "fallthrough")
    return "'[[fallthrough]];' is a statement at the end of a case of a "
           "switch";
  if (Name == "likely" || Name == "unlikely")
    return Shown + " goes in front of a branch of an 'if', the body of a "
                   "'while' or 'for', or a 'case'";
  // A promise nobody checks, and undefined behaviour if it is wrong.
  if (Name == "assume")
    return "Kern has no '[[assume]]', which is undefined behaviour where the "
           "condition is false; check it instead: 'if (!(...)) { "
           "std::panic(c\"...\"); }'";
  if (Name == "maybe_unused")
    return "Kern does not warn about names that are not used, so there is "
           "nothing for '[[maybe_unused]]' to turn off; remove it";
  return "unknown attribute '" + Name.str() +
         "'; the attributes of a declaration are '[[nodiscard]]', "
         "'[[noreturn]]', '[[deprecated]]' and '[[no_unique_address]]'";
}

// attribute:
//   identifier ('(' string-literal ')')?
bool Parser::parseAttribute(DeclAttributes &A) {
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected the name of an attribute");
    return false;
  }
  Token Name = consume();
  llvm::StringRef Text = Name.getText();
  bool *Known = Text == "nodiscard"           ? &A.Nodiscard
                : Text == "noreturn"          ? &A.Noreturn
                : Text == "no_unique_address" ? &A.NoUniqueAddress
                : Text == "deprecated"        ? &A.Deprecated
                                              : nullptr;
  if (!Known) {
    std::string Full = Text.str();
    if (cur().is(tok::coloncolon) && peek().is(tok::identifier))
      Full += "::" + peek().getText().str();
    error(Name.getLocation(), describeOtherAttribute(Full));
    return false;
  }
  if (*Known)
    error(Name.getLocation(), "'[[" + Text + "]]' is written twice");
  *Known = true;
  if (cur().isNot(tok::l_paren))
    return true;
  llvm::StringRef *Reason = Text == "nodiscard"    ? &A.NodiscardReason
                            : Text == "deprecated" ? &A.DeprecatedReason
                                                   : nullptr;
  if (!Reason) {
    errorAtCur("'[[" + Text + "]]' takes no arguments");
    return false;
  }
  consume();
  if (cur().isNot(tok::string_literal)) {
    errorAtCur("expected a string literal that says why, as in '[[" + Text +
               "(\"...\")]]'");
    return false;
  }
  // Shown as written: nothing reads its bytes.
  *Reason = consume().getText().drop_front().drop_back();
  return expect(tok::r_paren, "after the reason");
}

DeclAttributes Parser::parseAttributes() {
  DeclAttributes A;
  // The lexer has said that there is no 'alignas'.
  if (cur().is(tok::identifier) && cur().getText() == "alignas" &&
      peek().is(tok::l_paren)) {
    consume();
    skipBalanced();
  }
  while (cur().is(tok::l_square) && peek().is(tok::l_square)) {
    if (!A.Loc.isValid())
      A.Loc = cur().getLocation();
    size_t Open = Index;
    consume();
    consume();
    bool Good = parseAttribute(A);
    while (Good && tryConsume(tok::comma))
      Good = parseAttribute(A);
    if (Good && expect(tok::r_square, "to close the attribute") &&
        expect(tok::r_square, "to close the attribute"))
      continue;
    // What it goes with is parsed all the same.
    Index = Open;
    skipBalanced();
  }
  return A;
}

DeclAttributes Parser::parseTypeAttributes(const char *Of) {
  DeclAttributes A = parseAttributes();
  if (A.Noreturn)
    error(A.Loc, "'[[noreturn]]' goes in front of a function");
  if (A.NoUniqueAddress)
    error(A.Loc, "'[[no_unique_address]]' goes in front of a data member of "
                 "a class");
  if (A.Nodiscard && Of)
    error(A.Loc, "'[[nodiscard]]' goes in front of a function that returns a "
                 "value, or behind 'struct' for a class; " +
                     llvm::Twine(Of) + " can only be '[[deprecated]]'");
  A.Nodiscard &= !Of;
  A.Noreturn = A.NoUniqueAddress = false;
  return A;
}

void Parser::rejectAttributesOfType(DeclAttributes &A) {
  if (!A.Loc.isValid())
    return;
  const char *Name = A.Nodiscard ? "nodiscard" : "deprecated";
  if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union))
    error(A.Loc, "for a class the attribute goes behind '" + cur().getText() +
                     "': '" + cur().getText() + " [[" + Name + "]] Name'");
  else if (cur().is(tok::kw_enum))
    error(A.Loc, "for an enum the attribute goes behind 'enum class': 'enum "
                 "class [[" +
                     llvm::Twine(Name) + "]] Name'");
  else if (cur().is(tok::kw_using))
    error(A.Loc, "for a type alias the attribute goes behind its name: "
                 "'using Name [[deprecated]] = type;'");
  else
    return;
  A = {};
}

void Parser::setAttributes(Decl *D, const DeclAttributes &A) {
  if (A.Nodiscard || A.Noreturn || A.Deprecated)
    D->setAttributes(Ctx.create<DeclAttributes>(A));
}

void Parser::applyAttributes(Decl *D, DeclAttributes A) {
  if (!D || !A.Loc.isValid())
    return;
  if (auto *T = llvm::dyn_cast<TemplateDecl>(D))
    D = T->getPattern();
  auto *F = llvm::dyn_cast<FunctionDecl>(D);
  auto *Member = llvm::dyn_cast<FieldDecl>(D);
  if (A.Nodiscard && (!F || F->isDestructor())) {
    error(A.Loc, "'[[nodiscard]]' goes in front of a function that returns a "
                 "value, or behind 'struct' for a class");
    A.Nodiscard = false;
  }
  if (A.Noreturn && (!F || F->isConstructor() || F->isDestructor())) {
    error(A.Loc, "'[[noreturn]]' goes in front of a function");
    A.Noreturn = false;
  }
  if (A.NoUniqueAddress && !Member) {
    error(A.Loc, "'[[no_unique_address]]' goes in front of a data member of "
                 "a class");
    A.NoUniqueAddress = false;
  }
  if (A.NoUniqueAddress)
    Member->setNoUniqueAddress();
  setAttributes(D, A);
}

void Parser::checkSkimmed(llvm::SMLoc Loc, llvm::StringRef Name,
                          bool Template) {
  std::string Key = !Template && !ClassPath.empty()
                        ? ClassPath + "::" + Name.str()
                        : Name.str();
  if (Template ? TemplateNames.contains(Key) : TypeNames.contains(Key))
    return;
  error(Loc, "internal compiler error: '" + Key +
                 "' was not found when the declarations were read ahead of "
                 "parsing, so a use of it above this point may have been "
                 "misread; please report this");
}

void Parser::prescanTypeNames() {
  DeclSkeleton Own;
  skimDeclarations(Tokens, Own);
  namesOf(Own, TypeNames, TemplateNames);
  // An alias may be made from another one, whichever comes first.
  NamespaceAliases.assign(Own.Aliases.begin(), Own.Aliases.end());
  for (NamespaceAlias &A : NamespaceAliases) {
    // As source text it may have spaces in it.
    std::string Target;
    for (char C : A.Target)
      if (!isspace(static_cast<unsigned char>(C)))
        Target += C;
    A.Target = Ctx.copyString(Target);
  }
  for (size_t Round = 0; Round < NamespaceAliases.size(); ++Round)
    for (NamespaceAlias &A : NamespaceAliases) {
      auto [First, Rest] = A.Target.split("::");
      llvm::StringRef Whole = expandAlias(First);
      if (Whole != First && First != A.Name)
        A.Target =
            Rest.empty() ? Whole : Ctx.copyString((Whole + "::" + Rest).str());
    }
}

llvm::StringRef Parser::expandAlias(llvm::StringRef First) const {
  for (const NamespaceAlias &A : llvm::reverse(NamespaceAliases))
    if (A.Name == First)
      return A.Target;
  return First;
}

std::string Parser::expandPath(llvm::StringRef Path) const {
  auto [First, Rest] = Path.split("::");
  std::string Whole = expandAlias(First).str();
  return Rest.empty() ? Whole : Whole + "::" + Rest.str();
}

void Parser::addUsedStdNames(const DeclSkeleton &S,
                             llvm::StringSet<> &Names) const {
  for (const DeclSkeleton::Using &U : S.Usings)
    if (isBuiltinStdName(U.Name) && expandPath(U.Qualifier) == "std")
      Names.insert(U.Name);
}

const Parser::LocalUsing *Parser::findLocalUsing(llvm::StringRef Name) const {
  for (const LocalUsing &U : llvm::reverse(LocalUsings))
    if (U.Name == Name)
      return &U;
  return nullptr;
}

bool Parser::isUsedTypeName(llvm::StringRef Name) const {
  return llvm::any_of(UsedNamespaces, [&](llvm::StringRef Module) {
    const llvm::StringSet<> *Names = ModuleTypeNames.lookup(Module);
    return Names && Names->contains(Name);
  });
}

bool Parser::isUsedStdName(unsigned I) const {
  // Asked for every name, and hardly any file has these.
  if (LocalUsings.empty() && UsedNamespaces.empty() &&
      (!UsedStdNames || UsedStdNames->empty()))
    return false;
  const Token &T = peek(I);
  if (T.isNot(tok::identifier) || !isBuiltinStdName(T) ||
      isLocalName(T.getText()) || peek(I + 1).is(tok::coloncolon))
    return false;
  if (const LocalUsing *U = findLocalUsing(T.getText()))
    return U->Qualifier == "std"; // not "using geom::move;"
  return (UsedStdNames && UsedStdNames->contains(T.getText())) ||
         llvm::is_contained(UsedNamespaces, "std");
}

void Parser::rejectTwoMeanings(const Token &Name) {
  if (TemplateNames.contains(Name.getText()) &&
      !findLocalUsing(Name.getText()) &&
      !(UsedStdNames && UsedStdNames->contains(Name.getText())))
    error(Name.getLocation(), "'" + Name.getText() +
                                  "' could be the one of this module or, "
                                  "because of 'using namespace', 'std::" +
                                  Name.getText() +
                                  "'; write the module in front of it");
}

bool Parser::addImportedNames(const DeclSkeleton &S, llvm::StringSet<> &Types,
                              llvm::StringSet<> &Templates,
                              DeclSkeleton &All) const {
  bool Changed = false;
  auto AddType = [&](const std::string &Name) {
    if (!Types.insert(Name).second)
      return;
    All.Types.push_back(Name);
    Changed = true;
  };
  // The types declared in From in the module are declared in To here.
  auto CopyMembers = [&](const llvm::StringSet<> &Of, llvm::StringRef From,
                         llvm::StringRef To) {
    std::string Prefix = (From + "::").str();
    std::vector<std::string> Add;
    for (const auto &Entry : Of)
      if (Entry.getKey().starts_with(Prefix))
        Add.push_back((To + "::" + Entry.getKey().substr(Prefix.size())).str());
    llvm::for_each(Add, AddType);
  };
  for (const DeclSkeleton::Using &U : S.Usings) {
    std::string Module = expandPath(U.Qualifier);
    if (const llvm::StringSet<> *Of = ModuleTypeNames.lookup(Module);
        Of && Of->contains(U.Name)) {
      AddType(U.Name);
      CopyMembers(*Of, U.Name, U.Name);
    }
    if (isTemplateName(Module, U.Name))
      if (Templates.insert(U.Name).second) {
        All.Templates.push_back(U.Name);
        Changed = true;
      }
  }
  for (const DeclSkeleton::Base &B : S.Bases) {
    // "base::Outer::Inner": the longest module path in front.
    std::string Whole = expandPath(B.Name);
    for (size_t At = Whole.rfind("::"); At != std::string::npos && At;
         At = Whole.rfind("::", At - 1)) {
      const llvm::StringSet<> *Of = ModuleTypeNames.lookup(Whole.substr(0, At));
      std::string Class = Whole.substr(At + 2);
      if (!Of || !Of->contains(Class))
        continue;
      CopyMembers(*Of, Class, B.Derived);
      break;
    }
  }
  return Changed;
}

unsigned Parser::conceptNameLength(unsigned Offset) const {
  unsigned I = Offset;
  if (peek(I).isNot(tok::identifier))
    return 0;
  while (peek(I + 1).is(tok::coloncolon) && peek(I + 2).is(tok::identifier))
    I += 2;
  ++I;
  if (peek(I).is(tok::less)) {
    unsigned Args = templateArgsLength(I);
    if (Args == 0)
      return 0;
    I += Args;
  }
  return I - Offset;
}

unsigned Parser::constrainedAutoLength(unsigned Offset) const {
  unsigned Name = conceptNameLength(Offset);
  if (Name == 0)
    return 0;
  if (peek(Offset + Name).is(tok::kw_auto))
    return Name + 1;
  if (peek(Offset + Name).is(tok::kw_decltype) &&
      peek(Offset + Name + 1).is(tok::l_paren) &&
      peek(Offset + Name + 2).is(tok::kw_auto) &&
      peek(Offset + Name + 3).is(tok::r_paren))
    return Name + 4;
  return 0;
}

bool Parser::parseConceptName(ConceptName &Out) {
  Out.Start = cur().getLocation();
  std::string Qualifier;
  if (isUsedStdName()) {
    rejectTwoMeanings(cur());
    Qualifier = "std";
  }
  while (peek(1).is(tok::coloncolon) && peek(2).is(tok::identifier)) {
    llvm::StringRef Part = consume().getText();
    Qualifier +=
        Qualifier.empty() ? expandAlias(Part).str() : "::" + Part.str();
    consume(); // '::'
  }
  Out.Qualifier = Ctx.copyString(Qualifier);
  Out.Name = consume().getText();
  if (cur().is(tok::less) && !parseTemplateArgs(Out.Args))
    return false;
  Out.Range = rangeFrom(Out.Start);
  return true;
}

Expr *Parser::makeForEach(Expr *Check, llvm::StringRef Pack) {
  llvm::SMRange At = Check->getRange();
  return Ctx.create<FoldExpr>(BinaryOp::LogicalAnd, Check, nullptr,
                              /*PackOnLeft=*/true,
                              Ctx.copyArray<llvm::StringRef>(Pack),
                              llvm::ArrayRef<Expr *>(), At.Start, At);
}

Expr *Parser::makeParamConstraint(const ConceptName &C,
                                  const TemplateParam &P) {
  TypeRepr *Asked;
  if (P.ValueType)
    Asked = Ctx.create<DecltypeTypeRepr>(
        Ctx.create<DeclRefExpr>(P.Name, C.Range), /*IsConst=*/false, C.Range);
  else
    Asked = Ctx.create<NamedTypeRepr>(P.Name, /*IsConst=*/false, C.Range);
  Expr *Check = makeConceptCheck(C, Asked);
  return Check && P.IsPack ? makeForEach(Check, P.Name) : Check;
}

Expr *Parser::makeConceptCheck(const ConceptName &C, llvm::StringRef Param) {
  return makeConceptCheck(
      C, Ctx.create<NamedTypeRepr>(Param, /*IsConst=*/false, C.Range));
}

Expr *Parser::makeConceptCheck(const ConceptName &C, TypeRepr *Asked) {
  llvm::SmallVector<TypeRepr *, 2> Args;
  Args.push_back(Asked);
  Args.append(C.Args.begin(), C.Args.end());
  // The two the compiler provides: "std::same_as<int32_t> T".
  if (C.Qualifier == "std" &&
      (C.Name == "same_as" || C.Name == "convertible_to")) {
    if (Args.size() != 2) {
      error(C.Start, "'std::" + C.Name +
                         "' in front of a parameter takes the "
                         "one type to compare with, as in 'std::" +
                         C.Name + "<int32_t>'");
      return nullptr;
    }
    return Ctx.create<TypeTraitExpr>(
        C.Name == "same_as" ? TypeTrait::IsSame : TypeTrait::IsConvertible,
        Ctx.copyArray<TypeRepr *>(Args), C.Range);
  }
  return Ctx.create<DeclRefExpr>(C.Name, C.Range, C.Qualifier,
                                 Ctx.copyArray<TypeRepr *>(Args),
                                 /*HasTemplateArgs=*/true);
}

Expr *Parser::makeConjunction(Expr *A, Expr *B) {
  if (!A || !B)
    return A ? A : B;
  return Ctx.create<BinaryExpr>(
      BinaryOp::LogicalAnd, A, B, B->getRange().Start,
      llvm::SMRange(A->getRange().Start, B->getRange().End));
}

void Parser::addTemplateNames(const llvm::StringSet<> &Names) {
  for (const auto &Entry : Names)
    TemplateNames.insert(Entry.getKey());
}

bool Parser::isTemplateName(llvm::StringRef Qualifier,
                            llvm::StringRef Name) const {
  if (Qualifier.empty()) {
    if (const LocalUsing *U = findLocalUsing(Name))
      return isTemplateName(U->Qualifier, Name);
    return TemplateNames.contains(Name) ||
           llvm::any_of(UsedNamespaces, [&](llvm::StringRef Module) {
             return isTemplateName(Module, Name);
           });
  }
  auto Module = ModuleTemplateNames.find(Qualifier);
  return Module != ModuleTemplateNames.end() && Module->second &&
         Module->second->contains(Name);
}

bool Parser::isAnyTemplateName(llvm::StringRef Name) const {
  if (TemplateNames.contains(Name))
    return true;
  for (const auto &Module : ModuleTemplateNames)
    if (Module.second && Module.second->contains(Name))
      return true;
  return false;
}

bool Parser::isMemberTemplateName(llvm::StringRef Name) const {
  return isAnyTemplateName("." + Name.str());
}

void Parser::noteDataMembers() {
  unsigned Depth = 0;
  // "template<typename U> static constexpr size_t size = ...;" is a template.
  bool OfTemplate = false;
  for (size_t I = Index; I + 1 < Tokens.size(); ++I) {
    const Token &Tok = Tokens[I];
    if (Tok.isOneOf(tok::l_brace, tok::l_paren)) {
      ++Depth;
    } else if (Tok.isOneOf(tok::r_brace, tok::r_paren)) {
      if (Depth-- == 0)
        return;
      OfTemplate &= Tok.isNot(tok::r_brace); // the end of a body
    } else if (Depth == 0 && Tok.isOneOf(tok::kw_template, tok::semi)) {
      OfTemplate = Tok.is(tok::kw_template);
    } else if (Depth == 0 && !OfTemplate && Tok.is(tok::identifier) &&
               Tokens[I + 1].isOneOf(tok::semi, tok::equal, tok::l_brace) &&
               (Tokens[I - 1].isOneOf(tok::identifier, tok::greater,
                                      tok::greatergreater, tok::star, tok::amp,
                                      tok::ampamp) ||
                getBuiltinTypeKind(Tokens[I - 1].getKind())) &&
               isTemplateName("", Tok.getText())) {
      MemberNames.push_back(Tok.getText());
    }
  }
}

unsigned Parser::templateArgsLength(unsigned Offset) const {
  if (peek(Offset).isNot(tok::less))
    return 0;
  // Only what can be part of a type, or of a value up to the first '>',
  // may stand between the brackets. Inside parentheses and braces a value
  // can be any expression: "f<P{1}>", "f<[](int32_t x) { return x; }>". A '<'
  // opens arguments after the name of a template, and is less-than after
  // anything else: "Box<N < 4>".
  int Depth = 0;
  unsigned Parens = 0;
  for (unsigned I = Offset;; ++I) {
    const Token &Tok = peek(I);
    if (Tok.is(tok::eof) || (Tok.is(tok::semi) && Parens == 0))
      return 0;
    // A '{' belongs to a value only behind its type or the head of a
    // lambda; "if (o.n < 3) {" has got to a ')' first.
    if (Tok.isOneOf(tok::l_paren, tok::l_square, tok::l_brace)) {
      ++Parens;
      continue;
    }
    if (Parens != 0) {
      Parens -= Tok.isOneOf(tok::r_paren, tok::r_square, tok::r_brace);
      continue;
    }
    if (Tok.is(tok::less))
      Depth += I == Offset || peek(I - 1).is(tok::kw_static_cast) ||
               (peek(I - 1).is(tok::identifier) &&
                (isAnyTemplateName(peek(I - 1).getText()) ||
                 (I >= Offset + 3 && peek(I - 2).is(tok::coloncolon) &&
                  atStd(I - 3))));
    else if (Tok.is(tok::greater))
      --Depth;
    else if (Tok.is(tok::greatergreater))
      Depth -= 2;
    else if (!Tok.isOneOf(tok::identifier, tok::coloncolon, tok::comma,
                          tok::star, tok::amp, tok::ampamp, tok::kw_const,
                          tok::kw_typename, tok::ellipsis, tok::kw_decltype) &&
             !Tok.isOneOf(tok::integer_literal, tok::char_literal,
                          tok::float_literal, tok::kw_nullptr, tok::arrow,
                          tok::kw_static_cast, tok::kw_true, tok::kw_false,
                          tok::plus, tok::minus, tok::slash, tok::percent,
                          tok::kw_sizeof, tok::kw_alignof) &&
             !Tok.isOneOf(tok::equalequal, tok::exclaimequal, tok::exclaim,
                          tok::pipepipe, tok::pipe, tok::caret, tok::tilde,
                          tok::lessequal, tok::lessless, tok::question,
                          tok::colon, tok::period) &&
             !getBuiltinTypeKind(Tok.getKind()))
      return 0;
    if (Depth <= 0)
      return Depth == 0 ? I + 1 - Offset : 0;
  }
}

bool Parser::consumeTemplateClose(const llvm::Twine &Context) {
  if (cur().is(tok::greatergreater)) {
    if (GreaterPending)
      consume();
    GreaterPending = !GreaterPending;
    return true;
  }
  return expect(tok::greater, Context);
}

bool Parser::parseTemplateArgs(llvm::SmallVectorImpl<TypeRepr *> &Args) {
  consume(); // '<'
  // "tuple<>": a parameter pack can be given nothing. Also inside other
  // arguments: "list<list<>>".
  if (cur().isOneOf(tok::greater, tok::greatergreater))
    return consumeTemplateClose("to close the template arguments");
  do {
    // What does not start a type is a value. It ends at the first '>'
    // (or '>>', '>='), as in C++: "N > 0" has to be put in parentheses,
    // "N % 2 == 1" and "A && B" do not. A type
    // followed by "::", "(" or "{" is a value too: "Color::Red", a name of
    // an enum, and "Color(2)" and "Seed{2}", conversions.
    size_t Mark = PackUses.size();
    llvm::SMLoc ArgStart = cur().getLocation();
    TypeRepr *Arg = parseTemplateArg();
    if (!Arg)
      return false;
    // "tuple<Ts...>": an argument for each element of the pack.
    if (cur().is(tok::ellipsis)) {
      llvm::SMLoc Ellipsis = consume().getLocation();
      llvm::ArrayRef<llvm::StringRef> Packs = takePackUses(Mark);
      if (!checkNamesPack(Packs, Ellipsis, /*MembersToo=*/false))
        return false;
      Arg = Ctx.create<PackExpansionTypeRepr>(Arg, Packs, rangeFrom(ArgStart));
    }
    Args.push_back(Arg);
  } while (tryConsume(tok::comma));
  return consumeTemplateClose("to close the template arguments");
}

TypeRepr *Parser::parseTemplateArg() {
  unsigned TypeLength = typeNameLength();
  if ((TypeLength != 0 &&
       (!peek(TypeLength).isOneOf(tok::coloncolon, tok::l_paren,
                                  tok::l_brace) ||
        (peek(TypeLength).is(tok::l_paren) &&
         functionTypeFollows(TypeLength)))) ||
      cur().is(tok::kw_const)) {
    // "std::function<int32_t(int32_t)>"
    llvm::SMLoc Start = cur().getLocation();
    TypeRepr *Type = parseType(/*NeedsTypename=*/true);
    if (Type && cur().is(tok::l_paren) && functionTypeFollows(0))
      Type = parseFunctionTypeSuffix(Type, Start);
    if (Type && cur().is(tok::l_square)) {
      errorAtCur("C arrays are not part of Kern; use 'std::array<T, N>'");
      return nullptr;
    }
    return Type;
  }
  llvm::SMLoc Start = cur().getLocation();
  Expr *Value = parseTemplateValue();
  return Value ? Ctx.create<ValueTypeRepr>(Value, rangeFrom(Start)) : nullptr;
}

bool Parser::parseTemplateParamDefault(TemplateParam &P) {
  if (cur().isNot(tok::equal))
    return true;
  llvm::SMLoc Equal = consume().getLocation();
  if (P.IsPack) {
    error(Equal, "the parameter pack '" + P.Name +
                     "' cannot have a default: without arguments it is empty");
    return false;
  }
  if (!P.ValueType) {
    P.Default = parseTypeId();
    return P.Default != nullptr;
  }
  P.Default = parseTemplateArg();
  if (!P.Default)
    return false;
  if (!llvm::isa<ValueTypeRepr>(P.Default)) {
    error(P.Default->getRange().Start,
          "template parameter '" + P.Name +
              "' is a value, but its default is a type");
    return false;
  }
  return true;
}

void Parser::addTypeNames(const llvm::StringSet<> &Names) {
  for (const auto &Entry : Names)
    TypeNames.insert(Entry.getKey());
}

bool Parser::isTypeStart(const Token &Tok) const {
  return getBuiltinTypeKind(Tok.getKind()).has_value() || isTypeName(Tok);
}

bool Parser::isPartOfModuleName(llvm::StringRef Name) const {
  return llvm::any_of(ModuleTypeNames.keys(), [&](llvm::StringRef Module) {
    return Module.consume_front(Name) &&
           (Module.empty() || Module.starts_with("::"));
  });
}

bool Parser::peekQualifiedName(QualifiedName &Out, unsigned Offset) const {
  // "::f", "::Point", "::geom::area": from the global namespace, which is
  // the root module (spec §2.1). Its qualifier is "::"; a module's path is
  // the same with or without the "::" in front, since it always starts
  // there.
  bool Global = peek(Offset).is(tok::coloncolon);
  unsigned I = Offset + (Global ? 1 : 0);
  if (peek(I).isNot(tok::identifier) ||
      (!Global && (peek(I + 1).isNot(tok::coloncolon) ||
                   peek(I + 2).isNot(tok::identifier))))
    return false;
  // Everything up to the last "::" names the module.
  Out.Qualifier = Global ? "::" : "";
  auto Key = [&]() -> llvm::StringRef {
    llvm::StringRef Q = Out.Qualifier;
    return Q.size() > 2 && Q.starts_with("::") ? Q.drop_front(2) : Q;
  };
  while (peek(I + 1).is(tok::coloncolon) && peek(I + 2).is(tok::identifier)) {
    // "gfx::Color::Red": the name ends at the type, and what follows is a
    // name of that enum. Unless the file imports a module of that name: then
    // the type is one that is not exported (Sema::checkImportedNames).
    if (auto Module = ModuleTypeNames.find(Key());
        !Out.Qualifier.empty() && Module != ModuleTypeNames.end() &&
        Module->second && Module->second->contains(peek(I).getText()) &&
        !isPartOfModuleName((Key() + "::" + peek(I).getText()).str()))
      break;
    if (Out.Qualifier.empty())
      Out.Qualifier = expandAlias(peek(I).getText()).str();
    else
      Out.Qualifier +=
          (Out.Qualifier == "::" ? "" : "::") + peek(I).getText().str();
    I += 2;
  }
  Out.Qualifier = Key().str();
  Out.Name = peek(I);
  Out.NumTokens = I + 1 - Offset;
  auto Module = ModuleTypeNames.find(Out.Qualifier);
  Out.ModuleKnown = Module != ModuleTypeNames.end();
  Out.IsType = Out.ModuleKnown && Module->second &&
               Module->second->contains(Out.Name.getText());
  return true;
}

/// What Kern has for std::Name, a name of <type_traits>, <limits> or
/// <cstddef> that std does not have (spec §8.4).
static std::string insteadOfTrait(llvm::StringRef Name) {
  if (Name == "enable_if" || Name == "enable_if_t" || Name == "void_t")
    return "; a template says what it needs with 'requires'";
  if (Name == "integral_constant" || Name == "bool_constant" ||
      Name == "true_type" || Name == "false_type")
    return "; write a 'constexpr' variable, or a variable template";
  if (Name == "weak_ordering")
    return "; '<=>' gives a 'std::strong_ordering', or for floating-point "
           "numbers a 'std::partial_ordering'";
  if (Name == "byte")
    return "; write 'uint8_t'";
  if (Name == "remove_cv" || Name == "remove_cv_t")
    return "; write 'std::remove_const_t'";
  if (Name == "decay" || Name == "decay_t")
    return "; write 'std::remove_cvref_t'";
  if (!Name.consume_front("is_"))
    return "";
  bool IsValue = Name.consume_back("_v");
  llvm::StringRef Concept =
      llvm::StringSwitch<llvm::StringRef>(Name)
          .Cases({"integral", "floating_point", "constructible",
                  "copy_constructible", "move_constructible", "destructible",
                  "swappable", "invocable"},
                 Name == "constructible" ? "constructible_from" : Name)
          .Case("signed", "signed_integral")
          .Case("unsigned", "unsigned_integral")
          .Case("convertible", "convertible_to")
          .Case("default_constructible", "default_initializable")
          .Case("assignable", "assignable_from")
          .Case("copy_assignable", "assignable_from<T&, const T&>")
          .Case("move_assignable", "assignable_from<T&, T>")
          .Default("");
  if (!Concept.empty())
    return ("; it is the concept 'std::" + Concept + "'").str();
  if (Name.starts_with("nothrow_"))
    return "; no function can throw";
  return IsValue ? "" : ("; write 'std::is_" + Name + "_v'").str();
}

void Parser::reportNotAType(const QualifiedName &Q) {
  llvm::StringRef Name = Q.Name.getText();
  // The ordered containers of C++ that are trees (spec §4.5). Kern has the
  // flat ones under their own names only: code that fills a std::map one
  // key at a time would compile with a flat one and quietly take O(n^2).
  bool IsMap = Name == "map" || Name == "multimap";
  if (Q.Qualifier != "std" ||
      !(IsMap || Name == "set" || Name == "multiset")) {
    error(Q.Name.getLocation(),
          "'" + Name + "' is not a type in " +
              (Q.Qualifier == "::" ? std::string("the root module")
                                   : "'" + Q.Qualifier + "'") +
              (Q.Qualifier == "std" ? insteadOfTrait(Name) : ""));
    return;
  }
  bool Multi = Name.starts_with("multi");
  std::string Flat = ("std::flat_" + Name).str();
  error(Q.Name.getLocation(),
        "Kern has no 'std::" + Name + "'; use '" + Flat + "'" +
            (Multi ? std::string()
                   : (" for keys in order, or 'std::unordered_" + Name +
                      "' if the order does not matter")
                         .str()));
  Diags.note(Q.Name.getLocation(),
       "'" + Flat + "' keeps the keys in a sorted array, so each insert and "
       "erase moves every key after it: O(n), not O(log n). To put in many "
       "at once, hand a container of them to the constructor or to "
       "'insert_range', which sort them");
}

bool Parser::isMemberTypeName(llvm::StringRef Qualifier, llvm::StringRef Class,
                              llvm::StringRef Member) const {
  const llvm::StringSet<> *Names = &TypeNames;
  if (Qualifier.empty()) {
    llvm::StringRef First = Class.split("::").first;
    if (const LocalUsing *U = findLocalUsing(First))
      return isMemberTypeName(U->Qualifier, Class, Member);
    if (llvm::any_of(UsedNamespaces, [&](llvm::StringRef Module) {
          return isMemberTypeName(Module, Class, Member);
        }))
      return true;
  }
  if (!Qualifier.empty()) {
    auto Module = ModuleTypeNames.find(Qualifier);
    if (Module == ModuleTypeNames.end() || !Module->second)
      return false;
    Names = Module->second;
  }
  std::string Tail = (Class + "::" + Member).str();
  if (Qualifier.empty() && isLocalTypeName(Class.split("::").first, true))
    return Names->contains(localTypePath(Tail));
  // Inside "Outer::Inner", "Kind" may be Outer::Inner::Kind or
  // Outer::Kind: the innermost class that has it.
  if (Qualifier.empty())
    for (llvm::StringRef Path = ClassPath; !Path.empty();) {
      if (Names->contains((Path + "::" + Tail).str()))
        return true;
      size_t At = Path.rfind("::");
      Path = At == llvm::StringRef::npos ? llvm::StringRef() : Path.take_front(At);
    }
  return Names->contains(Tail);
}

std::string Parser::localTypePath(llvm::StringRef Name) const {
  llvm::StringRef First = Name.split("::").first;
  for (const LocalType &T : llvm::reverse(LocalTypeNames))
    if (T.Name == First)
      return T.Path.empty() ? Name.str()
                            : T.Path + Name.drop_front(First.size()).str();
  return Name.str();
}

Parser::ClassScope::ClassScope(Parser &P, llvm::StringRef Name)
    : P(P), Saved(P.ClassTypeNames), SavedPath(P.ClassPath) {
  // Inside a nested class the types of the classes around it can be
  // written on their own as well.
  if (llvm::StringRef(P.ClassPath).empty() ||
      !Name.starts_with(P.ClassPath + "::"))
    P.ClassTypeNames.clear();
  P.ClassPath = Name.str();
  std::string Prefix = (Name + "::").str();
  for (const auto &Entry : P.TypeNames)
    if (Entry.getKey().starts_with(Prefix))
      P.ClassTypeNames.push_back(Entry.getKey().substr(Prefix.size()));
}

unsigned Parser::decltypeLength(unsigned Offset) const {
  // "decltype" "(" ... ")" with the parentheses balanced, then what can
  // follow a type: "const", "*", "&".
  if (peek(Offset + 1).isNot(tok::l_paren))
    return 0;
  unsigned Depth = 0;
  unsigned I = Offset + 1;
  for (;; ++I) {
    const Token &Tok = peek(I);
    if (Tok.is(tok::eof))
      return 0;
    if (Tok.is(tok::l_paren))
      ++Depth;
    else if (Tok.is(tok::r_paren) && --Depth == 0)
      break;
  }
  // "decltype(s)::type t": a type declared in the class, when what
  // follows can only be a declarator. "decltype(s)::k" alone is a value.
  unsigned End = I + 1;
  while (peek(End).is(tok::coloncolon) && peek(End + 1).is(tok::identifier))
    End += 2;
  if (End != I + 1) {
    const Token &Next = peek(End);
    bool Declarator =
        Next.isOneOf(tok::identifier, tok::kw_const, tok::ellipsis) ||
        (Next.isOneOf(tok::star, tok::amp, tok::ampamp) &&
         peek(End + 1).isOneOf(tok::identifier, tok::kw_const, tok::star,
                               tok::amp));
    if (Declarator)
      return End - Offset;
  }
  return I + 1 - Offset;
}

unsigned Parser::typeNameLength(unsigned Offset) const {
  // "typename T::Kind": the word says that what follows is a type, where
  // the parser cannot know: T is a template parameter, or an alias.
  unsigned First = Offset + (peek(Offset).is(tok::kw_typename) ? 1 : 0);
  unsigned Length = 0;
  llvm::StringRef Qualifier, Name;
  QualifiedName Q;
  if (First == Offset && peek(Offset).is(tok::kw_decltype))
    return decltypeLength(Offset);
  if (isTypeStart(peek(First)) ||
      isTypeNameBeforeColons(peek(First), peek(First + 1))) {
    Length = 1;
    Name = peek(First).getText();
  } else if (peekQualifiedName(Q, First) && Q.IsType) {
    Length = Q.NumTokens;
    Qualifier = Q.Qualifier;
    Name = Q.Name.getText();
  }
  if (Length == 0)
    return First == Offset ? constrainedAutoLength(Offset) : 0;
  Length += First;
  // "Ts...[I]": a type picked from a pack by index.
  if (Length == First + 1 && peek(Length).is(tok::ellipsis) &&
      peek(Length + 1).is(tok::l_square)) {
    unsigned Depth = 0;
    for (unsigned I = Length + 1;; ++I) {
      if (peek(I).isOneOf(tok::eof, tok::semi, tok::l_brace, tok::r_brace))
        return 0;
      if (peek(I).is(tok::l_square))
        ++Depth;
      else if (peek(I).is(tok::r_square) && --Depth == 0)
        return I + 1 - Offset;
    }
  }
  // "vector<int32_t>": the arguments belong to the name.
  if (peek(Length).is(tok::less) && isTemplateName(Qualifier, Name))
    Length += templateArgsLength(Length);
  // "Token::Kind", "Outer::Inner::Kind": types declared inside classes.
  std::string Path = Name.str();
  while (peek(Length).is(tok::coloncolon)) {
    unsigned At = Length + 1 + peek(Length + 1).is(tok::kw_template);
    if (peek(At).isNot(tok::identifier) ||
        !(First != Offset ||
          isMemberTypeName(Qualifier, Path, peek(At).getText())))
      break;
    Path += "::" + peek(At).getText().str();
    // "Outer::Box<int32_t>": a template declared inside the class.
    bool MayHaveArgs = First != Offset || At != Length + 1 ||
                       isMemberTemplateName(peek(At).getText());
    Length = At + 1;
    if (MayHaveArgs)
      Length += templateArgsLength(Length);
  }
  return Length - Offset;
}

//===----------------------------------------------------------------------===//
// Token cursor
//===----------------------------------------------------------------------===//

const Token &Parser::peek(unsigned N) const {
  return Tokens[std::min(Index + N, Tokens.size() - 1)];
}

bool Parser::checkNamesPack(llvm::ArrayRef<llvm::StringRef> Packs,
                            llvm::SMLoc Ellipsis, bool MembersToo) {
  if (!Packs.empty() || (MembersToo && !TakenCandidates.empty()))
    return true;
  error(Ellipsis, "'...' follows something that names no parameter pack");
  return false;
}

llvm::ArrayRef<llvm::StringRef> Parser::takePackUses(size_t Mark) {
  llvm::SmallVector<llvm::StringRef, 2> Names;
  llvm::SmallVector<Expr *, 4> Candidates;
  for (size_t I = Mark; I < PackUses.size(); ++I) {
    if (PackUses[I].Candidate)
      Candidates.push_back(PackUses[I].Candidate);
    else if (!llvm::is_contained(Names, PackUses[I].Name))
      Names.push_back(PackUses[I].Name);
  }
  PackUses.resize(std::min(Mark, PackUses.size()));
  TakenCandidates = Ctx.copyArray<Expr *>(Candidates);
  return Ctx.copyArray<llvm::StringRef>(Names);
}

Token Parser::consume() {
  Token T = cur();
  PrevEnd = T.getEndLocation();
  if (!PackNames.empty() && T.is(tok::identifier) &&
      llvm::is_contained(PackNames, T.getText()))
    PackUses.push_back({T.getText()});
  if (T.isNot(tok::eof))
    ++Index;
  return T;
}

bool Parser::tryConsume(tok::TokenKind Kind) {
  if (cur().isNot(Kind))
    return false;
  consume();
  return true;
}

bool Parser::expect(tok::TokenKind Kind, const llvm::Twine &Context) {
  if (tryConsume(Kind))
    return true;
  llvm::SMLoc Loc = Kind == tok::semi ? PrevEnd : cur().getLocation();
  error(Loc, llvm::Twine("expected '") + tok::getSpelling(Kind) + "' " + Context);
  return false;
}

void Parser::error(llvm::SMLoc Loc, const llvm::Twine &Msg) {
  // A word the lexer rejected is not reported again for being in the way.
  if (Diags.hasErrorAt(Loc)) {
    Diags.countError();
    return;
  }
  Diags.error(Loc, Msg);
}

//===----------------------------------------------------------------------===//
// Error recovery
//===----------------------------------------------------------------------===//

void Parser::skipToStmtEnd() {
  unsigned Depth = 0;
  while (cur().isNot(tok::eof)) {
    switch (cur().getKind()) {
    case tok::semi:
      if (Depth == 0) {
        consume();
        return;
      }
      break;
    case tok::l_brace:
    case tok::l_paren:
    case tok::l_square:
      ++Depth;
      break;
    case tok::r_brace:
      // The '}' of the enclosing block: leave it for the block to consume.
      if (Depth == 0)
        return;
      // A block that closes back at the starting level ends the statement:
      // "if (bad) { ... }" has no ';' of its own to stop at.
      if (--Depth == 0) {
        consume();
        return;
      }
      break;
    case tok::r_paren:
    case tok::r_square:
      if (Depth != 0)
        --Depth;
      break;
    default:
      break;
    }
    consume();
  }
}

bool Parser::skipFunctionTry() {
  if (!cur().is(tok::kw_try) || !peek().isOneOf(tok::l_brace, tok::colon))
    return false;
  consume();
  return true;
}

void Parser::skipHandlers() {
  // The lexer reports 'catch'.
  if (cur().isNot(tok::identifier) || cur().getText() != "catch")
    errorAtCur("a function body starts with '{'; 'try' is an expression in "
               "Kern, which has no exceptions");
  while (cur().is(tok::identifier) && cur().getText() == "catch") {
    consume();
    if (cur().is(tok::l_paren))
      skipBalanced();
    if (cur().is(tok::l_brace))
      skipBalanced();
  }
}

void Parser::skipBalanced() {
  unsigned Depth = 0;
  do {
    if (cur().isOneOf(tok::l_paren, tok::l_square, tok::l_brace))
      ++Depth;
    else if (cur().isOneOf(tok::r_paren, tok::r_square, tok::r_brace))
      --Depth;
    consume();
  } while (Depth != 0 && cur().isNot(tok::eof));
}

VarDecl *Parser::invalidVar(VarDecl *V) {
  if (V)
    V->setInvalid();
  return V;
}

void Parser::skipToNextTopLevelDecl() {
  unsigned Depth = 0;
  while (cur().isNot(tok::eof)) {
    tok::TokenKind Kind = consume().getKind();
    if (Kind == tok::l_brace) {
      ++Depth;
    } else if (Kind == tok::r_brace) {
      // The end of a function body ends the declaration.
      if (Depth <= 1)
        return;
      --Depth;
    } else if (Kind == tok::semi && Depth == 0) {
      return;
    }
  }
}

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

std::optional<BuiltinTypeKind> kern::getBuiltinTypeKind(tok::TokenKind Kind) {
  switch (Kind) {
  case tok::kw_void:
    return BuiltinTypeKind::Void;
  case tok::kw_bool:
    return BuiltinTypeKind::Bool;
  case tok::kw_char:
    return BuiltinTypeKind::Char;
  case tok::kw_int8_t:
    return BuiltinTypeKind::Int8;
  case tok::kw_int16_t:
    return BuiltinTypeKind::Int16;
  case tok::kw_int32_t:
    return BuiltinTypeKind::Int32;
  case tok::kw_int64_t:
    return BuiltinTypeKind::Int64;
  case tok::kw_uint8_t:
    return BuiltinTypeKind::UInt8;
  case tok::kw_uint16_t:
    return BuiltinTypeKind::UInt16;
  case tok::kw_uint32_t:
    return BuiltinTypeKind::UInt32;
  case tok::kw_uint64_t:
    return BuiltinTypeKind::UInt64;
  case tok::kw_size_t:
    return BuiltinTypeKind::Size;
  case tok::kw_ptrdiff_t:
    return BuiltinTypeKind::PtrDiff;
  case tok::kw_nullptr_t:
    return BuiltinTypeKind::NullPtr;
  case tok::kw_float:
    return BuiltinTypeKind::Float;
  case tok::kw_double:
    return BuiltinTypeKind::Double;
  case tok::kw_auto:
    return BuiltinTypeKind::Auto;
  default:
    return std::nullopt;
  }
}

bool Parser::declaresFunctionAhead() {
  llvm::SaveAndRestore<size_t> Back(Index, Index);
  while (cur().is(tok::kw_const))
    ++Index;
  unsigned Length = typeNameLength();
  if (Length == 0)
    return false;
  while (peek(Length).isOneOf(tok::star, tok::amp, tok::ampamp, tok::kw_const))
    ++Length;
  return peek(Length).is(tok::kw_operator) ||
         (peek(Length).is(tok::identifier) && peek(Length + 1).is(tok::l_paren));
}

bool Parser::rejectBitField() {
  errorAtCur("Kern has no bit-fields; give the member a type of the width it "
             "needs, or keep the bits in one integer and use '&', '|' and "
             "shifts");
  consume();
  return parseBinary(/*LowestBinaryPrec=*/1);
}

bool Parser::declaresDataMemberAhead() {
  llvm::SaveAndRestore<size_t> Back(Index, Index);
  while (cur().is(tok::kw_const))
    ++Index;
  unsigned Length = typeNameLength();
  if (Length == 0)
    return false;
  while (peek(Length).isOneOf(tok::star, tok::amp, tok::ampamp, tok::kw_const))
    ++Length;
  return peek(Length).is(tok::identifier) &&
         peek(Length + 1).isOneOf(tok::equal, tok::l_brace, tok::semi);
}

bool Parser::tryConsumeConsteval() {
  if (cur().isNot(tok::kw_consteval))
    return false;
  ConstevalLoc = consume().getLocation();
  PendingConsteval = true;
  if (cur().is(tok::kw_constexpr)) {
    errorAtCur("a consteval function is constexpr too: write one of "
               "'consteval' and 'constexpr'");
    consume();
  }
  return true;
}

bool Parser::dropSpecifierOnType() {
  if (!cur().isOneOf(tok::kw_constexpr, tok::kw_consteval, tok::kw_constinit,
                     tok::kw_static) ||
      !peek().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union,
                      tok::kw_enum))
    return false;
  if (cur().is(tok::kw_static)) {
    // "static struct S s;" is a variable.
    const Token &After = peek(peek(2).is(tok::kw_class) ? 4 : 3);
    if (!After.isOneOf(tok::l_brace, tok::colon) && After.getText() != "final")
      return false;
  }
  errorAtCur("'" + cur().getText() + "' goes on a variable or a function; " +
             (peek().is(tok::kw_enum) ? "an enum" : "a class") +
             " is neither");
  consume();
  return true;
}

void Parser::rejectConstevalVariable() {
  if (!std::exchange(PendingConsteval, false))
    return;
  error(ConstevalLoc, "'consteval' is for functions, whose calls are all "
                      "computed while compiling; a constant is 'constexpr'");
}

void Parser::orderSpecifiers() {
  // Where the parser expects each of them.
  static const tok::TokenKind Order[] = {
      tok::kw_virtual,   tok::kw_implicit,  tok::kw_mutable,
      tok::kw_static,    tok::kw_constinit, tok::kw_constexpr,
      tok::kw_consteval, tok::kw_const};
  auto Rank = [&](const Token &T) {
    return llvm::find(Order, T.getKind()) - std::begin(Order);
  };
  size_t End = Index;
  while (Rank(Tokens[End]) != std::size(Order))
    ++End;
  // "int32_t static x": moved in front of the type, with a 'const' among
  // them. A 'const' alone is part of the type (parseType).
  if (unsigned Length = typeNameLength(End - Index)) {
    size_t Behind = End + Length;
    size_t Stop = Behind;
    bool Any = false;
    for (; Rank(Tokens[Stop]) != std::size(Order); ++Stop)
      Any |= Tokens[Stop].isNot(tok::kw_const);
    // "int32_t implicit = 1;": meant as the name, which has its own error.
    if (Any && Tokens[Stop].isOneOf(tok::identifier, tok::star, tok::amp,
                                    tok::ampamp, tok::kw_operator)) {
      std::rotate(Tokens.begin() + End, Tokens.begin() + Behind,
                  Tokens.begin() + Stop);
      End += Stop - Behind;
    }
  }
  if (End - Index < 2)
    return;
  // One written twice goes to the front, where it is passed over.
  auto Run = Tokens.slice(Index, End - Index);
  llvm::SmallVector<Token, 4> Again, Once;
  for (const Token &T : Run) {
    bool Seen = llvm::any_of(
        Once, [&](const Token &O) { return O.getKind() == T.getKind(); });
    (Seen ? Again : Once).push_back(T);
  }
  llvm::stable_sort(Once, [&](const Token &A, const Token &B) {
    return Rank(A) < Rank(B);
  });
  llvm::copy(Again, Run.begin());
  llvm::copy(Once, Run.begin() + Again.size());
  for (size_t N = Again.size(); N != 0; --N) {
    errorAtCur("'" + cur().getText() + "' is written twice");
    ++Index;
  }
}

bool Parser::dropElaborated() {
  // "enum class E e;" is an error in C++ too, where it is "enum E e;".
  unsigned Words =
      cur().is(tok::kw_enum) && peek().isOneOf(tok::kw_class, tok::kw_struct)
          ? 2
          : 1;
  if (!cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union,
                     tok::kw_enum) ||
      peek(Words).isNot(tok::identifier) || !isTypeName(peek(Words)))
    return false;
  unsigned Length = typeNameLength(Words);
  // "struct T::type x;": whatever T is, nothing of that name is defined here.
  while (Length != 0 && peek(Words + Length).is(tok::coloncolon) &&
         peek(Words + Length + 1).is(tok::identifier))
    Length += 2;
  const Token &After = peek(Words + Length);
  // "struct R final {", "class Box<T> {", "enum E : int32_t" are something
  // else.
  if (Length == 0 || After.getText() == "final" ||
      !After.isOneOf(tok::identifier, tok::star, tok::amp, tok::ampamp,
                     tok::kw_const, tok::greater, tok::comma, tok::r_paren))
    return false;
  errorAtCur("a type is named by its name alone in Kern; leave out '" +
             cur().getText() +
             (Words == 2 ? " " + peek().getText().str() : std::string()) +
             "' in front of '" + peek(Words).getText() + "'");
  for (unsigned I = 0; I != Words; ++I)
    consume();
  return true;
}

void Parser::rejectMemberSpecifiers(const char *What) {
  while (cur().isOneOf(tok::kw_mutable, tok::kw_virtual, tok::kw_implicit,
                       tok::kw_extern)) {
    errorAtCur(llvm::Twine(What) + " cannot be '" + cur().getText() + "'" +
               (cur().is(tok::kw_mutable)
                    ? ": the word is for data members a const object can "
                      "still change"
                : cur().is(tok::kw_virtual)
                    ? ": the word is for member functions a derived class "
                      "can override"
                : cur().is(tok::kw_implicit)
                    ? ": the word is for constructors and conversion "
                      "operators, inside their class"
                    : ""));
    consume();
  }
}

bool Parser::isStartOfDeclaration() const {
  switch (cur().getKind()) {
  case tok::kw_mutable: // not here, which parseVarDecl says
  case tok::kw_virtual:
  case tok::kw_implicit:
  case tok::kw_const:
  case tok::kw_constexpr:
  case tok::kw_consteval:
  case tok::kw_constinit:
  case tok::kw_static:
  case tok::kw_auto:
    return true;
  default: {
    unsigned Length = typeNameLength();
    if (Length == 0)
      return false;
    // "int32_t(x)" is a cast and "Point{1, 2}" is a value. A declarator
    // cannot be parenthesized (spec §3.1), so a type followed by '(' or '{'
    // is never a declaration.
    // "Color::Red" is a value as well.
    return !peek(Length).isOneOf(tok::l_paren, tok::l_brace, tok::coloncolon);
  }
  }
}

// type:
//   'const'? (builtin-type | class-name) 'const'? ('*' 'const'?)* '&'?
TypeRepr *Parser::parseType(bool NeedsTypename) {
  llvm::SMLoc Start = cur().getLocation();

  bool IsConst = tryConsume(tok::kw_const);
  dropElaborated();
  // "typename T::Kind": what follows the "::" is a type as well.
  bool Typename = tryConsume(tok::kw_typename);
  // "requires { typename T::Kind; }" and "requires { typename vector<T>; }"
  // both start with the word; only the first has a member behind it.
  bool MemberNeeded = Typename;
  // So is what follows it where only a type can stand.
  Typename |= !NeedsTypename && !TypeBeforeMember;

  // "C auto", "C<A> decltype(auto)": the type worked out has to satisfy C.
  Expr *Constraint = nullptr;
  if (!MemberNeeded && constrainedAutoLength(0) != 0) {
    ConceptName C;
    if (!parseConceptName(C))
      return nullptr;
    Constraint = makeConceptCheck(C, "auto");
  }

  if (cur().is(tok::kw_decltype) && !MemberNeeded) {
    // "decltype(e)": the type of an expression.
    consume();
    if (!expect(tok::l_paren, "after 'decltype'"))
      return nullptr;
    if (cur().is(tok::kw_auto) && peek(1).is(tok::r_paren)) {
      // "decltype(auto)": a placeholder, which stands alone.
      consume();
      consume();
      if (IsConst || cur().isOneOf(tok::kw_const, tok::star, tok::amp,
                                   tok::ampamp)) {
        error(Start, "'decltype(auto)' stands for the whole type; it "
                     "cannot have 'const', '*' or '&' with it");
        return nullptr;
      }
      auto *T =
          Ctx.create<DecltypeTypeRepr>(nullptr, false, rangeFrom(Start));
      T->setPlaceholderConstraint(Constraint);
      return T;
    }
    Expr *Operand;
    if (cur().is(tok::r_paren)) {
      errorAtCur("'decltype' needs the expression whose type is meant");
      return nullptr;
    }
    if (unsigned Length = typeNameLength();
        Length != 0 && peek(Length).is(tok::r_paren)) {
      errorAtCur("'decltype' gives the type of an expression, and this is a "
                 "type already; write it on its own");
      return nullptr;
    }
    {
      llvm::SaveAndRestore<bool> NotEvaluated(InUnevaluated, true);
      Operand = parseExpression();
    }
    if (!Operand || !expect(tok::r_paren, "to close 'decltype('"))
      return nullptr;
    if (cur().is(tok::kw_const)) {
      if (IsConst)
        errorAtCur("duplicate 'const'");
      IsConst = true;
      consume();
    }
    TypeRepr *T =
        Ctx.create<DecltypeTypeRepr>(Operand, IsConst, rangeFrom(Start));
    // "decltype(s)::type": a type declared in that class
    // ([expr.prim.id.qual]/3).
    if (cur().is(tok::coloncolon) && peek().is(tok::identifier)) {
      T = Ctx.create<DecltypeTypeRepr>(Operand, /*IsConst=*/false,
                                       rangeFrom(Start));
      while (cur().is(tok::coloncolon) && peek().is(tok::identifier)) {
        consume(); // '::'
        llvm::StringRef Name = consume().getText();
        T = Ctx.create<NamedTypeRepr>(Name, /*IsConst=*/false,
                                      rangeFrom(Start), llvm::StringRef(),
                                      llvm::ArrayRef<TypeRepr *>(),
                                      /*HasTemplateArgs=*/false, T);
      }
      if (tryConsume(tok::kw_const)) {
        if (IsConst)
          error(Start, "duplicate 'const'");
        IsConst = true;
      }
      if (IsConst)
        T = Ctx.create<NamedTypeRepr>(
            llvm::cast<NamedTypeRepr>(T)->getName(), /*IsConst=*/true,
            rangeFrom(Start), llvm::StringRef(), llvm::ArrayRef<TypeRepr *>(),
            /*HasTemplateArgs=*/false, llvm::cast<NamedTypeRepr>(T)->getOuter());
    }
    return parseTypeSuffix(T, Start);
  }

  std::optional<BuiltinTypeKind> BK = getBuiltinTypeKind(cur().getKind());
  llvm::StringRef Name, Qualifier;
  QualifiedName Q;
  if (BK == BuiltinTypeKind::Auto && !AutoName.empty()) {
    // The 'auto' of a function parameter: a template parameter.
    BK.reset();
    Name = AutoName;
    IsConst |= AutoIsConst;
    AutoName = {};
  } else if (BK && MemberNeeded) {
    errorAtCur("'typename' goes in front of a type declared inside another "
               "one, as in 'typename T::Kind'");
    return nullptr;
  } else if (isTypeName(cur()) || isTypeNameBeforeColons(cur(), peek())) {
    Name = cur().getText();
  } else if (!BK && peekQualifiedName(Q)) {
    // "geom::Point": a class of another module.
    if (!Q.IsType) {
      if (Q.ModuleKnown)
        reportNotAType(Q);
      else if (Q.Qualifier == "::")
        errorAtCur("a name starting with '::' is one of the root module's, "
                   "and only the root module can use them");
      else
        errorNotImported(Q.Qualifier, cur().getLocation());
      return nullptr;
    }
    Name = Q.Name.getText();
    Qualifier = Ctx.copyString(Q.Qualifier);
    for (unsigned I = 1; I != Q.NumTokens; ++I)
      consume(); // the last token is consumed below
  } else if (!BK) {
    if (cur().is(tok::identifier) && peek(1).is(tok::less) &&
        isTemplateName("", cur().getText()))
      // A variable template or a function template.
      errorAtCur("'" + cur().getText() + "' names a variable template or a "
                 "function template, not a type");
    else if (cur().is(tok::identifier))
      errorAtCur("unknown type name '" + cur().getText() + "'");
    else
      errorAtCur(cur().is(tok::kw_export)
                     ? "'export' is written once, in front of the whole "
                       "declaration, outside of classes and functions"
                     : "expected a type");
    return nullptr;
  }
  consume();
  // "auto int32_t x": 'auto' from before C++11. The type is taken.
  if (BK == BuiltinTypeKind::Auto && typeNameLength() != 0 &&
      cur().isNot(tok::identifier) && cur().isNot(tok::kw_decltype)) {
    errorAtCur("'auto' stands for a type that is worked out; next to '" +
               cur().getText() + "' it says nothing and is left out");
    BK = getBuiltinTypeKind(cur().getKind());
    consume();
  } else if (BK && BK != BuiltinTypeKind::Auto && cur().is(tok::kw_auto)) {
    errorAtCur("'auto' stands for a type that is worked out; next to a type "
               "it says nothing and is left out");
    consume();
  }

  llvm::SmallVector<TypeRepr *, 2> TemplateArgs;
  bool HasTemplateArgs =
      !BK && cur().is(tok::less) && isTemplateName(Qualifier, Name);
  if (HasTemplateArgs && !parseTemplateArgs(TemplateArgs))
    return nullptr;

  // "Token::Kind": an enum declared inside the class.
  const TypeRepr *Outer = nullptr;
  // What the parser knows the classes contain is filed by the whole path:
  // "Outer::Inner::Kind".
  std::string Path = Name.str();
  llvm::StringRef PathModule = Qualifier;
  while (!BK && cur().is(tok::coloncolon)) {
    bool SaysTemplate = peek().is(tok::kw_template);
    const Token &Member = peek(1 + SaysTemplate);
    if (Member.isNot(tok::identifier) ||
        !(Typename || isMemberTypeName(PathModule, Path, Member.getText())))
      break;
    Outer = Ctx.create<NamedTypeRepr>(Name, /*IsConst=*/false,
                                      rangeFrom(Start), Qualifier,
                                      Ctx.copyArray<TypeRepr *>(TemplateArgs),
                                      HasTemplateArgs, Outer);
    consume(); // '::'
    if (SaysTemplate)
      consume();
    Name = consume().getText();
    Path += "::" + Name.str();
    Qualifier = {};
    TemplateArgs.clear();
    // "Outer::Box<int32_t>", "typename T::template Box<int32_t>"
    HasTemplateArgs = cur().is(tok::less) &&
                      (Typename || SaysTemplate || isMemberTemplateName(Name));
    if (SaysTemplate && !HasTemplateArgs) {
      errorAtCur("expected template arguments after 'template " + Name + "'");
      return nullptr;
    }
    if (HasTemplateArgs && !parseTemplateArgs(TemplateArgs))
      return nullptr;
  }
  if (MemberNeeded && !Outer) {
    error(Start, "'typename' goes in front of a type declared inside another "
                 "one, as in 'typename T::Kind'");
    return nullptr;
  }
  // "Token::Missing x", "T::Kind x": the parser reads types without
  // knowing what a class contains, except for the classes whose members
  // it has seen written out.
  if (!BK && !Typename && !TypeBeforeMember && cur().is(tok::coloncolon) &&
      peek().is(tok::identifier)) {
    std::string Whole = (Name + "::" + peek().getText()).str();
    error(peek().getLocation(),
          "'" + Whole + "' is not known to be a type here; if '" +
              peek().getText() + "' is a type declared inside what '" + Name +
              "' stands for, write 'typename " + Whole + "'");
    return nullptr;
  }

  // "Ts...[I]": one element of a pack of types.
  Expr *PackIndex = nullptr;
  if (!BK && !Outer && !HasTemplateArgs && Qualifier.empty() &&
      cur().is(tok::ellipsis) && peek().is(tok::l_square) &&
      llvm::is_contained(PackNames, Name)) {
    // Not a use that a "..." further out expands.
    if (!PackUses.empty() && !PackUses.back().Candidate &&
        PackUses.back().Name == Name)
      PackUses.pop_back();
    consume();
    consume();
    PackIndex = parseExpression();
    if (!PackIndex || !expect(tok::r_square, "to close the index of the pack"))
      return nullptr;
  }

  // "T const" means the same as "const T".
  if (cur().is(tok::kw_const)) {
    if (IsConst)
      errorAtCur("duplicate 'const'");
    IsConst = true;
    consume();
  }

  TypeRepr *T;
  if (BK) {
    T = Ctx.create<BuiltinTypeRepr>(*BK, IsConst, rangeFrom(Start));
    T->setPlaceholderConstraint(Constraint);
  }
  else if (PackIndex)
    T = Ctx.create<PackIndexTypeRepr>(Name, IsConst, PackIndex,
                                      rangeFrom(Start));
  else
    T = Ctx.create<NamedTypeRepr>(Name, IsConst, rangeFrom(Start), Qualifier,
                                  Ctx.copyArray<TypeRepr *>(TemplateArgs),
                                  HasTemplateArgs, Outer);
  return parseTypeSuffix(T, Start);
}

UsingMember *Parser::parseMemberUsing(AccessSpecifier Access) {
  llvm::SMLoc Start = consume().getLocation(); // 'using'
  if (cur().is(tok::kw_typename)) {
    errorAtCur("a using-declaration in a class names member functions of a "
               "base; for a member type write 'using Name = "
               "typename Base::Name;'");
    return nullptr;
  }
  size_t PackMark = PackUses.size();
  const char *BaseBegin = cur().getLocation().getPointer();
  TypeRepr *Base;
  {
    llvm::SaveAndRestore<bool> Before(TypeBeforeMember, true);
    Base = parseType();
  }
  if (!Base)
    return nullptr;
  std::string BaseText(BaseBegin, PrevEnd.getPointer() - BaseBegin);
  if (cur().isNot(tok::coloncolon)) {
    // "using Base::Kind;", a type of the base.
    if (size_t Last = BaseText.rfind("::"); Last != std::string::npos) {
      std::string Member = BaseText.substr(Last + 2);
      bool IsTemplate = isMemberTemplateName(Member);
      errorAtCur("a using-declaration in a class names member functions of a "
                 "base; a member type of a base is one of this class already, "
                 "or write '" +
                 std::string(IsTemplate ? "template<typename T> " : "") +
                 "using " + Member + " = " + BaseText +
                 (IsTemplate ? "<T>" : "") + ";'");
    } else {
      errorAtCur("expected '::' and a member of the base, as in 'using " +
                 BaseText + "::name;'");
    }
    return nullptr;
  }
  consume();
  Token Name = cur();
  llvm::StringRef Text;
  if (cur().is(tok::kw_operator)) {
    Text = parseOperatorName("a class has the conversion operators of its "
                             "bases already, without a using-declaration");
    if (Text.empty())
      return nullptr;
  } else if (cur().is(tok::identifier)) {
    Text = consume().getText();
  } else {
    errorAtCur("expected the name of a member of the base after '::'");
    return nullptr;
  }
  auto *U = Ctx.create<UsingMember>();
  U->Base = Base;
  U->Name = Text;
  U->NameLoc = Name.getLocation();
  U->Access = Access;
  // [class.qual]/2.2: "using B::B;", "using ds::Box<T>::Box;", "using T::T;".
  // Through an alias of the base only semantic analysis can tell.
  const auto *Named = llvm::dyn_cast<NamedTypeRepr>(Base);
  U->NamesConstructor = Named && Named->getName() == Text;
  // "using Ts::operator()...;": one for each element of the pack.
  if (cur().is(tok::ellipsis)) {
    llvm::SMLoc Ellipsis = consume().getLocation();
    U->Packs = takePackUses(PackMark);
    if (U->Packs.empty()) {
      error(Ellipsis, "'...' expands a pack, and '" + BaseText +
                          "' names none");
      return nullptr;
    }
  } else {
    // A pack named without '...' is a mistake the class reports when it
    // is made, as for a member.
    PackUses.resize(PackMark);
  }
  U->Range = rangeFrom(Start);
  if (cur().is(tok::comma)) {
    errorAtCur("write a separate using-declaration for each member");
    return nullptr;
  }
  if (!expect(tok::semi, "after the using-declaration"))
    return nullptr;
  return U;
}

TypeRepr *Parser::parseTypeSuffix(TypeRepr *T, llvm::SMLoc Start) {
  // "int32_t S::* p": a pointer to a member.
  if (cur().is(tok::identifier) && peek().is(tok::coloncolon) &&
      peek(2).is(tok::star)) {
    errorAtCur("Kern has no pointers to members ('" + cur().getText() +
               "::*'); keep a lambda that takes the object instead, as in "
               "'[](" + cur().getText() + "& o) -> int32_t& { return o.x; }'");
    return nullptr;
  }
  while (tryConsume(tok::star)) {
    bool IsPointerConst = tryConsume(tok::kw_const);
    T = Ctx.create<PointerTypeRepr>(T, IsPointerConst, rangeFrom(Start));
  }

  if (cur().isOneOf(tok::amp, tok::ampamp)) {
    Token Ref = consume();
    T = Ctx.create<ReferenceTypeRepr>(T, /*IsRValue=*/Ref.is(tok::ampamp),
                                      rangeFrom(Start));
    // Nothing can follow: no pointer to a reference, no reference to a
    // reference, and a reference is never const itself.
    if (cur().isOneOf(tok::star, tok::amp, tok::ampamp, tok::kw_const)) {
      errorAtCur("'" + cur().getText() + "' cannot follow '" + Ref.getText() +
                 "' in a type");
      return nullptr;
    }
  }
  return T;
}

//===----------------------------------------------------------------------===//
// Declarations
//===----------------------------------------------------------------------===//

TranslationUnit *Parser::parseTranslationUnit() {
  (void)parseImports();
  llvm::SmallVector<Decl *, 16> Decls;
  while (cur().isNot(tok::eof)) {
    // A stray ';' at file scope is harmless, as in C++.
    if (tryConsume(tok::semi))
      continue;
    // The end of "export { ... }", which has been reported.
    if (InExportBlock && tryConsume(tok::r_brace)) {
      InExportBlock = false;
      continue;
    }
    RejectedWhole = false;
    if (Decl *D = parseTopLevelDecl()) {
      if (InExportBlock)
        D->setExported();
      Decls.push_back(D);
    } else if (!RejectedWhole)
      skipToNextTopLevelDecl();
  }
  std::sort(TravellingNames.begin(), TravellingNames.end());
  TravellingNames.erase(
      std::unique(TravellingNames.begin(), TravellingNames.end()),
      TravellingNames.end());
  return Ctx.create<TranslationUnit>(
      Ctx.copyArray<Decl *>(Decls), Imports,
      Ctx.copyArray<llvm::StringRef>(TravellingNames),
      Ctx.copyArray<NamespaceAlias>(NamespaceAliases),
      llvm::SMRange(Tokens.front().getLocation(),
                    Tokens.back().getEndLocation()));
}

void Parser::noteTravellingNames(size_t Begin) {
  // Tokens rather than the tree: nothing a later kind of expression adds
  // can be missed this way. It takes in more than the names of functions
  // (a local variable called 'count' counts too), which only keeps a
  // symbol that could have been dropped.
  for (size_t I = Begin; I < Index && I < Tokens.size(); ++I)
    if (Tokens[I].is(tok::identifier))
      TravellingNames.push_back(Tokens[I].getText());
}

// top-level-decl:
//   record-decl
//   'extern' "C" type name function-rest
//   type name function-rest
//   ('constinit' | 'constexpr')? type name initializer ';'
// import-decl:
//   'import' identifier ('.' identifier)* ';'
llvm::MutableArrayRef<ImportDecl> Parser::parseImports() {
  if (ImportsParsed)
    return Imports;
  ImportsParsed = true;
  llvm::SmallVector<ImportDecl, 4> Found;
  while (cur().is(tok::kw_import) ||
         (cur().is(tok::kw_export) && peek().is(tok::kw_import)) ||
         atModuleDeclaration()) {
    llvm::SMLoc Start = cur().getLocation();
    if (atModuleDeclaration()) {
      rejectModuleDeclaration();
      continue;
    }
    bool Exported = tryConsume(tok::kw_export);
    consume();
    std::string Namespace;
    llvm::SMLoc NameLoc = cur().getLocation();
    bool Valid = true;
    do {
      if (cur().isNot(tok::identifier)) {
        errorAtCur(cur().isOneOf(tok::less, tok::string_literal)
                       ? "Kern has no header files to import; a module is "
                         "named, as in 'import net.http;'"
                   : cur().is(tok::colon)
                       ? "a module has no partitions: the files of its "
                         "directory see each other's declarations"
                       : "expected a module name after 'import': "
                         "'import net.http;'");
        Valid = false;
        break;
      }
      Namespace += (Namespace.empty() ? "" : "::") + consume().getText().str();
    } while (tryConsume(tok::period));
    if (Valid && cur().is(tok::coloncolon)) {
      errorAtCur("the parts of a module's name are joined by '.' in an "
                 "import: 'import net.http;'");
      Valid = false;
    } else if (Valid && cur().is(tok::l_square)) {
      errorAtCur("an import has no attributes");
      Valid = false;
    }
    if (!Valid) {
      skipToStmtEnd();
      continue;
    }
    llvm::SMRange Range = {NameLoc, PrevEnd};
    expect(tok::semi, "after the import");
    Found.push_back(ImportDecl{Ctx.copyString(Namespace), Start, Range,
                               /*Target=*/nullptr, Exported});
  }
  Imports = Ctx.copyArray<ImportDecl>(Found);
  return Imports;
}

void Parser::addImpliedImports(llvm::ArrayRef<ImportDecl> Implied) {
  if (Implied.empty())
    return;
  llvm::SmallVector<ImportDecl, 8> All(Imports.begin(), Imports.end());
  All.append(Implied.begin(), Implied.end());
  Imports = Ctx.copyArray<ImportDecl>(All);
}

std::string Parser::parseModulePath(const char *After, bool PartWillDo) {
  tryConsume(tok::coloncolon);
  if (cur().isNot(tok::identifier)) {
    errorAtCur(llvm::Twine("expected the name of a module ") + After);
    return {};
  }
  llvm::SMLoc Start = cur().getLocation();
  std::string Path = expandAlias(consume().getText()).str();
  while (cur().is(tok::coloncolon) && peek().is(tok::identifier)) {
    consume();
    Path += "::" + consume().getText().str();
  }
  if (PartWillDo ? isPartOfModuleName(Path) : ModuleTypeNames.contains(Path))
    return Path;
  errorNotImported(Path, Start, /*InAlias=*/PartWillDo);
  return {};
}

void Parser::errorNotImported(llvm::StringRef Path, llvm::SMLoc Loc,
                              bool InAlias) {
  // "h::get" with an alias h for a module that is not there: reported
  // where the alias is declared.
  if (!InAlias)
    for (const NamespaceAlias &A : NamespaceAliases)
      if ((Path == A.Target || Path.starts_with(A.Target.str() + "::")) &&
          !isPartOfModuleName(A.Target))
        return;
  std::string Dotted = Path.str();
  for (size_t At; (At = Dotted.find("::")) != std::string::npos;)
    Dotted.replace(At, 2, ".");
  error(Loc, "'" + Path +
                 "' is not a module this file imports; add "
                 "'import " +
                 Dotted + ";' at the top of the file");
}

bool Parser::parseNamespaceAlias(bool Local) {
  consume(); // 'namespace'
  Token Name = consume();
  consume(); // '='
  Token First = peek(cur().is(tok::coloncolon));
  std::string Target = parseModulePath("after '='", /*PartWillDo=*/true);
  if (Target.empty()) {
    if (Local && First.is(tok::identifier)) // its uses are quiet
      NamespaceAliases.push_back(
          {Name.getText(), First.getText(), Name.getLocation()});
    return false;
  }
  if (!expect(tok::semi, "after the module"))
    return false;
  if (Local) {
    for (const NamespaceAlias &A :
         llvm::drop_begin(NamespaceAliases, BlockAliases))
      if (A.Name == Name.getText() && A.Target != Target) {
        error(Name.getLocation(), "'" + Name.getText() +
                                      "' is already short for '" + A.Target +
                                      "' in this block");
        Diags.note(A.Loc, "it is declared here");
      }
    NamespaceAliases.push_back(
        {Name.getText(), Ctx.copyString(Target), Name.getLocation()});
    return true;
  }
  // Those of the file are known already (prescanTypeNames).
  for (const NamespaceAlias &A : NamespaceAliases)
    if (A.Name == Name.getText() && A.Target != Target &&
        A.Loc.getPointer() < Name.getLocation().getPointer()) {
      error(Name.getLocation(), "'" + Name.getText() +
                                    "' is already short for '" + A.Target +
                                    "' in this file");
      Diags.note(A.Loc, "it is declared here");
      return true;
    }
  if (TypeNames.contains(Name.getText()))
    error(Name.getLocation(), "'" + Name.getText() +
                                  "' would be a module and "
                                  "a type; give one of them another name");
  else if (Target != Name.getText() && isPartOfModuleName(Name.getText()))
    error(Name.getLocation(), "'" + Name.getText() +
                                  "' is the name of a "
                                  "module here already; give the alias another "
                                  "one");
  return true;
}

UsingDecl *Parser::parseUsingDecl(bool Local) {
  llvm::SMLoc Start = consume().getLocation(); // 'using'
  tryConsume(tok::kw_typename);
  // "using geom::operator+;"
  for (unsigned I = 0; peek(I).isOneOf(tok::identifier, tok::coloncolon); ++I)
    if (peek(I + 1).is(tok::kw_operator)) {
      errorAtCur("an operator function is found through the types of its "
                 "operands; there is no need to bring it in");
      return nullptr;
    }
  QualifiedName Q;
  if (!peekQualifiedName(Q)) {
    errorAtCur("expected a name with its module, as in "
               "'using std::println;'");
    return nullptr;
  }
  std::string Whole = Q.Qualifier + "::" + Q.Name.getText().str();
  if (!Q.IsType && isPartOfModuleName(Whole) &&
      (!Q.ModuleKnown || ModuleTypeNames.contains(Whole))) {
    errorAtCur("'" + Whole + "' is a module; 'namespace " + Q.Name.getText() +
               " = " + Whole + ";' gives it a short name");
    return nullptr;
  }
  if (!Q.ModuleKnown) {
    if (Q.Qualifier == "::")
      errorAtCur("a name starting with '::' is one of the root module's, and "
                 "only the root module can use them");
    else
      errorNotImported(Q.Qualifier, cur().getLocation());
    return nullptr;
  }
  for (unsigned I = 0; I + 1 != Q.NumTokens; ++I)
    consume();
  Token Name = consume();
  if (cur().is(tok::coloncolon)) { // "using geom::Color::Red;"
    errorAtCur("a using-declaration takes a name of a module; 'using enum' "
               "brings in the names of an enum, and 'using Name = type;' "
               "gives a type declared inside a class a name");
    return nullptr;
  }
  if (cur().is(tok::comma)) {
    errorAtCur("one using-declaration names one name; write one for each");
    return nullptr;
  }
  if (!expect(tok::semi, "after the using-declaration"))
    return nullptr;
  bool Builtin = Q.Qualifier == "std" && isBuiltinStdName(Name);
  llvm::StringRef Qualifier = Ctx.copyString(Q.Qualifier);
  if (Local) {
    LocalUsings.push_back({Qualifier, Name.getText()});
    if (Q.IsType)
      noteLocalType(Name.getText());
  } else {
    if (Q.IsType)
      checkSkimmed(Name.getLocation(), Name.getText(), /*Template=*/false);
  }
  return Ctx.create<UsingDecl>(Qualifier, Name.getText(), Name.getLocation(),
                               Builtin, rangeFrom(Start));
}

Stmt *Parser::parseUsingNamespace() {
  llvm::SMLoc Start = consume().getLocation(); // 'using'
  consume();                                   // 'namespace'
  llvm::SMLoc NameStart = cur().getLocation();
  std::string Path =
      parseModulePath("after 'using namespace'", /*PartWillDo=*/false);
  if (Path.empty())
    return nullptr;
  llvm::SMRange NameRange = rangeFrom(NameStart);
  if (!expect(tok::semi, "after the module"))
    return nullptr;
  llvm::StringRef Qualifier = Ctx.copyString(Path);
  UsedNamespaces.push_back(Qualifier);
  return Ctx.create<UsingNamespaceStmt>(Qualifier, NameRange, rangeFrom(Start));
}

bool Parser::atModuleDeclaration() const {
  // "module;", "module geom;", "module :private;", also behind 'export'.
  // 'module' is a name like any other; no declaration goes on like this.
  unsigned At = cur().is(tok::kw_export);
  return peek(At).is(tok::identifier) && peek(At).getText() == "module" &&
         (peek(At + 1).isOneOf(tok::semi, tok::colon) ||
          (peek(At + 1).is(tok::identifier) &&
           peek(At + 2).isOneOf(tok::semi, tok::period, tok::colon)));
}

void Parser::rejectModuleDeclaration() {
  errorAtCur("Kern has no module declaration: the directory a file is in is "
             "its module; what is not marked 'export' is private to it");
  skipToStmtEnd();
}

Decl *Parser::parseTopLevelDecl() {
  // The lambdas of a declaration are numbered on their own (ClosureInfo).
  NumLambdas = 0;
  if (atModuleDeclaration()) {
    rejectModuleDeclaration();
    RejectedWhole = true;
    return nullptr;
  }
  switch (cur().getKind()) {
  case tok::kw_import:
    errorAtCur("an import must come before every declaration in the file");
    return nullptr;
  case tok::kw_namespace:
    if (peek().is(tok::identifier) && peek(2).is(tok::equal)) {
      // What it says is in the names the parser makes; the tree has none.
      RejectedWhole = parseNamespaceAlias(/*Local=*/false);
      return nullptr;
    } else
      errorAtCur("there is no 'namespace' declaration in Kern: the "
                 "directory a file is in is its namespace");
    return nullptr;
  case tok::kw_static_assert: {
    // Its expressions are its own, as those of a constant are.
    auto *A = llvm::cast_or_null<StaticAssertStmt>(parseStaticAssert());
    if (!A)
      return nullptr;
    auto *D = Ctx.create<StaticAssertDecl>(A, A->getRange());
    return D;
  }
  case tok::kw_using:
    if ((peek().is(tok::identifier) &&
         peek(2).isOneOf(tok::equal, tok::l_square)) ||
        peek().is(tok::kw_enum))
      break;
    if (atUsingDecl())
      return parseUsingDecl(/*Local=*/false);
    rejectNamespaceUsing();
    return nullptr;
  default:
    break;
  }
  if (cur().isNot(tok::kw_export))
    return parseDeclAfterExport();

  llvm::SMLoc ExportLoc = consume().getLocation();
  if (cur().is(tok::kw_static_assert)) {
    error(ExportLoc, "a static_assert names nothing that could be exported; "
                     "remove 'export'");
    return parseTopLevelDecl();
  }
  if (cur().is(tok::kw_import))
    return parseTopLevelDecl(); // too far down
  if (cur().is(tok::kw_namespace) && peek().is(tok::identifier) &&
      peek(2).is(tok::equal)) {
    error(ExportLoc, "a short name for a module is for the file it is written "
                     "in; 'export import' lets other modules use the module, "
                     "under its own name");
    return parseTopLevelDecl();
  }
  if (cur().is(tok::kw_using) && atUsingDecl()) {
    UsingDecl *U = parseUsingDecl(/*Local=*/false);
    if (U && U->isBuiltin())
      error(ExportLoc, "'std::" + U->getName() +
                           "' is provided by the "
                           "compiler; every module can use it as it is");
    else if (U)
      U->setExported();
    return U;
  }
  if (cur().is(tok::l_brace)) {
    error(ExportLoc, "'export' is written in front of each declaration, not "
                     "around several");
    // What is inside is exported, and read as if each said so.
    consume();
    InExportBlock = true;
    RejectedWhole = true;
    return nullptr;
  }
  Decl *D = parseDeclAfterExport();
  if (!D)
    return nullptr;
  const auto *R = llvm::dyn_cast<RecordDecl>(D);
  const auto *T = llvm::dyn_cast<TemplateDecl>(D);
  if ((R && R->isSpecialization()) || (T && T->isPartialSpecialization())) {
    error(ExportLoc, "a specialization is used wherever its template is; "
                     "'export' goes on the template");
    return D;
  }
  if (const auto *F = llvm::dyn_cast<FunctionDecl>(D);
      F && !F->getQualifier().empty()) {
    error(ExportLoc, "a member function is exported together with its "
                     "class; 'export' goes on the class");
    return D;
  }
  D->setExported();
  return D;
}

bool Parser::parseTemplateParams(
    llvm::SMLoc Start, llvm::SmallVectorImpl<TemplateParam> &Params,
    llvm::SmallVectorImpl<llvm::StringRef> &TypeParams,
    Expr *&ParamConstraints) {
  // A parameter is a type name from where it is written: the concept of
  // a later one can name it, "template<typename T, ConvertibleTo<T> U>".
  // The caller puts TemplateParams and PackNames back afterwards.
  auto Taken = [&](llvm::StringRef Name) {
    if (llvm::any_of(Params,
                     [&](const TemplateParam &P) { return P.Name == Name; })) {
      errorAtCur("redefinition of template parameter '" + Name + "'");
      return true;
    }
    // Inside "template<typename T> class vector" a member template cannot
    // call one of its parameters T as well, as in C++.
    if (llvm::any_of(EnclosingParams,
                     [&](const TemplateParam &P) { return P.Name == Name; })) {
      errorAtCur("template parameter '" + Name + "' has the name of a "
                 "template parameter of the class; give it another one");
      return true;
    }
    return false;
  };
  do {
    if (cur().is(tok::kw_template)) {
      errorAtCur("Kern has no template parameters that are templates; take "
                 "the type made from the template, as in 'typename Box' for "
                 "'Box<int32_t>'");
      return false;
    }
    TemplateParam P;
    // What the concept in front of the parameter asks about: the parameter,
    // or the type of the value.
    ConceptName Asked;
    bool HasConcept = false;
    // 'typename' starts a type, unless a member type follows: "typename
    // T::type N" is a value.
    bool IsType = cur().isOneOf(tok::kw_typename, tok::kw_class) &&
                  !(peek().is(tok::identifier) && peek(2).is(tok::coloncolon));
    if (IsType) {
      consume();
    } else if (unsigned Length = conceptNameLength(0);
               Length != 0 && typeNameLength() == 0 &&
               peek(Length).isOneOf(tok::identifier, tok::ellipsis, tok::comma,
                                    tok::equal, tok::greater)) {
      if (!parseConceptName(Asked))
        return false;
      IsType = HasConcept = true;
    } else {
      // "size_t N", "Color C", "Point P", "auto V", "T... Is": the type of a
      // value. "Small auto V": V's type is Small.
      unsigned TypeStart = Index;
      if (peek(conceptNameLength(0)).is(tok::kw_auto) &&
          conceptNameLength(0) != 0) {
        if (!parseConceptName(Asked))
          return false;
        HasConcept = true;
      }
      if (typeNameLength() == 0 &&
          !cur().isOneOf(tok::kw_const, tok::kw_auto)) {
        errorAtCur("expected 'typename' or the name of a concept to start a "
                   "template parameter, or the type of one that is a value");
        return false;
      }
      size_t Mark = PackUses.size();
      P.ValueType = parseTypeId(/*NeedsTypename=*/true);
      if (!P.ValueType)
        return false;
      // "template<Ts... Vs>" in a class with a pack Ts.
      if (llvm::ArrayRef<llvm::StringRef> Packs = takePackUses(Mark);
          !Packs.empty()) {
        error(P.ValueType->getRange().Start,
              "'" + Packs[0] +
                  "' is a pack of types, and the values of a "
                  "template parameter have one type; 'auto... Vs' takes values "
                  "of any type");
        return false;
      }
      if (HasConcept && !llvm::isa<BuiltinTypeRepr>(P.ValueType)) {
        error(P.ValueType->getRange().Start,
              "write 'auto' alone behind the concept, and what is asked of "
              "the type it points to in a requires-clause");
        return false;
      }
      for (unsigned I = TypeStart; I != Index; ++I)
        P.TypeNamesParam |= Tokens[I].is(tok::identifier) &&
                            llvm::any_of(Params, [&](const TemplateParam &Q) {
                              return Q.Name == Tokens[I].getText();
                            });
    }
    // "typename... Ts": a parameter pack.
    P.IsPack = tryConsume(tok::ellipsis);
    if (cur().is(tok::identifier)) {
      if (Taken(cur().getText()))
        return false;
      P.Name = consume().getText();
    } else if (cur().isOneOf(tok::comma, tok::equal, tok::greater)) {
      // "template<typename, size_t>": nobody names it, and messages say
      // which one it is.
      P.Name = Ctx.copyString(
          "(unnamed " +
          std::to_string(EnclosingParams.size() + Params.size() + 1) + ")");
    } else {
      errorAtCur(P.ValueType && cur().is(tok::l_paren)
                     ? "give the function pointer type a name to take one as a "
                       "template argument: 'using Fn = R(*)(Args...);', then "
                       "'template<Fn F>'"
                     : "expected the name of the template parameter");
      return false;
    }
    if (P.IsPack)
      PackNames.push_back(P.Name);
    if (HasConcept)
      ParamConstraints =
          makeConjunction(ParamConstraints, makeParamConstraint(Asked, P));
    // The default cannot name the parameter it is for.
    if (!parseTemplateParamDefault(P))
      return false;
    Params.push_back(P);
    if (IsType) {
      TypeParams.push_back(P.Name);
      TemplateParams.push_back(P.Name);
    }
  } while (tryConsume(tok::comma));
  if (!consumeTemplateClose("to close the template parameters"))
    return false;
  return true;
}

/// Whether Name, a template parameter, is in a part of R that a call's
/// argument fills in: not under "typename X::", "decltype" or "...[I]",
/// which say nothing about it, as in C++ ([temp.deduct.type]/5).
static bool namesDeducibly(const TypeRepr *R, llvm::StringRef Name) {
  if (!R)
    return false;
  if (const auto *Named = llvm::dyn_cast<NamedTypeRepr>(R)) {
    if (Named->getOuter())
      return false;
    if (Named->getQualifier().empty() && !Named->hasTemplateArgs() &&
        Named->getName() == Name)
      return true;
    return llvm::any_of(Named->getTemplateArgs(), [&](const TypeRepr *A) {
      return namesDeducibly(A, Name);
    });
  }
  if (const auto *Value = llvm::dyn_cast<ValueTypeRepr>(R)) {
    const auto *Ref = llvm::dyn_cast<DeclRefExpr>(Value->getValue());
    return Ref && Ref->getQualifier().empty() && !Ref->hasTemplateArgs() &&
           Ref->getName() == Name;
  }
  if (const auto *X = llvm::dyn_cast<PackExpansionTypeRepr>(R))
    return namesDeducibly(X->getPattern(), Name);
  if (const auto *Ptr = llvm::dyn_cast<PointerTypeRepr>(R))
    return namesDeducibly(Ptr->getPointee(), Name);
  if (const auto *Ref = llvm::dyn_cast<ReferenceTypeRepr>(R))
    return namesDeducibly(Ref->getReferent(), Name);
  if (const auto *Fn = llvm::dyn_cast<FunctionTypeRepr>(R))
    return namesDeducibly(Fn->getReturnType(), Name) ||
           llvm::any_of(Fn->getParams(), [&](const TypeRepr *P) {
             return namesDeducibly(P, Name);
           });
  return false;
}

bool Parser::checkPacksDeducible(llvm::SMLoc Start,
                                 llvm::ArrayRef<TemplateParam> Params,
                                 const FunctionDecl *F, bool Lambda) {
  // The arguments written in a call, "f<int32_t, bool>(...)", go to the
  // first pack and all the rest to it, so a parameter after a pack is
  // never written: it is worked out from the arguments of the call, or
  // it has a default ([temp.param]/14). Unlike clang and GCC, which take
  // such a template and fail at every call, this is said here.
  const TemplateParam *Pack = nullptr;
  for (const TemplateParam &P : Params) {
    if (!Pack) {
      if (P.IsPack)
        Pack = &P;
      continue;
    }
    if (P.Default || P.IsPack ||
        llvm::any_of(F->getParams(), [&](const ParamDecl *Q) {
          return namesDeducibly(Q->getTypeRepr(), P.Name);
        }))
      continue;
    error(Start, "template parameter '" + P.Name +
                     "' comes after the parameter pack '" + Pack->Name +
                     "', so it cannot be written in a call; it has to be "
                     "worked out from the arguments, and no parameter of " +
                     (Lambda ? std::string("the lambda")
                             : "'" + F->getName().str() + "'") +
                     " says what it is; give it a default or move it before "
                     "the pack");
    return false;
  }
  return true;
}

bool Parser::checkParamOrder(llvm::SMLoc Start,
                             llvm::ArrayRef<TemplateParam> Params) {
  // Arguments are given from the left, so the parameters that can go
  // without one are the last ones.
  for (size_t I = 1; I < Params.size(); ++I)
    if (Params[I - 1].Default && !Params[I].Default && !Params[I].IsPack) {
      error(Start, "template parameter '" + Params[I].Name +
                       "' has no default, but '" + Params[I - 1].Name +
                       "' before it has one");
      return false;
    }
  for (size_t I = 0; I + 1 < Params.size(); ++I)
    if (Params[I].IsPack) {
      error(Start, "the parameter pack '" + Params[I].Name +
                       "' must be the last template parameter");
      return false;
    }
  return true;
}

bool Parser::checkTemplateHead(llvm::SMLoc Start,
                               llvm::ArrayRef<TemplateParam> Params,
                               const Decl *Pattern) {
  for (const TemplateParam &P : Params)
    if (P.Name == Pattern->getName()) {
      error(Pattern->getNameLoc(),
            "'" + P.Name +
                "' is a parameter of this template; the template "
                "cannot have the same name");
      return false;
    }
  // A function template can have packs anywhere: what comes after one is
  // worked out from the arguments of a call.
  if (const auto *F = llvm::dyn_cast<FunctionDecl>(Pattern))
    return checkPacksDeducible(Start, Params, F);
  // "template<typename... As, typename... Bs> struct S<L<As...>,
  // L<Bs...>>": each parameter is worked out from the arguments. Anywhere
  // else the arguments are given in order, and a pack takes the rest.
  const auto *R = llvm::dyn_cast<RecordDecl>(Pattern);
  if (!R || !R->isSpecialization())
    return checkParamOrder(Start, Params);
  for (const TemplateParam &P : Params)
    if (P.Default) {
      error(
          P.Default->getRange().Start,
          "'" + P.Name +
              "' cannot have a default here: the parameters of a "
              "partial specialization are worked out from the arguments it is "
              "for");
      return false;
    }
  return true;
}

void Parser::rejectExplicitInstantiation(llvm::SMLoc Start) {
  error(Start, "Kern has no explicit instantiation: what a program uses of a "
               "template is made where it is used, and only once; leave this "
               "out");
  skipToStmtEnd();
  RejectedWhole = true;
}

// template-decl:
//   'template' '<' template-param (',' template-param)* '>' decl
// template-param:
//   ('typename' | 'class') identifier
//   integer-type identifier            a value: "size_t N", "bool Flag"
Decl *Parser::parseTemplateDecl() {
  // A template is compiled by the modules that use it.
  llvm::scope_exit Travels(
      [this, Begin = Index] { noteTravellingNames(Begin); });
  llvm::SMLoc Start = consume().getLocation(); // 'template'
  // "template struct Box<int32_t>;"
  if (cur().isNot(tok::less) && cur().isNot(tok::eof)) {
    rejectExplicitInstantiation(Start);
    return nullptr;
  }
  if (!expect(tok::less, "after 'template'"))
    return nullptr;
  if (InTemplate) {
    error(Start, "a template inside a template is not implemented yet");
    return nullptr;
  }
  // "template<> struct hash<Point> { ... };"
  if (tryConsume(tok::greater)) {
    if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union))
      return parseRecordDecl(/*IsSpecialization=*/true);
    // "template<> constexpr bool x_v<int32_t> = true;"
    llvm::SaveAndRestore<bool> Variable(InVariableSpecialization, true);
    llvm::SMLoc DeclLoc = cur().getLocation();
    Decl *D = parseDeclAfterExport();
    if (D && !llvm::isa<RecordDecl>(D)) {
      error(DeclLoc, "only a class template or a variable template can be "
                     "specialized (spec §8.3); for a function, write an "
                     "overload");
      RejectedWhole = true;
      return nullptr;
    }
    return D;
  }
  if (!TemplateParams.empty()) {
    error(Start, "a template inside a template is not implemented yet");
    return nullptr;
  }
  llvm::SmallVector<TemplateParam, 2> Params;
  llvm::SmallVector<llvm::StringRef, 2> TypeParams;
  // "template<Key K>" is "template<typename K> requires Key<K>".
  Expr *ParamConstraints = nullptr;
  llvm::scope_exit ForgetPacks([this] {
    TemplateParams.clear();
    PackNames.clear();
    PackUses.clear();
  });
  // Which parameters can be packs and which need a default depends on what
  // it is, known after the declaration.
  if (!parseTemplateParams(Start, Params, TypeParams, ParamConstraints))
    return nullptr;

  // Inside the declaration the parameters are type names. The bodies are
  // parsed even in a module that is only read for its declarations: an
  // instantiation in another module is checked, and compiled, from them.
  bool SavedSkipBodies = SkipBodies;
  SkipBodies = false;
  TemplateParams = TypeParams;
  InTemplate = true;
  // The member templates of a class template see these parameters too.
  llvm::SaveAndRestore<llvm::ArrayRef<TemplateParam>> Enclosing(
      EnclosingParams, Params);
  Decl *Pattern = nullptr;
  Decl *Concept = nullptr;
  Expr *Requires = nullptr;
  if (cur().is(tok::kw_concept)) {
    Concept = parseConcept(Start, Params);
  } else {
    // "template<typename T> requires C<T>"
    bool Ok = true;
    if (tryConsume(tok::kw_requires))
      Ok = (Requires = parseConstraintClause()) != nullptr;
    if (Ok)
      Pattern = parseDeclAfterExport();
    Requires = makeConjunction(ParamConstraints, Requires);
  }
  InTemplate = false;
  TemplateParams.clear();
  SkipBodies = SavedSkipBodies;
  // A template's name is known before parsing, as a type's is.
  if (Concept)
    checkSkimmed(Concept->getNameLoc(), Concept->getName(), /*Template=*/true);
  if (const auto *R = llvm::dyn_cast_if_present<RecordDecl>(Pattern);
      R && !R->isSpecialization())
    checkSkimmed(R->getNameLoc(), R->getName(), /*Template=*/true);
  if (const auto *A = llvm::dyn_cast_if_present<AliasDecl>(Pattern))
    checkSkimmed(A->getNameLoc(), A->getName(), /*Template=*/true);
  if (const auto *F = llvm::dyn_cast_if_present<FunctionDecl>(Pattern);
      F && !F->getName().starts_with("operator") &&
      !F->getName().starts_with("~"))
    checkSkimmed(F->getNameLoc(), F->getName(), /*Template=*/true);
  if (Concept) {
    if (!checkParamOrder(Start, Params))
      return nullptr;
    if (ParamConstraints)
      error(Start, "the parameters of a concept are written with 'typename'; "
                   "what the concept requires goes after the '='");
    return Concept;
  }
  if (!Pattern) {
    InventedParams.clear();
    return nullptr;
  }
  // The declaration has been parsed to its end, so after these errors the
  // parser carries on with the next one as usual.
  if (!checkTemplateHead(Start, Params, Pattern)) {
    InventedParams.clear();
    RejectedWhole = true;
    return nullptr;
  }
  if (const auto *F = llvm::dyn_cast<FunctionDecl>(Pattern)) {
    if (!F->getQualifier().empty()) {
      error(Start, "a member function that is a template, or that belongs to "
                   "one, is defined inside its class");
      Ctx.addRejectedDefinition(F->getQualifier(), F->getName());
    } else if (F->isExternC())
      error(Start, "an extern \"C\" function cannot be a template");
  } else if (!llvm::isa<RecordDecl>(Pattern) &&
             !llvm::isa<AliasDecl>(Pattern)) {
    error(Start, "only classes, functions, variables and type aliases can be "
                 "templates");
    return nullptr;
  }
  // In the order of C++: the template parameters, the requires-clause,
  // the 'auto' parameters, and what follows the parameter list.
  Expr *Trailing = nullptr;
  if (auto *F = llvm::dyn_cast<FunctionDecl>(Pattern)) {
    for (const InventedParam &P : InventedParams) {
      Params.push_back({P.Name, nullptr, P.IsPack});
      Requires = makeConjunction(Requires, P.Constraint);
    }
    InventedParams.clear();
    Trailing = F->getRequiresClause();
    Requires = makeConjunction(Requires, Trailing);
    F->setRequiresClause(nullptr);
  }
  auto *T = Ctx.create<TemplateDecl>(Pattern->getName(), Pattern->getNameLoc(),
                                     Ctx.copyArray<TemplateParam>(Params),
                                     Pattern, rangeFrom(Start));
  T->setRequiresClause(Requires);
  if (Trailing)
    T->setClauseNamesParams();
  return T;
}

Decl *Parser::wrapInventedParams(FunctionDecl *F,
                                 llvm::SmallVectorImpl<TemplateParam> &Params,
                                 Expr *Requires, size_t FirstInvented,
                                 llvm::SMLoc Start) {
  // Only the special members and the comparisons of a class can be what the
  // compiler would write, and a template is never one of them: T(const T&)
  // is the copy constructor also when a template could take the same
  // argument.
  if (F->isDefaulted()) {
    InventedParams.resize(std::min(FirstInvented, InventedParams.size()));
    error(Start, F->isDefaultedComparison()
                     ? "a comparison made from a template cannot be "
                       "'= default': it compares two objects of the class it "
                       "is in"
                     : "a constructor template cannot be '= default'; only "
                       "the default, copy and move constructors can");
    return nullptr;
  }
  // In the order of C++: the template parameters, the requires-clause,
  // the 'auto' parameters, and what follows the parameter list.
  for (size_t I = FirstInvented; I < InventedParams.size(); ++I) {
    Params.push_back(
        {InventedParams[I].Name, nullptr, InventedParams[I].IsPack});
    Requires = makeConjunction(Requires, InventedParams[I].Constraint);
  }
  InventedParams.resize(std::min(FirstInvented, InventedParams.size()));
  Expr *Trailing = F->getRequiresClause();
  Requires = makeConjunction(Requires, Trailing);
  F->setRequiresClause(nullptr);
  auto *T = Ctx.create<TemplateDecl>(F->getName(), F->getNameLoc(),
                                     Ctx.copyArray<TemplateParam>(Params), F,
                                     rangeFrom(Start));
  T->setRequiresClause(Requires);
  if (Trailing)
    T->setClauseNamesParams();
  return T;
}

// member-template:
//   'template' '<' template-param (',' template-param)* '>'
//   ('requires' constraint)? member
//   'template' '<' '>' (record-decl | static-variable)
Decl *Parser::parseMemberTemplate(AccessSpecifier Access, unsigned Index,
                                  llvm::StringRef ClassName, bool &ReadToEnd) {
  ReadToEnd = false;
  // Compiled by the modules that call it, also when the class is not a
  // template. (Index is the parameter here, hence this->.)
  llvm::scope_exit Travels(
      [this, Begin = this->Index] { noteTravellingNames(Begin); });
  llvm::SMLoc Start = consume().getLocation(); // 'template'
  if (!expect(tok::less, "after 'template'"))
    return nullptr;
  if (tryConsume(tok::greater)) {
    // "template<> struct node<bool> { ... };"
    llvm::SMLoc DeclLoc = cur().getLocation();
    llvm::SaveAndRestore<bool> NotTemplate(InTemplate, false);
    llvm::SaveAndRestore<bool> NotMember(InMemberTemplate, false);
    if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union)) {
      llvm::SaveAndRestore<unsigned> Lambdas(NumLambdas, 0);
      RecordDecl *R = parseRecordDecl(/*IsSpecialization=*/true);
      return R ? markMember(R, Access) : nullptr;
    }
    // "template<> constexpr bool fits<bool> = true;"
    if (cur().is(tok::kw_static)) {
      errorAtCur("a specialization is static if its template is; leave out "
                 "'static'");
      consume();
    }
    bool IsConstinit = tryConsume(tok::kw_constinit);
    if ((IsConstinit || tryConsume(tok::kw_constexpr)) &&
        !declaresFunctionAhead()) {
      llvm::SaveAndRestore<bool> Variable(InVariableSpecialization, true);
      llvm::SaveAndRestore<unsigned> Lambdas(NumLambdas, 0);
      MemberSpecArgs.reset();
      VarDecl *V = parseStaticDataMember(Start, IsConstinit);
      if (!V)
        return nullptr;
      ReadToEnd = true;
      if (MemberSpecArgs) {
        V->setAccess(Access);
        return wrapMemberVariable(V, /*IsSpecialization=*/true);
      }
      error(V->getNameLoc(), "expected the template arguments this "
                             "specialization is for after '" +
                                 V->getName() + "'");
      return nullptr;
    }
    error(DeclLoc, "only a class template or a variable template can be "
                   "specialized (spec §8.3); for a function, write an "
                   "overload");
    return nullptr;
  }
  // Inside a class template the parameters of the class stay in scope:
  // the type names, the packs, what an expansion has not claimed yet.
  llvm::SmallVector<llvm::StringRef, 4> OuterTypeNames(TemplateParams.begin(),
                                                       TemplateParams.end());
  size_t OuterPacks = PackNames.size(), OuterUses = PackUses.size();
  size_t FirstInvented = InventedParams.size();
  llvm::scope_exit Restore([&] {
    TemplateParams.assign(OuterTypeNames.begin(), OuterTypeNames.end());
    PackNames.resize(OuterPacks);
    PackUses.resize(std::min(OuterUses, PackUses.size()));
    InventedParams.resize(std::min(FirstInvented, InventedParams.size()));
  });
  llvm::SmallVector<TemplateParam, 2> Params;
  llvm::SmallVector<llvm::StringRef, 2> TypeParams;
  Expr *Requires = nullptr;
  if (!parseTemplateParams(Start, Params, TypeParams, Requires))
    return nullptr;
  TemplateParams.assign(OuterTypeNames.begin(), OuterTypeNames.end());
  TemplateParams.append(TypeParams.begin(), TypeParams.end());
  llvm::SaveAndRestore<bool> InTemplateNow(InTemplate, true);
  llvm::SaveAndRestore<bool> Member(InMemberTemplate, true);
  llvm::SaveAndRestore<bool> ParseBody(SkipBodies, false);
  if (tryConsume(tok::kw_requires)) {
    Expr *Clause = parseConstraintClause();
    if (!Clause)
      return nullptr;
    Requires = makeConjunction(Requires, Clause);
  }
  // "template <typename U> friend void f(U u);": not a member.
  llvm::SMLoc FriendLoc;
  if (cur().is(tok::kw_friend))
    FriendLoc = consume().getLocation();
  llvm::SaveAndRestore<bool> Friend(AtFriend, FriendLoc.isValid());
  FriendOf = nullptr;
  if (cur().is(tok::kw_virtual) && !AtFriend) {
    errorAtCur("a member function template cannot be virtual: each of its "
               "instances would need a place in the table of virtual "
               "functions, and they are not known when the table is made");
    return nullptr;
  }
  // What is declared inside a class template sees these parameters too.
  llvm::SmallVector<TemplateParam, 4> All(EnclosingParams);
  All.append(Params.begin(), Params.end());
  llvm::SaveAndRestore<llvm::ArrayRef<TemplateParam>> Enclosing(EnclosingParams,
                                                                All);
  Decl *D;
  MemberSpecArgs.reset();
  if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union)) {
    // "auto" in a member function of this class makes a template again.
    llvm::SaveAndRestore<bool> NotMember(InMemberTemplate, false);
    llvm::SaveAndRestore<unsigned> Lambdas(NumLambdas, 0);
    D = parseRecordDecl(/*IsSpecialization=*/false);
  } else if (cur().is(tok::kw_using)) {
    D = parseAlias();
  } else {
    D = parseMember(Access, Index, ClassName);
  }
  if (!D)
    return nullptr;
  ReadToEnd = true;
  if (auto *V = llvm::dyn_cast<VarDecl>(D))
    D = wrapMemberVariable(V, MemberSpecArgs.has_value());
  if (llvm::isa<RecordDecl, AliasDecl>(D)) {
    checkSkimmed(D->getNameLoc(), D->getName(), /*Template=*/true);
    if (!checkTemplateHead(Start, Params, D))
      return nullptr;
    auto *T = Ctx.create<TemplateDecl>(D->getName(), D->getNameLoc(),
                                       Ctx.copyArray<TemplateParam>(Params),
                                       markMember(D, Access), rangeFrom(Start));
    T->setRequiresClause(Requires);
    return T;
  }
  auto *F = llvm::dyn_cast<FunctionDecl>(D);
  if (!F) {
    error(Start, llvm::isa<FieldDecl>(D)
                     ? "a data member that each object has cannot be a "
                       "template; a constant of the class can: 'static "
                       "constexpr'"
                     : "only functions, classes, static data members and "
                       "type aliases can be templates inside a class");
    return nullptr;
  }
  if (FriendLoc.isValid() && !checkFriendFunction(FriendLoc, F))
    return nullptr;
  if (!checkPacksDeducible(Start, Params, F))
    return nullptr;
  if (F->isDestructor()) {
    error(Start, "a destructor cannot be a template");
    return nullptr;
  }
  return llvm::cast_or_null<TemplateDecl>(
      wrapInventedParams(F, Params, Requires, FirstInvented, Start));
}

Decl *Parser::markMember(Decl *D, AccessSpecifier Access) {
  if (auto *R = llvm::dyn_cast<RecordDecl>(D)) {
    R->setAccess(Access);
    if (!R->getSpecQualifier().empty())
      error(R->getNameLoc(),
            "inside a class only its own templates are specialized, by their "
            "names alone; '" +
                R->getSpecQualifier() + "::" + R->getName() +
                "' is specialized at namespace scope");
  } else {
    llvm::cast<AliasDecl>(D)->setAccess(Access);
  }
  return D;
}

RecordDecl *Parser::wrapMemberVariable(VarDecl *V, bool IsSpecialization) {
  RecordDecl *R = wrapVariableTemplate(
      V, {}, MemberSpecArgs ? *MemberSpecArgs : llvm::ArrayRef<TypeRepr *>(),
      IsSpecialization);
  // Whoever can name the template can use the variables made from it.
  R->setAccess(V->getAccess());
  V->setAccess(AccessSpecifier::Public);
  return R;
}

bool Parser::isTemplateFriend() const {
  // "template <typename U> friend class Box;": past the parameters. A
  // function, "template <typename U> friend void f(U);", is read as a
  // member template is (parseMemberTemplate).
  unsigned I = 1, Depth = 0;
  for (;; ++I) {
    const Token &T = peek(I);
    if (T.is(tok::eof) || T.isOneOf(tok::semi, tok::l_brace))
      return false;
    if (T.isOneOf(tok::less, tok::l_paren))
      ++Depth;
    else if (T.isOneOf(tok::greater, tok::r_paren) && --Depth == 0)
      break;
  }
  return peek(I + 1).is(tok::kw_friend) &&
         peek(I + 2).isOneOf(tok::kw_class, tok::kw_struct, tok::kw_union);
}

// template-friend:
//   'template' '<' template-params '>' 'friend' ('class' | 'struct')
//       qualified-name ';'
void Parser::parseTemplateFriend(
    llvm::SmallVectorImpl<RecordDecl::FriendTemplateName> &Out) {
  llvm::SMLoc Start = consume().getLocation(); // 'template'
  llvm::SmallVector<TemplateParam, 2> Params;
  Expr *Requires = nullptr;
  {
    // The names of the parameters mean nothing behind them.
    llvm::SmallVector<llvm::StringRef, 4> Outer(TemplateParams.begin(),
                                                TemplateParams.end());
    size_t OuterPacks = PackNames.size(), OuterUses = PackUses.size();
    llvm::SmallVector<llvm::StringRef, 2> TypeParams;
    bool Read = expect(tok::less, "after 'template'") &&
                parseTemplateParams(Start, Params, TypeParams, Requires);
    if (Read && tryConsume(tok::kw_requires)) {
      TemplateParams.append(TypeParams.begin(), TypeParams.end());
      Expr *Clause = parseConstraintClause();
      Read = Clause != nullptr;
      Requires = makeConjunction(Requires, Clause);
    }
    TemplateParams.assign(Outer.begin(), Outer.end());
    PackNames.resize(OuterPacks);
    PackUses.resize(std::min(OuterUses, PackUses.size()));
    if (!Read) {
      skipToStmtEnd();
      return;
    }
  }
  consume(); // 'friend'
  consume(); // 'class', 'struct' or 'union' (isTemplateFriend)
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected the name of a class template after 'friend class'");
    skipToStmtEnd();
    return;
  }
  llvm::SMLoc NameStart = cur().getLocation();
  std::string Name = consume().getText().str();
  if (cur().is(tok::coloncolon))
    Name = expandAlias(Name).str();
  while (cur().is(tok::coloncolon) && peek().is(tok::identifier)) {
    consume();
    Name += "::" + consume().getText().str();
  }
  llvm::SMRange Range = rangeFrom(NameStart);
  if (!expect(tok::semi, "after the friend declaration")) {
    skipToStmtEnd();
    return;
  }
  auto *Head = Ctx.create<TemplateDecl>(Ctx.copyString(Name), NameStart,
                                        Ctx.copyArray<TemplateParam>(Params),
                                        nullptr, Range);
  Head->setRequiresClause(Requires);
  Out.push_back({Head->getName(), Range, Head});
}

// friend-decl:
//   'friend' ('class' | 'struct' | 'union')? type ';'
//   'friend' function-decl
Decl *
Parser::parseFriend(llvm::StringRef ClassName,
                    llvm::SmallVectorImpl<RecordDecl::FriendType> &Types) {
  llvm::SMLoc FriendLoc = consume().getLocation();
  if (cur().is(tok::l_square) && peek().is(tok::l_square)) {
    errorAtCur("attributes go in front of 'friend'");
    skipBalanced();
  }
  // "friend class X;", "friend X;": a class whose members get access.
  std::optional<TagKind> Tag;
  if (cur().isOneOf(tok::kw_class, tok::kw_struct, tok::kw_union)) {
    Tag = cur().is(tok::kw_class)    ? TagKind::Class
          : cur().is(tok::kw_struct) ? TagKind::Struct
                                     : TagKind::Union;
    consume();
  }
  if (unsigned Length = typeNameLength();
      Tag || (Length && peek(Length).is(tok::semi))) {
    // "friend class T;" with T a template parameter ([dcl.type.elab]/2).
    if (Tag && Length == 1 &&
        llvm::is_contained(TemplateParams, cur().getText()))
      errorAtCur("'" + cur().getText() + "' is a template parameter, and '" +
                 getSpelling(*Tag) +
                 "' goes only with the name of a class; "
                 "write 'friend " +
                 cur().getText() + ";'");
    TypeRepr *T = parseType();
    if (!T || !expect(tok::semi, "after the friend declaration")) {
      skipToStmtEnd();
      return nullptr;
    }
    Types.push_back({T, Tag});
    return nullptr;
  }
  // A function: not a member, whatever the access specifier above it.
  llvm::SaveAndRestore<bool> Friend(AtFriend, true);
  FriendOf = nullptr;
  Decl *D = parseMember(AccessSpecifier::Public, 0, ClassName);
  if (!D) {
    skipToStmtEnd();
    return nullptr;
  }
  // "friend void f(auto x)": a friend function template.
  auto *T = llvm::dyn_cast<TemplateDecl>(D);
  auto *F = llvm::dyn_cast<FunctionDecl>(T ? T->getPattern() : D);
  if (!F) {
    error(FriendLoc, "a friend is a function or a class; write 'friend "
                     "class X;' for a class");
    return nullptr;
  }
  if (!checkFriendFunction(FriendLoc, F))
    return nullptr;
  return D;
}

bool Parser::atFriendMember(bool HasType) const {
  if (!AtFriend)
    return false;
  unsigned Length = typeNameLength();
  if (!Length || peek(Length).isNot(tok::coloncolon))
    return false;
  if (HasType)
    return true;
  const Token &Next = peek(Length + 1);
  return Next.isOneOf(tok::tilde, tok::kw_operator) ||
         (Next.is(tok::identifier) && peek(Length + 2).is(tok::l_paren));
}

bool Parser::checkFriendInstance(FunctionDecl *F,
                                 llvm::ArrayRef<TypeRepr *> Args) {
  if (!F)
    return false;
  if (InMemberTemplate) {
    error(F->getNameLoc(), "a friend declaration names a whole function "
                           "template or one instance of it; leave out the "
                           "'<...>' for the template, or 'template<...>' for "
                           "an instance");
    return false;
  }
  if (F->getBody() || F->isDeleted()) {
    error(F->getNameLoc(), "a friend declaration only names an instance of a "
                           "function template; the template defines it");
    return false;
  }
  for (const ParamDecl *P : F->getParams())
    if (P->getDefaultArg()) {
      error(P->getLoc(), "a default argument goes where the template is "
                         "declared");
      return false;
    }
  F->setInstanceArgs(Ctx.copyArray<TypeRepr *>(Args));
  return true;
}

FunctionDecl *Parser::parseFriendMember(llvm::SMLoc Start, TypeRepr *Type) {
  std::string Path;
  TypeRepr *Class;
  {
    llvm::SaveAndRestore<bool> Before(TypeBeforeMember, true);
    Class = parseType();
  }
  if (!Class || !expect(tok::coloncolon, "after the class"))
    return nullptr;
  const auto *Named = llvm::dyn_cast<NamedTypeRepr>(Class);
  if (!Named) {
    error(Class->getRange().Start, "expected the name of a class before '::'");
    return nullptr;
  }
  for (const NamedTypeRepr *N = Named; N;
       N = llvm::dyn_cast_or_null<NamedTypeRepr>(N->getOuter()))
    Path = N->getName().str() + (Path.empty() ? "" : "::" + Path);
  // The parameters can also name the types declared in that class.
  llvm::SaveAndRestore<llvm::SmallVector<llvm::StringRef, 2>> Names(
      ClassTypeNames);
  for (const auto &Entry : TypeNames)
    if (Entry.getKey().starts_with(Path + "::"))
      ClassTypeNames.push_back(Entry.getKey().substr(Path.size() + 2));

  llvm::SMLoc ClassLoc = Class->getRange().Start;
  Token Name = cur();
  FunctionDecl *F = nullptr;
  if (!Type && Name.is(tok::kw_operator)) {
    F = parseConversionOperator(Start, /*OutOfClass=*/true);
  } else if (!Type) {
    bool IsDestructor = tryConsume(tok::tilde);
    Name = cur();
    if (Name.isNot(tok::identifier) || Name.getText() != Named->getName() ||
        peek().isNot(tok::l_paren)) {
      errorAtCur(IsDestructor ? "expected '" + Named->getName() + "' after '~'"
                              : "a friend function needs its return type in "
                                "front: 'friend T " +
                                    Path + "::" + Name.getText() + "(...)'");
      return nullptr;
    }
    F = parseConstructorOrDestructor(Start, consume(), IsDestructor,
                                     /*OutOfClass=*/true);
  } else {
    llvm::StringRef OperatorName;
    std::optional<llvm::SmallVector<TypeRepr *, 2>> InstanceArgs;
    if (Name.is(tok::kw_operator)) {
      OperatorName = parseOperatorName();
      if (OperatorName.empty())
        return nullptr;
    } else if (Name.is(tok::identifier)) {
      consume();
    }
    if (cur().is(tok::less) && !parseTemplateArgs(InstanceArgs.emplace()))
      return nullptr;
    if (cur().isNot(tok::l_paren)) {
      errorAtCur("expected a member function of '" + Path +
                 "', with its "
                 "parameters; a friend is a function or a class");
      return nullptr;
    }
    F = parseFunctionAfterName(Start, Type, Name, /*IsExternC=*/false,
                               /*IsMember=*/true, OperatorName,
                               /*OutOfClass=*/true);
    if (InstanceArgs && !checkFriendInstance(F, *InstanceArgs))
      return nullptr;
  }
  if (!F)
    return nullptr;
  if (F->getBody() || F->isDeleted()) {
    error(F->getNameLoc(), "a friend declaration only names a member function "
                           "of another class; that class declares it, and it "
                           "is defined there or outside of both");
    return nullptr;
  }
  for (const ParamDecl *P : F->getParams())
    if (P->getDefaultArg()) {
      error(P->getLoc(), "a default argument goes where the function is "
                         "declared, in '" +
                             Path + "'");
      return nullptr;
    }
  F->setQualifier(Ctx.copyString(Path), ClassLoc);
  FriendOf = Class;
  return F;
}

bool Parser::checkFriendFunction(llvm::SMLoc FriendLoc, FunctionDecl *F) {
  if (F->isVirtualWritten()) {
    error(FriendLoc, "a friend declaration cannot be 'virtual': it declares "
                     "no member of this class");
    return false;
  }
  if (F->isStatic()) {
    error(FriendLoc, "a friend function is not a member, so it cannot be "
                     "'static'");
    return false;
  }
  if (F->isConstructor() || F->isDestructor() || F->isConversion())
    if (!FriendOf) {
      error(FriendLoc, "a constructor, destructor or conversion operator of "
                       "this class has access already; for another class C "
                       "write 'friend C::C(...);'");
      return false;
    }
  if (FriendOf && !F->isDefaulted())
    return true;
  if (F->isExplicitObject()) {
    error(FriendLoc, "a friend function is not a member, so it has no "
                     "explicit object parameter");
    return false;
  }
  if (F->isConst() ||
      F->getRefQualifier() != FunctionDecl::RefQualifier::None) {
    error(FriendLoc, "a friend function is not a member and has no object, "
                     "so it cannot be 'const', '&' or '&&'");
    return false;
  }
  if (F->isDefaulted() && (FriendOf || !F->isDefaultedComparison())) {
    error(FriendLoc, "of the friend functions only 'operator==' and "
                     "'operator<=>' of this class can be '= default'");
    return false;
  }
  F->setFriend();
  return true;
}

bool Parser::atUsingDecl() const {
  // "using geom::area;", but not "using Color::Red;"
  unsigned At = 1 + peek().is(tok::kw_typename);
  return peek(At).is(tok::coloncolon) ||
         (peek(At).is(tok::identifier) && peek(At + 1).is(tok::coloncolon) &&
          !isTypeNameBeforeColons(peek(At), peek(At + 1)));
}

void Parser::rejectNamespaceUsing() {
  if (peek().is(tok::kw_namespace))
    errorAtCur("'using namespace' is written inside a function; at namespace "
               "scope it would give every name of the other module to the "
               "whole module. 'using std::println;' brings in one name");
  else if (isTypeName(peek())) // "using Color::Red;"
    errorAtCur("'using' gives a type another name, 'using Name = type;', or "
               "brings in all the names of an enum, 'using enum Color;'; it "
               "does not bring in a single name");
  else
    errorAtCur("'using' gives a type another name, 'using Name = type;', or "
               "brings in a name of a module, 'using std::println;'");
}

// alias-decl:
//   'using' identifier '=' type ';'
Decl *Parser::parseAlias(bool Local) {
  if (!Local && peek().is(tok::kw_enum)) {
    errorAtCur("'using enum' is written inside a function; at namespace "
               "scope it would give the names of the enum to the whole "
               "module");
    return nullptr;
  }
  llvm::SMLoc Start = consume().getLocation(); // 'using'
  if (cur().isNot(tok::identifier) ||
      !(peek().is(tok::equal) ||
        (peek().is(tok::l_square) && peek(2).is(tok::l_square)))) {
    --Index;
    rejectNamespaceUsing();
    return nullptr;
  }
  Token Name = consume();
  rejectTemplateParamName(Name.getText(), Name.getLocation());
  // "using Id [[deprecated]] = int32_t;"
  DeclAttributes Attributes = parseTypeAttributes("a type alias");
  if (!expect(tok::equal, "after the name of an alias"))
    return nullptr;
  if (!Local)
    checkSkimmed(Name.getLocation(), Name.getText(), /*Template=*/false);
  // What follows '=' can only be a type, so "T::Kind" needs no 'typename'
  // here, as in C++20. Writing it is allowed.
  tryConsume(tok::kw_typename);
  if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union,
                    tok::kw_enum) &&
      !dropElaborated() &&
      // "using T = struct R;"
      !(peek().is(tok::identifier) && peek(2).is(tok::semi))) {
    errorAtCur("a type is not defined inside an alias; give it its name "
               "directly: '" + cur().getText() +
               (cur().is(tok::kw_enum) ? " class " : " ") + Name.getText() +
               " {...};'");
    return nullptr;
  }
  if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union,
                    tok::kw_enum)) {
    errorAtCur("a type is named by its name alone in Kern; leave out '" +
               cur().getText() + "' in front of '" + peek().getText() + "'");
    consume();
  }
  size_t First = Index;
  TypeRepr *Target = parseType();
  if (!Target)
    return nullptr;
  // "using Callback = void(*)(int32_t);"
  if (cur().is(tok::l_paren)) {
    Target = parseFunctionTypeSuffix(Target, Target->getRange().Start);
    if (!Target)
      return nullptr;
  }
  if (cur().is(tok::l_square)) {
    errorAtCur("C arrays are not part of Kern; use 'std::array<T, N>'");
    return nullptr;
  }
  if (cur().is(tok::kw_requires)) {
    errorAtCur("a requires-clause constrains a template; a type has none");
    return nullptr;
  }
  // "template<typename T> using A = A<T>*;": the name exists only after the
  // declaration ([basic.scope.pdecl]/3), and every use would lead to
  // another one without end.
  if (InTemplate && !Local)
    for (size_t I = First; I != Index; ++I)
      if (Tokens[I].is(tok::identifier) &&
          Tokens[I].getText() == Name.getText() &&
          (I == First ||
           !Tokens[I - 1].isOneOf(tok::coloncolon, tok::kw_template))) {
        error(Tokens[I].getLocation(),
              "an alias cannot use its own name in its definition");
        RejectedWhole = true;
        return nullptr;
      }
  if (!expect(tok::semi, "after the type of an alias"))
    return nullptr;
  auto *Alias = Ctx.create<AliasDecl>(Name.getText(), Name.getLocation(),
                                      Target, rangeFrom(Start));
  setAttributes(Alias, Attributes);
  return Alias;
}

bool Parser::functionTypeFollows(unsigned Offset) const {
  const Token &Next = peek(Offset + 1);
  if (Next.isOneOf(tok::r_paren, tok::ellipsis, tok::kw_const,
                   tok::kw_typename))
    return true;
  if (Next.is(tok::star))
    return peek(Offset + 2).isOneOf(tok::r_paren, tok::kw_const, tok::star,
                                    tok::amp, tok::ampamp);
  unsigned Length = typeNameLength(Offset + 1);
  if (Length == 0)
    return false;
  // "int32_t(Color::Red)", "int32_t(Made<4>::Kind::X)": a conversion of a
  // name of an enum or of a static member. The type ends before "::" and
  // a name that is not a type the parser knows of, which parseType would
  // not take either.
  const Token &After = peek(Offset + 1 + Length);
  return !(After.is(tok::coloncolon) &&
           peek(Offset + 2 + Length).is(tok::identifier));
}

TypeRepr *Parser::parseTypeId(bool NeedsTypename) {
  TypeRepr *Type = parseType(NeedsTypename);
  // "int32_t(*)(int32_t)", without a name.
  unsigned I = 2;
  if (!Type || cur().isNot(tok::l_paren) || peek().isNot(tok::star))
    return Type;
  while (peek(I).isOneOf(tok::star, tok::kw_const, tok::amp, tok::ampamp))
    ++I;
  if (peek(I).is(tok::r_paren) && peek(I + 1).is(tok::l_paren))
    return parseFunctionTypeSuffix(Type, Type->getRange().Start);
  return Type;
}

bool Parser::isFunctionPointer(const TypeRepr *T) {
  while (true) {
    if (const auto *R = llvm::dyn_cast<ReferenceTypeRepr>(T))
      T = R->getReferent();
    else if (const auto *P = llvm::dyn_cast<PointerTypeRepr>(T))
      T = P->getPointee();
    else
      return llvm::isa<FunctionTypeRepr>(T);
  }
}

void Parser::dropNoexcept() {
  // The lexer has said that Kern has no 'noexcept'.
  // Nor "throw()", nor 'volatile', in "int32_t f() volatile {".
  while (cur().is(tok::identifier) &&
         (cur().getText() == "noexcept" || cur().getText() == "volatile" ||
          (cur().getText() == "throw" && peek().is(tok::l_paren)))) {
    consume();
    if (cur().is(tok::l_paren))
      skipBalanced();
  }
}

unsigned Parser::declaratorName(unsigned Offset) const {
  if (peek(Offset).isNot(tok::l_paren))
    return 0;
  unsigned I = Offset + 1;
  while (peek(I).isOneOf(tok::star, tok::amp, tok::ampamp, tok::kw_const))
    ++I;
  return peek(I).is(tok::identifier) && peek(I + 1).is(tok::r_paren) ? I : 0;
}

bool Parser::rejectArrayAfterType() {
  if (cur().isNot(tok::l_square))
    return false;
  errorAtCur(peek().is(tok::l_square)
                 ? "attributes go in front of the declaration"
                 : "C arrays are not part of Kern; use 'std::array<T, N>'");
  while (cur().is(tok::l_square))
    skipBalanced();
  return true;
}

Token Parser::rejectDeclarator() {
  // "Box(T) -> Box<T>;"
  unsigned End = 0, Depth = 0;
  do {
    if (peek(End).is(tok::l_paren))
      ++Depth;
    else if (peek(End).is(tok::r_paren))
      --Depth;
    ++End;
  } while (Depth != 0 && peek(End).isNot(tok::eof));
  if (peek(End).is(tok::arrow)) {
    errorAtCur("Kern has no deduction guides (spec §8.8): template arguments "
               "that the constructors do not give are written, 'Box<int32_t>'; "
               "or write a function that makes the object");
    return cur();
  }
  unsigned NameAt = declaratorName(0);
  if (NameAt == 0) {
    errorAtCur("Kern has no declarators written around a name; give the "
               "function pointer type a name of its own: 'using Fn = "
               "R(*)(Args...);', then 'Fn p'; a function that returns one is "
               "'auto f(...) -> R(*)(Args...)'");
    return cur();
  }
  Token Name = peek(NameAt);
  std::string N = Name.getText().str();
  if (peek(NameAt + 2).is(tok::l_paren))
    errorAtCur("Kern has no declarators written around a name; give the "
               "function pointer type a name of its own: 'using Fn = "
               "R(*)(Args...);', then 'Fn " + N + "'");
  else if (peek(NameAt + 2).is(tok::l_square))
    errorAtCur("C arrays are not part of Kern, nor pointers and references to "
               "them; use 'std::array<T, N>', as in 'std::array<T, N>& " + N +
               "'");
  else
    errorAtCur("Kern has no parentheses around the name in a declaration; "
               "write '" + N + "' without them");
  for (unsigned I = 0; I != NameAt + 2; ++I)
    consume();
  while (cur().isOneOf(tok::l_paren, tok::l_square))
    skipBalanced();
  return Name;
}

// function-type:
//   return-type '(' params? ')'
//   return-type '(' '*' 'const'? ')' '(' params? ')'
// params:
//   param (',' param)* (',' '...')?
//   '...'
// param:
//   type identifier? '...'?
TypeRepr *Parser::parseFunctionTypeSuffix(TypeRepr *Return,
                                          llvm::SMLoc Start) {
  consume(); // '('
  bool IsPointer = false, ConstPointer = false;
  llvm::SmallVector<std::pair<tok::TokenKind, bool>, 2> Outer;
  if (cur().is(tok::star)) {
    consume();
    IsPointer = true;
    ConstPointer = tryConsume(tok::kw_const);
    // "R(**)(A)", "R(*&)(A)": a pointer or a reference to one.
    while (cur().isOneOf(tok::star, tok::amp, tok::ampamp)) {
      if (!Outer.empty() && Outer.back().first != tok::star) {
        errorAtCur("'" + cur().getText() + "' cannot follow a reference in a "
                   "type");
        return nullptr;
      }
      tok::TokenKind Kind = consume().getKind();
      Outer.push_back({Kind, Kind == tok::star && tryConsume(tok::kw_const)});
    }
    if (!expect(tok::r_paren, "after '(*' of a function pointer type") ||
        !expect(tok::l_paren, "and the parameter types after '(*)'"))
      return nullptr;
  }
  llvm::SmallVector<TypeRepr *, 4> Params;
  llvm::SmallVector<llvm::StringRef, 4> Names;
  bool AfterPack = false;
  bool IsVariadic = false;
  if (cur().isNot(tok::r_paren)) {
    do {
      if (tryConsume(tok::ellipsis)) {
        IsVariadic = true;
        break;
      }
      llvm::SMLoc ParamStart = cur().getLocation();
      size_t Mark = PackUses.size();
      TypeRepr *Param = parseTypeId();
      if (!Param)
        return nullptr;
      llvm::StringRef Name;
      if (cur().is(tok::identifier))
        Name = consume().getText();
      if (cur().is(tok::equal)) {
        errorAtCur("a function type has no default arguments; they belong "
                   "to the declaration of a function");
        return nullptr;
      }
      // "R(Args...)": a parameter for each element of the pack.
      if (cur().is(tok::ellipsis)) {
        llvm::SMLoc Ellipsis = consume().getLocation();
        llvm::ArrayRef<llvm::StringRef> Packs = takePackUses(Mark);
        if (!checkNamesPack(Packs, Ellipsis, /*MembersToo=*/false))
          return nullptr;
        Param = Ctx.create<PackExpansionTypeRepr>(Param, Packs,
                                                  rangeFrom(ParamStart));
        AfterPack = true;
      }
      Params.push_back(Param);
      if (!AfterPack)
        Names.push_back(Name);
    } while (tryConsume(tok::comma));
  }
  if (!expect(tok::r_paren, "to close the parameter types"))
    return nullptr;
  dropNoexcept();
  if (cur().isOneOf(tok::kw_const, tok::amp, tok::ampamp)) {
    errorAtCur("a function type with '" + cur().getText() + "' is the type "
               "of a member function, for pointers to members, which Kern "
               "does not have");
    return nullptr;
  }
  TypeRepr *Result = Ctx.create<FunctionTypeRepr>(
      Return, Ctx.copyArray<TypeRepr *>(Params),
      Ctx.copyArray<llvm::StringRef>(Names), IsVariadic, rangeFrom(Start));
  if (IsPointer)
    Result = Ctx.create<PointerTypeRepr>(Result, ConstPointer,
                                         rangeFrom(Start));
  for (auto [Kind, IsConst] : Outer) {
    if (Kind == tok::star)
      Result = Ctx.create<PointerTypeRepr>(Result, IsConst, rangeFrom(Start));
    else
      Result = Ctx.create<ReferenceTypeRepr>(
          Result, /*IsRValue=*/Kind == tok::ampamp, rangeFrom(Start));
  }
  return Result;
}

// enum-decl:
//   'enum' 'class' identifier (':' type)? '{' enumerators? '}' ';'
// enumerators:
//   enumerator (',' enumerator)* ','?
// enumerator:
//   identifier ('=' expression)?
Decl *Parser::parseEnum(bool Local) {
  llvm::SMLoc Start = consume().getLocation(); // 'enum'
  if (cur().is(tok::kw_struct)) {
    errorAtCur("write 'enum class'; 'enum struct' means the same in C++ and "
               "Kern keeps one spelling");
    return nullptr;
  }
  if (!tryConsume(tok::kw_class)) {
    // The names of a plain enum land in the scope around it and its
    // values turn into integers unasked (spec §4.6).
    errorAtCur("Kern only has 'enum class'");
    return nullptr;
  }
  DeclAttributes Attributes = parseTypeAttributes();
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected the name of the enum");
    return nullptr;
  }
  Token Name = consume();
  if (cur().is(tok::coloncolon)) {
    error(Name.getLocation(), "an enum of a class is defined inside the class");
    return nullptr;
  }
  rejectTemplateParamName(Name.getText(), Name.getLocation());
  if (!Local)
    checkSkimmed(Name.getLocation(), Name.getText(), /*Template=*/false);
  TypeRepr *Underlying = nullptr;
  if (tryConsume(tok::colon)) {
    Underlying = parseType();
    if (!Underlying)
      return nullptr;
  }
  if (cur().is(tok::semi)) {
    errorAtCur(std::string("an enum is declared together with its names") +
               (Local ? ""
                      : "; nothing at namespace scope or in a class has "
                        "to be declared before it is used"));
    return nullptr;
  }
  if (!expect(tok::l_brace, "to open the list of names"))
    return nullptr;

  llvm::SmallVector<EnumeratorDecl *, 8> Enumerators;
  while (cur().isNot(tok::r_brace) && cur().isNot(tok::eof)) {
    if (cur().isNot(tok::identifier)) {
      errorAtCur("expected a name of the enum");
      return nullptr;
    }
    Token E = consume();
    // "Red [[deprecated]] = 1"
    DeclAttributes OfName = parseTypeAttributes("a name of an enum");
    Expr *Init = nullptr;
    if (tryConsume(tok::equal)) {
      Init = parseExpression();
      if (!Init)
        return nullptr;
    }
    Enumerators.push_back(Ctx.create<EnumeratorDecl>(
        E.getText(), E.getLocation(), Init,
        llvm::SMRange(E.getLocation(), PrevEnd)));
    setAttributes(Enumerators.back(), OfName);
    if (tryConsume(tok::comma))
      continue;
    if (cur().isNot(tok::identifier))
      break;
    errorAtCur("expected ',' between two names of an enum");
  }
  if (!expect(tok::r_brace, "to close the enum"))
    return nullptr;
  if (cur().isOneOf(tok::identifier, tok::star, tok::amp)) {
    errorAtCur("an enum definition declares nothing else; end it with ';' and "
               "write its name, '" + Name.getText() + "', where it is used");
    skipToStmtEnd();
    if (cur().is(tok::semi))
      consume();
    else if (cur().is(tok::l_brace))
      skipBalanced();
  } else {
    expect(tok::semi, "after an enum");
  }
  auto *Enum = Ctx.create<EnumDecl>(
      Name.getText(), Name.getLocation(), Underlying,
      Ctx.copyArray<EnumeratorDecl *>(Enumerators), rangeFrom(Start));
  setAttributes(Enum, Attributes);
  return Enum;
}

// concept-decl:
//   'concept' identifier '=' constraint ';'      (after the parameters)
Decl *Parser::parseConcept(llvm::SMLoc Start,
                           llvm::ArrayRef<TemplateParam> Params) {
  consume(); // 'concept'
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected the name of the concept");
    return nullptr;
  }
  Token Name = consume();
  if (!expect(tok::equal, "after the name of the concept: a concept is "
                          "defined as 'concept Name = condition;'"))
    return nullptr;
  size_t First = Index;
  Expr *Constraint = parseBinary(1); // up to '||'
  if (!Constraint || !expect(tok::semi, "after the definition of a concept"))
    return nullptr;
  // The concept's name is in scope only after its definition
  // ([basic.scope.pdecl]/13): a concept cannot use itself. Without this
  // the mistake would surface only where the concept is checked, as a
  // recursion that never ends.
  for (size_t I = First; I + 1 < Index; ++I)
    if (Tokens[I].is(tok::identifier) &&
        Tokens[I].getText() == Name.getText() &&
        (I == First ||
         !Tokens[I - 1].isOneOf(tok::coloncolon, tok::period, tok::arrow))) {
      error(Tokens[I].getLocation(),
            "a concept cannot use its own name in its definition; the name "
            "only exists after the ';'");
      // Its uses are then checked against "true", without an error each.
      Constraint = Ctx.create<BoolLiteral>(true, Constraint->getRange());
      break;
    }
  return Ctx.create<ConceptDecl>(Name.getText(), Name.getLocation(),
                                 Ctx.copyArray<TemplateParam>(Params),
                                 Constraint, rangeFrom(Start));
}

Decl *Parser::parseDeclAfterExport() {
  if (cur().is(tok::kw_template))
    return parseTemplateDecl();

  llvm::SMLoc Start = cur().getLocation();
  DeclAttributes Attributes = parseAttributes();
  rejectAttributesOfType(Attributes);
  Decl *D = parseDeclAfterAttributes(Start);
  applyAttributes(D, Attributes);
  return D;
}

Decl *Parser::parseDeclAfterAttributes(llvm::SMLoc Start) {
  orderSpecifiers();
  if (cur().isNot(tok::kw_extern))
    rejectMemberSpecifiers("a declaration outside of a class");
  if (cur().is(tok::kw_friend)) {
    errorAtCur("'friend' is written inside the class that gives access");
    consume();
  }
  dropSpecifierOnType();
  dropElaborated();

  if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union))
    return parseRecordDecl();
  if (cur().is(tok::kw_using))
    return parseAlias();
  if (cur().is(tok::kw_enum))
    return parseEnum();

  bool IsExternC = false;
  if (tryConsume(tok::kw_extern)) {
    // "extern template struct Box<int32_t>;"
    if (cur().is(tok::kw_template)) {
      rejectExplicitInstantiation(Start);
      return nullptr;
    }
    if (cur().isNot(tok::string_literal) || cur().getText() != "\"C\"") {
      errorAtCur("expected \"C\" after 'extern'; only extern \"C\" is supported");
      return nullptr;
    }
    consume();
    if (cur().is(tok::kw_template)) {
      errorAtCur("an extern \"C\" function cannot be a template");
      return nullptr;
    }
    if (cur().is(tok::l_brace)) {
      errorAtCur("extern \"C\" blocks are not supported; write extern \"C\" in "
                 "front of each declaration");
      return nullptr;
    }
    IsExternC = true;
  }

  if (cur().is(tok::kw_static)) {
    errorAtCur("'static' is not allowed at namespace scope; a declaration is "
               "private to its module unless it is exported");
    // The declaration is kept, as if it were written without the word.
    consume();
    if (cur().is(tok::kw_union))
      return parseRecordDecl();
  }

  // "constinit int32_t count = 0;": a variable whose first value is known
  // when the program is compiled (spec §3.3).
  llvm::SMLoc ConstinitLoc = cur().getLocation();
  bool IsConstinit = tryConsume(tok::kw_constinit);
  if (IsConstinit && cur().is(tok::kw_constexpr)) {
    errorAtCur("a declaration is 'constexpr', a constant, or 'constinit', a "
               "variable, not both");
    return nullptr;
  }
  bool IsConstexpr = tryConsume(tok::kw_constexpr) || tryConsumeConsteval();
  if (IsConstexpr && !PendingConsteval && cur().is(tok::kw_consteval)) {
    errorAtCur("a consteval function is constexpr too: write one of "
               "'consteval' and 'constexpr'");
    tryConsumeConsteval();
  }

  // "C::C(...) { }" and "C::~C() { }": a constructor or destructor defined
  // outside its class. There is no return type in front, so the class name
  // followed by '::' is what gives it away.
  // "Outer::Inner::Inner(...)": the class can be declared inside another.
  std::string CtorPath = cur().getText().str();
  unsigned CtorLength = 1;
  while (peek(CtorLength).is(tok::coloncolon) &&
         peek(CtorLength + 1).is(tok::identifier) &&
         isMemberTypeName("", CtorPath, peek(CtorLength + 1).getText()) &&
         peek(CtorLength + 2).is(tok::coloncolon)) {
    CtorPath += "::" + peek(CtorLength + 1).getText().str();
    CtorLength += 2;
  }
  // "T::type f()", "T::type* f()": a return type, also when the parser has not
  // seen what T is.
  bool IsReturnType =
      peek(CtorLength + 1).is(tok::identifier) &&
      (isMemberTypeName("", CtorPath, peek(CtorLength + 1).getText()) ||
       peek(CtorLength + 2)
           .isOneOf(tok::identifier, tok::coloncolon, tok::star, tok::amp,
                    tok::ampamp, tok::less, tok::kw_const, tok::kw_operator));
  if (isTypeName(cur()) && peek(CtorLength).is(tok::coloncolon) &&
      !IsReturnType) {
    llvm::SMLoc QualifierLoc = cur().getLocation();
    for (unsigned I = 1; I != CtorLength; ++I)
      consume();
    Token Qualifier = consume(); // the class itself
    consume(); // '::'
    llvm::StringRef Path = Ctx.copyString(CtorPath);
    ClassScope InClass(*this, Path);
    // "C::operator T() const { }": so is this one.
    if (cur().is(tok::kw_operator) && !IsExternC && !IsConstinit) {
      PendingConstexpr = IsConstexpr;
      FunctionDecl *F = parseConversionOperator(Start, /*OutOfClass=*/true);
      if (F)
        F->setQualifier(Path, QualifierLoc);
      return F;
    }
    bool IsDestructor = tryConsume(tok::tilde);
    if (cur().isNot(tok::identifier) || cur().getText() != Qualifier.getText() ||
        peek().isNot(tok::l_paren)) {
      if (IsDestructor)
        errorAtCur("expected '" + Qualifier.getText() + "' after '~'");
      else if (cur().is(tok::identifier) && peek().is(tok::identifier))
        // "Token::Missing f()": meant as a return type.
        errorAtCur("'" + Path + "::" + cur().getText() +
                   "' is not known to be a type here; if '" + cur().getText() +
                   "' is a type declared inside what '" + Path +
                   "' stands for, write 'typename " + Path +
                   "::" + cur().getText() + "'");
      else
        errorAtCur("a member function defined outside its class needs its "
                   "return type in front: 'T " + Path +
                   "::name(...)'");
      return nullptr;
    }
    if (IsExternC || IsConstinit) {
      error(Start, llvm::Twine("a ") +
                       (IsDestructor ? "destructor" : "constructor") +
                       " cannot be " +
                       (IsExternC ? "extern \"C\"" : "'constinit'"));
      return nullptr;
    }
    PendingConstexpr = IsConstexpr;
    FunctionDecl *F = parseConstructorOrDestructor(Start, consume(), IsDestructor,
                                                   /*OutOfClass=*/true);
    if (F)
      F->setQualifier(Path, QualifierLoc);
    return F;
  }

  TypeRepr *Type = parseType();
  if (!Type)
    return nullptr;

  if (cur().is(tok::l_paren)) {
    rejectDeclarator();
    return nullptr;
  }
  if (rejectBinding("a structured binding declares names in a function; at "
                    "namespace scope, declare the object, as in 'constexpr "
                    "auto p = ...;'"))
    return nullptr;
  rejectArrayAfterType();
  // "T operator+(...)": an operator function is a function whose name is
  // the keyword followed by the operator.
  Token Name = cur();
  llvm::StringRef OperatorName;
  if (cur().is(tok::kw_operator)) {
    OperatorName = parseOperatorName();
    if (OperatorName.empty())
      return nullptr;
  } else if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a name after the type");
    return nullptr;
  } else {
    consume();
  }
  // "template<> constexpr bool Box<int32_t> = true;"
  if (InVariableSpecialization && cur().is(tok::less) &&
      isTemplateName("", Name.getText()) && isTypeName(Name)) {
    // "template<> int32_t Box<int32_t>::get() { }"
    if (peek(templateArgsLength(0)).is(tok::coloncolon))
      error(Name.getLocation(),
            "a member of a class template is not specialized on its own; "
            "specialize '" +
                Name.getText() +
                "' as a whole, or put what "
                "differs into a class template of its own");
    else
      error(Name.getLocation(), "'" + Name.getText() +
                                    "' is a class template; it is specialized "
                                    "with a class, not a variable");
    return nullptr;
  }
  // "template<typename T> T Box<T>::get() { }"
  if (cur().is(tok::less) && isTemplateName("", Name.getText()) &&
      isTypeName(Name)) {
    error(Start, "a member function that is a template, or that belongs to "
                 "one, is defined inside its class");
    if (unsigned Args = templateArgsLength(0);
        peek(Args).is(tok::coloncolon) && peek(Args + 1).is(tok::identifier))
      Ctx.addRejectedDefinition(Name.getText(), peek(Args + 1).getText());
    return nullptr;
  }

  // "template<typename T> constexpr bool x_v<T*> = true;" and
  // "template<> constexpr range_format std::format_kind<Grid> = ...;": a
  // specialization of a variable template, maybe of another module's.
  llvm::StringRef VarQualifier;
  llvm::SmallVector<TypeRepr *, 2> VarSpecArgs;
  bool IsVarSpecialization = false;
  if ((InTemplate || InVariableSpecialization) && OperatorName.empty()) {
    unsigned Length = 0;
    std::string Path;
    if (cur().is(tok::coloncolon)) {
      Path = expandAlias(Name.getText()).str();
      while (peek(Length).is(tok::coloncolon) &&
             peek(Length + 1).is(tok::identifier)) {
        if (peek(Length + 2).is(tok::coloncolon))
          Path += "::" + peek(Length + 1).getText().str();
        Length += 2;
      }
    }
    Token Last = Length ? peek(Length - 1) : Name;
    llvm::StringRef Qual = Length ? llvm::StringRef(Path) : llvm::StringRef();
    if (peek(Length).is(tok::less) && isTemplateName(Qual, Last.getText()) &&
        !isTypeName(Last)) {
      VarQualifier = Ctx.copyString(Qual);
      for (unsigned I = 0; I != Length; ++I)
        consume();
      Name = Last;
      if (!parseTemplateArgs(VarSpecArgs))
        return nullptr;
      if (InTemplate && cur().is(tok::l_paren)) {
        error(Name.getLocation(),
              "only a class template or a variable template can be "
              "specialized (spec §8.3); for a function, write an overload");
        return nullptr;
      }
      IsVarSpecialization = true;
    } else if (InVariableSpecialization && peek(Length).is(tok::less)) {
      error(Last.getLocation(),
            "'" + (Length ? Path + "::" : std::string()) + Last.getText() +
                "' is not a variable template, so there is nothing to "
                "specialize");
      return nullptr;
    } else if (InVariableSpecialization) {
      errorAtCur("expected the template arguments this specialization is for "
                 "after '" + Name.getText() + "'");
      return nullptr;
    }
  }

  // "T C::f(...) { }" defines, outside the class, a member function that
  // was declared inside it.
  Token Qualifier;
  // "Outer::Inner": the class, which can be declared inside another one.
  llvm::StringRef QualifierPath;
  bool IsQualified = OperatorName.empty() && cur().is(tok::coloncolon);
  if (IsQualified) {
    Qualifier = Name;
    std::string Path = Name.getText().str();
    consume();
    while (cur().is(tok::identifier) && peek().is(tok::coloncolon)) {
      Path += "::" + cur().getText().str();
      consume();
      consume();
    }
    QualifierPath = Ctx.copyString(Path);
    Name = cur();
    if (cur().is(tok::kw_operator)) {
      OperatorName = parseOperatorName();
      if (OperatorName.empty())
        return nullptr;
    } else if (cur().isNot(tok::identifier)) {
      errorAtCur("expected a member name after '::'");
      return nullptr;
    } else {
      consume();
    }
    if (cur().isOneOf(tok::equal, tok::l_brace, tok::semi)) {
      errorAtCur("a static data member is defined where its class declares "
                 "it, as in 'static constinit int32_t n = 0;'; only member "
                 "functions can be defined outside their class");
      return nullptr;
    }
    if (cur().isNot(tok::l_paren)) {
      errorAtCur("only member functions can be defined outside their class");
      return nullptr;
    }
    if (IsExternC) {
      error(Start, "a member function cannot be extern \"C\"");
      return nullptr;
    }
  }

  if (cur().is(tok::l_paren)) {
    if (IsConstinit) {
      error(ConstinitLoc, "'constinit' is for variables; a function cannot "
                          "be 'constinit'");
      return nullptr;
    }
    if (IsExternC && !OperatorName.empty()) {
      error(Start, "an operator function cannot be extern \"C\"");
      return nullptr;
    }
    // In a member function defined outside its class, the parameters
    // and the body can name what is declared inside the class.
    std::optional<ClassScope> InClass;
    if (IsQualified)
      InClass.emplace(*this, QualifierPath);
    PendingConstexpr = IsConstexpr;
    FunctionDecl *F = parseFunctionAfterName(Start, Type, Name, IsExternC,
                                             /*IsMember=*/IsQualified,
                                             OperatorName,
                                             /*OutOfClass=*/IsQualified);
    InClass.reset();
    if (F && IsQualified)
      F->setQualifier(QualifierPath, Qualifier.getLocation());

    // "void show(const Printable auto& v)" is a template whose parameters
    // have no names. After "template<...>" they join the ones written
    // there (parseTemplateDecl).
    if (!F || InTemplate || InventedParams.empty()) {
      if (!InTemplate)
        InventedParams.clear();
      return F;
    }
    llvm::SmallVector<TemplateParam, 2> Params;
    Expr *Requires = nullptr;
    for (const InventedParam &P : InventedParams) {
      Params.push_back({P.Name, nullptr, P.IsPack});
      Requires = makeConjunction(Requires, P.Constraint);
    }
    InventedParams.clear();
    Expr *Trailing = F->getRequiresClause();
    Requires = makeConjunction(Requires, Trailing);
    F->setRequiresClause(nullptr);
    auto *T = Ctx.create<TemplateDecl>(F->getName(), F->getNameLoc(),
                                       Ctx.copyArray<TemplateParam>(Params), F,
                                       rangeFrom(Start));
    T->setRequiresClause(Requires);
    if (Trailing)
      T->setClauseNamesParams();
    return T;
  }

  if (!OperatorName.empty()) {
    errorAtCur("expected '(' after the operator name");
    return nullptr;
  }
  if (IsExternC) {
    error(Start, "extern \"C\" can only be applied to a function");
    return nullptr;
  }
  rejectConstevalVariable();
  VarDecl *V = parseVarDeclAfterName(Start, IsConstexpr, Type, Name,
                                     /*InForInit=*/false);
  if (V) {
    V->setGlobal();
    if (IsConstinit)
      V->setConstinit();
  }
  if (V && (InTemplate || IsVarSpecialization))
    return wrapVariableTemplate(V, VarQualifier, VarSpecArgs,
                                IsVarSpecialization);
  return V;
}

RecordDecl *Parser::wrapVariableTemplate(VarDecl *V, llvm::StringRef Qualifier,
                                         llvm::ArrayRef<TypeRepr *> SpecArgs,
                                         bool IsSpecialization) {
  auto *R = Ctx.create<RecordDecl>(
      V->getName(), V->getNameLoc(), TagKind::Struct,
      llvm::ArrayRef<FieldDecl *>(), llvm::ArrayRef<FunctionDecl *>(),
      llvm::ArrayRef<FunctionDecl *>(), nullptr, V->getRange());
  R->setVariableTemplate();
  R->setStaticVars(Ctx.copyArray<VarDecl *>({V}));
  V->setParentClass(R);
  // Said once here rather than for each variable made from it.
  if (!V->isInvalid() && !V->isConstexpr() && !V->isConstinit()) {
    error(V->getNameLoc(),
          "a variable at namespace scope has its value worked out when the "
          "program is compiled, so that no code runs before 'main': write "
          "'constinit' for a variable, 'constexpr' for a constant");
    V->setInvalid();
  }
  if (V->isInvalid())
    R->setInvalid();
  if (IsSpecialization)
    R->setSpecialization(Qualifier, Ctx.copyArray<TypeRepr *>(SpecArgs));
  return R;
}

// record-decl:
//   ('struct' | 'class' | 'union') name '{' member* '}' ';'
// member:
//   ('public' | 'protected' | 'private') ':'
//   field
//   type name function-rest
RecordDecl *Parser::parseRecordDecl(bool IsSpecialization) {
  // A member the parser could not read is left out: the class is not
  // what was written, and cannot be laid out or made while compiling.
  unsigned ErrorsBefore = Diags.getNumErrors();
  llvm::SMLoc Start = cur().getLocation();
  tok::TokenKind Keyword = consume().getKind();
  TagKind Tag = Keyword == tok::kw_class   ? TagKind::Class
                : Keyword == tok::kw_union ? TagKind::Union
                                           : TagKind::Struct;
  const char *TagName = Tag == TagKind::Class   ? "class"
                        : Tag == TagKind::Union ? "union"
                                                : "struct";
  DeclAttributes Attributes = parseTypeAttributes();

  // "struct std::hash<Point>": the template may be another module's.
  // Also for a partial specialization: "template<typename T> struct
  // std::hash<Box<T>>".
  llvm::StringRef Qualifier;
  QualifiedName Q;
  if ((IsSpecialization ||
       (InTemplate && peekQualifiedName(Q) && peek(Q.NumTokens).is(tok::less))) &&
      peekQualifiedName(Q)) {
    Qualifier = Ctx.copyString(Q.Qualifier);
    for (unsigned I = 1; I != Q.NumTokens; ++I)
      consume();
  }

  if (Tag == TagKind::Union && cur().is(tok::l_brace)) {
    errorAtCur("a union at the top of a file needs a name; one without a "
               "name is written in a class or a function, where its members "
               "become names of the scope around it");
    return nullptr;
  }
  if (cur().isNot(tok::identifier)) {
    errorAtCur(llvm::Twine("expected a name after '") + TagName + "'");
    return nullptr;
  }
  Token Name = consume();
  if (Qualifier.empty())
    checkSkimmed(Name.getLocation(), Name.getText(), /*Template=*/false);

  llvm::SmallVector<TypeRepr *, 2> SpecArgs;
  // "template<typename R, typename... Args> class function<R(Args...)>":
  // a partial specialization.
  if (InTemplate && !IsSpecialization && cur().is(tok::less))
    IsSpecialization = true;
  if (IsSpecialization) {
    if (cur().isNot(tok::less)) {
      errorAtCur("expected '<' after '" + Name.getText() +
                 "': the template arguments this specialization is for");
      return nullptr;
    }
    if (!parseTemplateArgs(SpecArgs))
      return nullptr;
  }

  // "struct Circle final : Shape": no class derives from it.
  bool IsFinalClass = false;
  while (cur().is(tok::identifier) && cur().getText() == "final" &&
         (peek().isOneOf(tok::colon, tok::l_brace) ||
          peek().getText() == "final")) {
    if (IsFinalClass)
      errorAtCur("'final' is written twice");
    consume();
    IsFinalClass = true;
  }
  // "struct A::B { ... };"
  if (Qualifier.empty() && cur().is(tok::coloncolon)) {
    errorAtCur("a class that is a member of '" + Name.getText() +
               "' is defined inside it");
    return nullptr;
  }

  if (InTemplate && IsSpecialization && cur().is(tok::semi)) {
    errorAtCur("a partial specialization needs a definition: a class "
               "made from it is made from the members written here");
    return nullptr;
  }
  // "template<typename T> struct hash;": a template without a definition.
  // Each use needs a specialization.
  if (InTemplate && cur().is(tok::semi)) {
    consume();
    auto *R = Ctx.create<RecordDecl>(
        Name.getText(), Name.getLocation(), Tag,
        llvm::ArrayRef<FieldDecl *>(), llvm::ArrayRef<FunctionDecl *>(),
        llvm::ArrayRef<FunctionDecl *>(), nullptr, rangeFrom(Start));
    R->setDeclarationOnly();
    return R;
  }
  if (cur().is(tok::semi)) {
    errorAtCur("'" + Name.getText() +
               "' does not need a forward declaration; a type can be used "
               "before its definition");
    return nullptr;
  }
  // "struct Circle : Shape, Printable": public bases; those after the
  // first have no data members (spec §5.7), which semantic analysis
  // checks once their classes are known.
  llvm::SmallVector<FieldDecl *, 2> Bases;
  if (cur().is(tok::colon)) {
    llvm::SMLoc BaseStart = consume().getLocation();
    if (Tag == TagKind::Union) {
      error(BaseStart, "a union cannot have a base class");
      return nullptr;
    }
    do {
      // After the error the base goes on as public, so that the class
      // and its uses are checked without more errors.
      bool Public = false;
      auto rejectNonPublic = [&] {
        if (!cur().isOneOf(tok::kw_private, tok::kw_protected))
          return;
        errorAtCur("only public inheritance exists in Kern; write 'public'");
        consume();
        Public = true;
      };
      rejectNonPublic();
      // "virtual public B" or "public virtual B" (spec §5.7).
      bool Virtual = tryConsume(tok::kw_virtual);
      Public = tryConsume(tok::kw_public) || Public;
      if (!Virtual)
        Virtual = tryConsume(tok::kw_virtual);
      rejectNonPublic();
      llvm::SMLoc TypeLoc = cur().getLocation();
      size_t PackMark = PackUses.size();
      TypeRepr *BaseType = parseType();
      if (!BaseType)
        return nullptr;
      // "struct overloaded : Ts...": a base for each element of the pack.
      llvm::ArrayRef<llvm::StringRef> BasePacks;
      if (cur().is(tok::ellipsis)) {
        llvm::SMLoc Ellipsis = consume().getLocation();
        BasePacks = takePackUses(PackMark);
        if (BasePacks.empty()) {
          error(Ellipsis, "'...' expands a pack, and this base names none");
          return nullptr;
        }
      } else {
        PackUses.resize(PackMark);
      }
      // C++ makes "class D : B" private inheritance, which Kern does not
      // have; taking it as public would change what the code means.
      if (!Public && Tag == TagKind::Class) {
        error(TypeLoc, "in a 'class' the base is private unless it says "
                       "otherwise, and Kern has only public inheritance; "
                       "write 'public' in front of it");
      }
      auto *Base = Ctx.create<FieldDecl>(BaseType, "", TypeLoc,
                                         AccessSpecifier::Public, nullptr,
                                         Bases.size(), rangeFrom(TypeLoc));
      Base->setBase();
      Base->setPack(BasePacks);
      if (Virtual)
        Base->setVirtualBase();
      // An empty base takes no room, as in C++.
      Base->setNoUniqueAddress();
      Bases.push_back(Base);
    } while (tryConsume(tok::comma));
  }
  if (!expect(tok::l_brace, "to begin the definition of '" + Name.getText() +
                                "'"))
    return nullptr;

  // The one difference between 'struct' and 'class', as in C++. A union
  // starts out public like a struct.
  AccessSpecifier Access = Tag == TagKind::Class ? AccessSpecifier::Private
                                                 : AccessSpecifier::Public;
  std::string Path = ClassPath.empty()
                         ? Name.getText().str()
                         : ClassPath + "::" + Name.getText().str();
  ClassScope InClass(*this, Path);
  llvm::scope_exit Leave(
      [this, Before = MemberNames.size()] { MemberNames.truncate(Before); });
  noteDataMembers();

  llvm::SmallVector<EnumDecl *, 2> Enums;
  llvm::SmallVector<AliasDecl *, 2> Aliases;
  llvm::SmallVector<UsingMember *, 2> Usings;
  llvm::SmallVector<RecordDecl *, 2> Nested;
  llvm::SmallVector<TemplateDecl *, 2> NestedTemplates;
  llvm::SmallVector<VarDecl *, 2> StaticVars;
  llvm::SmallVector<StaticAssertStmt *, 1> StaticAsserts;
  llvm::SmallVector<FunctionDecl *, 2> Friends;
  llvm::SmallVector<RecordDecl::FriendType, 2> FriendTypes;
  llvm::SmallVector<RecordDecl::FriendTemplateName, 1> FriendTemplates;
  llvm::SmallVector<RecordDecl::FriendMember, 1> FriendMembers;
  llvm::SmallVector<TemplateDecl *, 2> FriendFunctionTemplates;
  llvm::SmallVector<FieldDecl *, 8> Fields;
  Fields.append(Bases.begin(), Bases.end());
  llvm::SmallVector<FunctionDecl *, 8> Methods;
  llvm::SmallVector<TemplateDecl *, 2> MemberTemplates, CtorTemplates;
  llvm::SmallVector<FunctionDecl *, 4> Constructors;
  FunctionDecl *Destructor = nullptr;
  while (cur().isNot(tok::r_brace) && cur().isNot(tok::eof)) {
    if (cur().isOneOf(tok::kw_public, tok::kw_protected, tok::kw_private)) {
      tok::TokenKind Kind = consume().getKind();
      Access = Kind == tok::kw_public      ? AccessSpecifier::Public
               : Kind == tok::kw_protected ? AccessSpecifier::Protected
                                           : AccessSpecifier::Private;
      expect(tok::colon, "after the access specifier");
      continue;
    }
    if (tryConsume(tok::semi))
      continue;
    if (cur().is(tok::kw_static_assert)) {
      if (auto *A = llvm::cast_or_null<StaticAssertStmt>(parseStaticAssert()))
        StaticAsserts.push_back(A);
      else
        skipToStmtEnd();
      continue;
    }
    if (cur().is(tok::kw_namespace) ||
        (cur().is(tok::kw_using) && peek().is(tok::kw_namespace))) {
      errorAtCur(cur().is(tok::kw_using)
                     ? "'using namespace' is written inside a function, not "
                       "in a class"
                     : "a short name for a module is written at the top of "
                       "the file or inside a function, not in a class");
      skipToStmtEnd();
      continue;
    }
    if (cur().is(tok::kw_using)) {
      if (peek().is(tok::kw_enum)) {
        errorAtCur("'using enum' is written inside a function; inside a "
                   "class it would make the names of the enum members of "
                   "the class");
        skipToStmtEnd();
        continue;
      }
      // "using Shape::area;": the base's member functions of that name.
      // Behind the name of an alias there can be attributes.
      if (!(peek().is(tok::identifier) &&
            (peek(2).is(tok::equal) || peek(2).is(tok::l_square)))) {
        if (UsingMember *U = parseMemberUsing(Access))
          Usings.push_back(U);
        else
          skipToStmtEnd();
        continue;
      }
      // "using value_type = T;": a member type.
      if (auto *A = llvm::cast_or_null<AliasDecl>(parseAlias())) {
        A->setAccess(Access);
        Aliases.push_back(A);
      } else {
        skipToStmtEnd();
      }
      continue;
    }
    if (cur().is(tok::kw_template) && isTemplateFriend()) {
      parseTemplateFriend(FriendTemplates);
      continue;
    }
    if (Tokens[afterAttributes(Tokens, Index)].is(tok::kw_friend)) {
      DeclAttributes OfFriend = parseAttributes();
      size_t Before = FriendTypes.size();
      if (Decl *D = parseFriend(Name.getText(), FriendTypes)) {
        applyAttributes(D, OfFriend);
        if (FriendOf)
          FriendMembers.push_back({FriendOf, D});
        else if (auto *T = llvm::dyn_cast<TemplateDecl>(D))
          FriendFunctionTemplates.push_back(T);
        else
          Friends.push_back(llvm::cast<FunctionDecl>(D));
      } else if (FriendTypes.size() != Before && OfFriend.Loc.isValid()) {
        error(OfFriend.Loc, "a friend class has no attributes here; they go "
                            "where the class is defined");
      }
      continue;
    }
    if (cur().is(tok::kw_template)) {
      bool ReadToEnd;
      Decl *D =
          parseMemberTemplate(Access, Fields.size(), Name.getText(), ReadToEnd);
      auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
      auto *F = T ? llvm::dyn_cast<FunctionDecl>(T->getPattern()) : nullptr;
      if (D && !T) {
        // A specialization is a class of its own.
        Nested.push_back(llvm::cast<RecordDecl>(D));
      } else if (T && !F) {
        NestedTemplates.push_back(T);
      } else if (T) {
        if (FriendOf) {
          FriendMembers.push_back({FriendOf, T});
          continue;
        }
        (F->isFriend()        ? FriendFunctionTemplates
         : F->isConstructor() ? CtorTemplates
                              : MemberTemplates)
            .push_back(T);
      } else if (!ReadToEnd)
        skipToStmtEnd();
      continue;
    }
    Decl *Member = parseMember(Access, Fields.size(), Name.getText());
    if (!Member)
      skipToStmtEnd(); // drop the broken member and keep going
    else if (auto *T = llvm::dyn_cast<TemplateDecl>(Member))
      // "void f(auto x)", "Box(auto x)"
      (llvm::cast<FunctionDecl>(T->getPattern())->isConstructor()
           ? CtorTemplates
           : MemberTemplates)
          .push_back(T);
    else if (auto *Enum = llvm::dyn_cast<EnumDecl>(Member))
      Enums.push_back(Enum);
    else if (auto *Inner = llvm::dyn_cast<RecordDecl>(Member)) {
      Nested.push_back(Inner);
      if (Inner->isAnonymous())
        Fields.push_back(createUnionMember(Inner, Access, Fields.size()));
    } else if (auto *V = llvm::dyn_cast<VarDecl>(Member))
      StaticVars.push_back(V);
    else if (auto *Field = llvm::dyn_cast<FieldDecl>(Member))
      Fields.push_back(Field);
    else if (auto *F = llvm::cast<FunctionDecl>(Member); F->isConstructor()) {
      F->setConstructorIndex(Constructors.size());
      Constructors.push_back(F);
    } else if (!F->isDestructor()) {
      Methods.push_back(F);
    } else if (Destructor) {
      error(F->getLoc(), "'" + Name.getText() + "' already has a destructor");
    } else {
      Destructor = F;
    }
  }
  if (!expect(tok::r_brace, "to close the definition of '" + Name.getText() +
                                "'"))
    return nullptr;
  // "struct S { ... } s;": C's declarator after the definition. A
  // declaration names one thing (spec §13); the class is kept.
  if (cur().is(tok::identifier) && peek().is(tok::l_paren)) {
    errorAtCur("a class cannot be defined in the return type of a function; "
               "end it with ';' and write '" + Name.getText() + " " +
               cur().getText() + "(...)' after it");
    skipToStmtEnd();
    if (cur().isOneOf(tok::semi, tok::r_brace))
      consume();
    else if (cur().is(tok::l_brace))
      skipBalanced();
  } else if (cur().isOneOf(tok::identifier, tok::star, tok::amp)) {
    errorAtCur("a class definition declares no variable; end it with ';' "
               "and declare the variable on its own: '" + Name.getText() +
               " " + (cur().is(tok::identifier) ? cur().getText() : "x") +
               "{...};'");
    skipToStmtEnd();
    if (cur().is(tok::semi))
      consume();
  } else {
    // Easy to forget, and what follows is unaffected, so the class is kept.
    expect(tok::semi, "after the class definition");
  }

  // "auto operator<=>(const P&) const = default;" brings an "operator=="
  // along, unless the class declares one of any kind
  // ([class.compare.default]/5).
  auto IsEquality = [](const auto *D) { return D->getName() == "operator=="; };
  if (llvm::none_of(Methods, IsEquality) &&
      llvm::none_of(Friends, IsEquality) &&
      llvm::none_of(MemberTemplates, IsEquality) &&
      llvm::none_of(FriendFunctionTemplates, IsEquality) &&
      llvm::none_of(FriendMembers, [&](const RecordDecl::FriendMember &F) {
        return IsEquality(F.Member);
      }))
    for (llvm::SmallVectorImpl<FunctionDecl *> *List :
         {static_cast<llvm::SmallVectorImpl<FunctionDecl *> *>(&Methods),
          static_cast<llvm::SmallVectorImpl<FunctionDecl *> *>(&Friends)})
      for (size_t I = 0, E = List->size(); I != E; ++I)
        if ((*List)[I]->isDefaultedOrder())
          List->push_back(makeImpliedEquality((*List)[I], Ctx));

  auto *R = Ctx.create<RecordDecl>(Name.getText(), Name.getLocation(), Tag,
                                   Ctx.copyArray<FieldDecl *>(Fields),
                                   Ctx.copyArray<FunctionDecl *>(Methods),
                                   Ctx.copyArray<FunctionDecl *>(Constructors),
                                   Destructor, rangeFrom(Start));
  setAttributes(R, Attributes);
  if (IsFinalClass)
    R->setFinal();
  if (Diags.getNumErrors() != ErrorsBefore)
    R->setInvalid();
  R->setEnums(Ctx.copyArray<EnumDecl *>(Enums));
  for (EnumDecl *E : Enums)
    E->setParentClass(R);
  R->setAliases(Ctx.copyArray<AliasDecl *>(Aliases));
  R->setUsings(Ctx.copyArray<UsingMember *>(Usings));
  for (AliasDecl *A : Aliases)
    A->setParentClass(R);
  R->setNested(Ctx.copyArray<RecordDecl *>(Nested));
  for (RecordDecl *Inner : Nested)
    Inner->setParentClass(R);
  R->setNestedTemplates(Ctx.copyArray<TemplateDecl *>(NestedTemplates));
  for (TemplateDecl *T : NestedTemplates) {
    T->setOuterClass(R);
    if (auto *Inner = llvm::dyn_cast<RecordDecl>(T->getPattern()))
      Inner->setParentClass(R);
    else
      llvm::cast<AliasDecl>(T->getPattern())->setParentClass(R);
  }
  R->setStaticVars(Ctx.copyArray<VarDecl *>(StaticVars));
  for (VarDecl *V : StaticVars)
    V->setParentClass(R);
  R->setStaticAsserts(Ctx.copyArray<StaticAssertStmt *>(StaticAsserts));
  R->setFriends(Ctx.copyArray<FunctionDecl *>(Friends));
  R->setFriendFunctionTemplates(
      Ctx.copyArray<TemplateDecl *>(FriendFunctionTemplates));
  for (FunctionDecl *F : Friends)
    F->setParent(R);
  R->setFriendTypes(Ctx.copyArray<RecordDecl::FriendType>(FriendTypes));
  R->setFriendTemplateNames(
      Ctx.copyArray<RecordDecl::FriendTemplateName>(FriendTemplates));
  R->setFriendMembers(Ctx.copyArray<RecordDecl::FriendMember>(FriendMembers));
  for (const RecordDecl::FriendMember &F : FriendMembers)
    if (auto *T = llvm::dyn_cast<TemplateDecl>(F.Member))
      T->setOuterClass(R);
  if (IsSpecialization)
    R->setSpecialization(Qualifier, Ctx.copyArray<TypeRepr *>(SpecArgs));
  for (FunctionDecl *M : Methods)
    M->setParent(R);
  for (FunctionDecl *C : Constructors)
    C->setParent(R);
  if (Destructor)
    Destructor->setParent(R);
  R->setMemberTemplates(Ctx.copyArray<TemplateDecl *>(MemberTemplates));
  R->setConstructorTemplates(Ctx.copyArray<TemplateDecl *>(CtorTemplates));
  for (auto *List : {&MemberTemplates, &CtorTemplates,
                     &FriendFunctionTemplates})
    for (TemplateDecl *T : *List) {
      llvm::cast<FunctionDecl>(T->getPattern())->setParent(R);
      T->setOuterClass(R);
    }
  return R;
}

/// "union { int32_t i; float f; };", whose members are named as if they
/// were members of the class or variables of the block around it. It has
/// data members and nothing else (C++ [class.union.anon]/1).
RecordDecl *Parser::parseAnonymousUnion(AccessSpecifier Access) {
  unsigned ErrorsBefore = Diags.getNumErrors();
  llvm::SMLoc Start = consume().getLocation();
  consume(); // "{"
  llvm::SmallVector<FieldDecl *, 4> Fields;
  llvm::SmallVector<RecordDecl *, 1> Nested;
  llvm::SmallVector<StaticAssertStmt *, 1> StaticAsserts;
  const FieldDecl *Default = nullptr;
  auto RejectOther = [&](llvm::SMLoc Loc) {
    error(Loc, "a union without a name has only data members, which are "
               "named as members of the scope around it; give the union a "
               "name, or declare this outside it");
  };
  while (cur().isNot(tok::r_brace) && cur().isNot(tok::eof)) {
    if (tryConsume(tok::semi))
      continue;
    if (cur().isOneOf(tok::kw_public, tok::kw_protected, tok::kw_private)) {
      if (cur().isNot(tok::kw_public))
        errorAtCur("the members of a union without a name have the access "
                   "that the union has in the class around it");
      consume();
      tryConsume(tok::colon);
      continue;
    }
    if (cur().is(tok::kw_static_assert)) {
      if (auto *A = llvm::cast_or_null<StaticAssertStmt>(parseStaticAssert()))
        StaticAsserts.push_back(A);
      else
        skipToStmtEnd();
      continue;
    }
    if (cur().isOneOf(tok::kw_using, tok::kw_template, tok::kw_friend,
                      tok::kw_namespace, tok::kw_enum) ||
        (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union) &&
         peek().is(tok::identifier) &&
         peek(2).isOneOf(tok::l_brace, tok::colon))) {
      RejectOther(cur().getLocation());
      skipToStmtEnd();
      continue;
    }
    Decl *Member = parseMember(Access, Fields.size(), "");
    FieldDecl *Field = llvm::dyn_cast_if_present<FieldDecl>(Member);
    if (!Member) {
      skipToStmtEnd();
      continue;
    }
    if (auto *Inner = llvm::dyn_cast<RecordDecl>(Member);
        Inner && Inner->isAnonymous()) {
      Nested.push_back(Inner);
      Field = createUnionMember(Inner, Access, Fields.size());
    }
    if (!Field) {
      RejectOther(Member->getNameLoc());
      continue;
    }
    if (Field->getDefaultInit()) {
      if (Default) {
        error(Field->getNameLoc(), "only one member of a union can have a "
                                   "default value: it is the member a new "
                                   "object holds");
        Diags.note(Default->getNameLoc(), "another one has one here");
        Field->setDefaultInit(nullptr);
      } else {
        Default = Field;
      }
    }
    Fields.push_back(Field);
  }
  if (!expect(tok::r_brace, "to close the definition of the union"))
    return nullptr;
  if (Fields.empty() && Diags.getNumErrors() == ErrorsBefore)
    error(Start, "this union has no name and no members, so it declares "
                 "nothing");
  if (cur().is(tok::identifier)) {
    errorAtCur("a union that variables or members are made of needs a name: "
               "write 'union U { ... };' and then 'U " +
               cur().getText() + "'");
    skipToStmtEnd();
    tryConsume(tok::semi);
  } else {
    expect(tok::semi, "after the union");
  }
  auto *R = Ctx.create<RecordDecl>(
      "", Start, TagKind::Union, Ctx.copyArray<FieldDecl *>(Fields),
      llvm::ArrayRef<FunctionDecl *>(), llvm::ArrayRef<FunctionDecl *>(),
      nullptr, rangeFrom(Start));
  R->setAccess(Access);
  R->setNested(Ctx.copyArray<RecordDecl *>(Nested));
  for (RecordDecl *Inner : Nested)
    Inner->setParentClass(R);
  R->setStaticAsserts(Ctx.copyArray<StaticAssertStmt *>(StaticAsserts));
  if (Diags.getNumErrors() != ErrorsBefore)
    R->setInvalid();
  return R;
}

/// The member without a name that holds the union. It has a default value
/// if one of the union's members does: that value, for that member.
FieldDecl *Parser::createUnionMember(RecordDecl *Union, AccessSpecifier Access,
                                     unsigned Index) {
  const FieldDecl *Held = Union->getDefaultUnionMember();
  auto *F = Ctx.create<FieldDecl>(nullptr, "", Union->getNameLoc(), Access,
                                  Held ? Held->getDefaultInit() : nullptr,
                                  Index, Union->getRange());
  Union->setUnionMember(F);
  return F;
}

// field:
//   type name ('=' expression | '{' (expression (',' expression)*)? '}')? ';'
Decl *Parser::parseMember(AccessSpecifier Access, unsigned Index,
                          llvm::StringRef ClassName) {
  // The lambdas of a member are numbered on their own (ClosureInfo): of
  // its body for a member function, of its initializer for a constant.
  // A class inside a function leaves the function's count as it was.
  llvm::SaveAndRestore<unsigned> Lambdas(NumLambdas, 0);
  llvm::SMLoc Start = cur().getLocation();
  size_t StartIndex = this->Index;
  DeclAttributes Attributes = parseAttributes();
  rejectAttributesOfType(Attributes);
  Decl *D =
      parseMemberAfterAttributes(Start, StartIndex, Access, Index, ClassName);
  applyAttributes(D, Attributes);
  return D;
}

VarDecl *Parser::parseStaticDataMember(llvm::SMLoc Start, bool IsConstinit) {
  TypeRepr *Type = parseType();
  if (!Type)
    return nullptr;
  if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a member name after the type");
    return nullptr;
  }
  Token Name = consume();
  // "template<typename U> static constexpr bool fits<U*> = true;"
  if (cur().is(tok::less) && (InMemberTemplate || InVariableSpecialization) &&
      isMemberTemplateName(Name.getText()))
    if (!parseTemplateArgs(MemberSpecArgs.emplace()))
      return nullptr;
  if (cur().is(tok::l_paren)) {
    if (IsConstinit)
      error(Start, "'constinit' is for variables; a function cannot be "
                   "'constinit'");
    else
      errorAtCur("expected '=' or '{' after the name of a constant; a "
                 "member function cannot be read here");
    return nullptr;
  }
  rejectConstevalVariable();
  VarDecl *V = parseVarDeclAfterName(Start, /*IsConstexpr=*/!IsConstinit, Type,
                                     Name, /*InForInit=*/false);
  if (!V)
    return nullptr;
  V->setGlobal();
  if (IsConstinit)
    V->setConstinit();
  return V;
}

Decl *Parser::parseMemberAfterAttributes(llvm::SMLoc Start, size_t StartIndex,
                                         AccessSpecifier Access, unsigned Index,
                                         llvm::StringRef ClassName) {
  orderSpecifiers();
  dropSpecifierOnType();
  dropElaborated();

  // "implicit" in front of a constructor or a conversion operator: it
  // converts without being asked (spec §5.2).
  llvm::SMLoc ImplicitLoc;
  if (cur().is(tok::kw_implicit)) {
    ImplicitLoc = consume().getLocation();
    if (cur().is(tok::l_paren)) {
      error(ImplicitLoc,
            "'implicit' takes no condition; write the constructor twice, one "
            "of them 'implicit', each with a requires-clause that says when "
            "it is meant");
      skipBalanced();
    }
    if (tryConsume(tok::kw_constexpr) || tryConsumeConsteval())
      PendingConstexpr = true;
    bool IsCtor = cur().is(tok::identifier) && cur().getText() == ClassName &&
                  peek().is(tok::l_paren);
    if (!IsCtor && cur().isNot(tok::kw_operator)) {
      error(ImplicitLoc,
            "'implicit' goes in front of a constructor with one parameter, "
            "or of a conversion operator, 'operator T()'");
      return nullptr;
    }
  }

  // Everything a class can contain besides data members comes later. Each
  // gets its own message so that the limitation is obvious.
  switch (cur().getKind()) {
  case tok::kw_enum: {
    auto *E = llvm::cast_or_null<EnumDecl>(parseEnum());
    if (E)
      E->setAccess(Access);
    return E;
  }
  case tok::tilde: {
    consume();
    if (cur().isNot(tok::identifier) || cur().getText() != ClassName) {
      errorAtCur("expected the class name '" + ClassName +
                 "' after '~' to declare its destructor");
      return nullptr;
    }
    FunctionDecl *F =
        parseConstructorOrDestructor(Start, consume(), /*IsDestructor=*/true);
    if (F)
      F->setAccess(Access);
    return F;
  }
  case tok::kw_extern:
    errorAtCur("an 'extern' declaration belongs outside of classes");
    return nullptr;
  case tok::kw_constinit:
    errorAtCur("a data member that is not static is part of each object; "
               "'constinit' is for a variable outside every function: write "
               "'static constinit'");
    return nullptr;
  case tok::kw_static: {
    llvm::SMLoc StaticLoc = consume().getLocation();
    if (cur().is(tok::kw_static)) {
      errorAtCur("'static' is written twice");
      return nullptr;
    }
    bool IsConstinit = tryConsume(tok::kw_constinit);
    // "constexpr static" or "static constexpr" in front of a function.
    bool IsConstexpr = std::exchange(PendingConstexpr, false);
    if (!IsConstinit)
      IsConstexpr |= tryConsume(tok::kw_constexpr) || tryConsumeConsteval();
    if (IsConstexpr && declaresFunctionAhead()) {
      PendingConstexpr = true;
      IsConstexpr = false;
    }
    bool Recovered = false, Constant = false;
    if (!IsConstinit && !IsConstexpr && declaresDataMemberAhead()) {
      // Spec §3.3: a variable outside every function has its first value
      // worked out when the program is compiled. Checked on as the
      // variable it is, or the constant that "static const int32_t n = 5;"
      // is in C++, so that its uses are not reported too.
      Constant = cur().is(tok::kw_const);
      error(StaticLoc,
            "a static data member is a variable outside every function, "
            "whose value is worked out when the program is compiled (spec "
            "§3.3): write 'static constinit' for a variable, 'static "
            "constexpr' for a constant");
      Recovered = true;
      (Constant ? IsConstexpr : IsConstinit) = true;
    }
    if (IsConstinit || IsConstexpr) {
      VarDecl *V = parseStaticDataMember(Start, IsConstinit);
      if (!V)
        return nullptr;
      // "static int32_t n;" said what is wrong already.
      if (Recovered && V->getInitArgs().empty())
        V = invalidVar(V);
      V->setAccess(Access);
      return V;
    }
    Decl *D = parseMember(Access, Index, ClassName);
    if (!D)
      return nullptr;
    auto *F = llvm::dyn_cast<FunctionDecl>(D);
    if (auto *T = llvm::dyn_cast<TemplateDecl>(D)) // "static void f(auto x)"
      F = llvm::dyn_cast<FunctionDecl>(T->getPattern());
    if (!F) {
      // Spec §3.3: a variable outside every function is a constant.
      error(StaticLoc,
            "a static data member is a variable outside every function, "
            "whose value is worked out when the program is compiled (spec "
            "§3.3): write 'static constinit' for a variable, 'static "
            "constexpr' for a constant");
      return D;
    }
    if (F->isConstructor() || F->isDestructor() || F->isConversion()) {
      error(StaticLoc, llvm::Twine("a ") +
                           (F->isConstructor()   ? "constructor"
                            : F->isDestructor() ? "destructor"
                                                : "conversion operator") +
                           " cannot be static: it works on an object");
      return D;
    }
    // Kept static after an error, so that what follows is not reported
    // as if it were not.
    if (F->isExplicitObject()) {
      error(StaticLoc, "a member function with an explicit object parameter "
                       "is called on an object, so it cannot be static");
      return D;
    }
    F->setStatic();
    if (F->isOperator() && F->getOperatorSpelling() != "()" &&
        F->getOperatorSpelling() != "[]")
      error(StaticLoc, "only 'operator()' and 'operator[]' can be static");
    else if (F->isConst() ||
             F->getRefQualifier() != FunctionDecl::RefQualifier::None)
      error(StaticLoc, "a static member function has no object, so it "
                       "cannot be 'const', '&' or '&&'");
    return D;
  }
  case tok::kw_consteval:
  case tok::kw_constexpr: {
    // "constexpr int32_t size() const": a member function that can be
    // called where a constant is needed (spec §10).
    llvm::SMLoc ConstexprLoc = cur().getLocation();
    if (!tryConsumeConsteval())
      consume();
    if (cur().is(tok::kw_constexpr)) {
      errorAtCur("'constexpr' is written twice");
      return nullptr;
    }
    PendingConstexpr = true;
    Decl *D = parseMember(Access, Index, ClassName);
    // Taken by the function, if there was one.
    PendingConstexpr = false;
    if (llvm::isa_and_present<FieldDecl>(D))
      PendingConsteval = false; // reported below
    else
      rejectConstevalVariable();
    if (llvm::isa_and_present<FieldDecl>(D))
      error(ConstexprLoc, "a data member that is not static is part of each "
                          "object and cannot be 'constexpr'; a constant of "
                          "the class is 'static constexpr'");
    else if (D && !llvm::isa<FunctionDecl, TemplateDecl, VarDecl>(D))
      error(ConstexprLoc, "only a function or a static data member can be "
                          "'constexpr'");
    return D;
  }
  case tok::kw_virtual: {
    // "virtual double area() const;": calls through a base choose the
    // function by the class the object really is (spec §5.7).
    llvm::SMLoc VirtualLoc = consume().getLocation();
    if (cur().is(tok::kw_virtual)) {
      errorAtCur("'virtual' is written twice");
      return nullptr;
    }
    Decl *D = parseMember(Access, Index, ClassName);
    if (!D)
      return nullptr;
    auto *F = llvm::dyn_cast<FunctionDecl>(D);
    if (!F) {
      error(VirtualLoc, "only a member function can be 'virtual'");
      return D;
    }
    if (F->isConstructor()) {
      error(VirtualLoc, "a constructor cannot be virtual: it makes an object "
                        "of the class it belongs to, which is known");
      return D;
    }
    if (F->isStatic()) {
      error(VirtualLoc, "a static member function cannot be virtual: it has "
                        "no object to choose by");
      return D;
    }
    if (F->isExplicitObject()) {
      error(VirtualLoc, "a member function with an explicit object parameter "
                        "cannot be virtual");
      return D;
    }
    F->setVirtualWritten();
    return D;
  }
  case tok::kw_mutable: {
    // "mutable T m;": a member a const object can still change.
    llvm::SMLoc MutableLoc = consume().getLocation();
    if (cur().is(tok::kw_mutable)) {
      errorAtCur("'mutable' is written twice");
      return nullptr;
    }
    Decl *D = parseMember(Access, Index, ClassName);
    if (auto *F = llvm::dyn_cast_if_present<FieldDecl>(D))
      F->setMutable();
    else if (D)
      error(MutableLoc, "only a data member that is not static can be "
                        "'mutable'; a member function that changes a const "
                        "object's 'mutable' members is 'const'");
    return D;
  }
  case tok::kw_struct:
  case tok::kw_class:
  case tok::kw_union: {
    // A class declared inside this one. It is not a template itself, even
    // inside a class template: its members see the parameters of that.
    llvm::SaveAndRestore<bool> NotTemplate(InTemplate, false);
    if (cur().is(tok::kw_union) && peek().is(tok::l_brace))
      return parseAnonymousUnion(Access);
    RecordDecl *R = parseRecordDecl(/*IsSpecialization=*/false);
    if (!R)
      return nullptr;
    R->setAccess(Access);
    return R;
  }
  case tok::kw_operator: {
    // No return type in front: "operator T()", which turns the object
    // into a T.
    FunctionDecl *F = parseConversionOperator(Start, /*OutOfClass=*/false);
    if (F) {
      F->setAccess(Access);
      if (ImplicitLoc.isValid() && F->isConversion())
        F->setConverting();
    }
    return F;
  }
  default:
    break;
  }
  if (cur().is(tok::identifier) && cur().getText() == ClassName &&
      peek().is(tok::l_paren)) {
    size_t FirstInvented = InventedParams.size();
    FunctionDecl *F =
        parseConstructorOrDestructor(Start, consume(), /*IsDestructor=*/false);
    // "Box(const auto& v)": a constructor template whose parameters have
    // no names, as for any other member function.
    llvm::scope_exit Wrap([&] {
      if (!InMemberTemplate)
        InventedParams.resize(std::min(FirstInvented, InventedParams.size()));
    });
    auto Result = [&]() -> Decl * {
      if (!F || InMemberTemplate || InventedParams.size() == FirstInvented)
        return F;
      // Compiled by the modules that call it (parseMemberTemplate).
      noteTravellingNames(StartIndex);
      llvm::SmallVector<TemplateParam, 2> Params;
      return wrapInventedParams(F, Params, nullptr, FirstInvented, Start);
    };
    if (!F)
      return nullptr;
    F->setAccess(Access);
    if (ImplicitLoc.isValid()) {
      // More parameters are fine if they have defaults, as in C++.
      llvm::ArrayRef<ParamDecl *> Ps = F->getParams();
      if (Ps.empty() || Ps[0]->isPack() ||
          (Ps.size() > 1 && !Ps[1]->getDefaultArg())) {
        error(ImplicitLoc,
              "an 'implicit' constructor takes one argument: the value it "
              "converts; any other parameter needs a default argument");
        return Result();
      }
      F->setConverting();
    }
    return Result();
  }

  if (atFriendMember(/*HasType=*/false))
    return parseFriendMember(Start, nullptr);
  size_t PackMark = PackUses.size();
  TypeRepr *Type = parseType();
  if (Type && atFriendMember(/*HasType=*/true))
    return parseFriendMember(Start, Type);
  // "Ts... elems;": a member for each element of the pack.
  llvm::ArrayRef<llvm::StringRef> FieldPacks;
  if (Type && cur().is(tok::ellipsis)) {
    llvm::SMLoc Ellipsis = consume().getLocation();
    FieldPacks = takePackUses(PackMark);
    if (FieldPacks.empty()) {
      error(Ellipsis, "a member pack has a type that names a template "
                      "parameter pack, as in 'template<typename... Ts>' and "
                      "'Ts... elems;'");
      return nullptr;
    }
  }
  if (!Type)
    return nullptr;
  Token Name = cur();
  llvm::StringRef OperatorName;
  if (cur().is(tok::kw_operator)) {
    OperatorName = parseOperatorName();
    if (OperatorName.empty())
      return nullptr;
    if (cur().isNot(tok::l_paren) && !(AtFriend && cur().is(tok::less))) {
      errorAtCur("expected '(' after the operator name");
      return nullptr;
    }
  } else if (cur().is(tok::l_paren)) {
    rejectDeclarator();
    return nullptr;
  } else if (rejectBinding("a structured binding declares names in a "
                           "function, not members of a class")) {
    return nullptr;
  } else if (rejectArrayAfterType()) {
    if (cur().isNot(tok::identifier))
      return nullptr;
    Name = consume();
  } else if (cur().is(tok::colon)) { // "uint32_t : 5;"
    rejectBitField();
    return nullptr;
  } else if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a member name after the type");
    return nullptr;
  } else {
    consume();
  }
  // "int32_t A::f();"
  if (cur().is(tok::coloncolon) && AtFriend) {
    error(Name.getLocation(), "'" + Name.getText() + "' is not a class");
    return nullptr;
  }
  // "friend int32_t f<int32_t>(...);"
  if (cur().is(tok::less) && AtFriend) {
    llvm::SmallVector<TypeRepr *, 2> Args;
    if (!parseTemplateArgs(Args))
      return nullptr;
    if (cur().isNot(tok::l_paren)) {
      errorAtCur("expected '(' after the name of a friend function");
      return nullptr;
    }
    FunctionDecl *F =
        parseFunctionAfterName(Start, Type, Name, /*IsExternC=*/false,
                               /*IsMember=*/true, OperatorName);
    return checkFriendInstance(F, Args) ? F : nullptr;
  }
  if (cur().is(tok::coloncolon)) {
    errorAtCur("inside a class its members are declared by their names alone, "
               "and those of another class cannot be declared");
    return nullptr;
  }
  // "int32_t a(1);"
  if (cur().is(tok::l_paren) &&
      peek().isOneOf(tok::integer_literal, tok::float_literal,
                     tok::char_literal, tok::string_literal, tok::minus,
                     tok::kw_true, tok::kw_false, tok::kw_nullptr)) {
    errorAtCur("the default value of a member goes after '=' or in braces: '" +
               Name.getText() + "{...}'");
    return nullptr;
  }

  if (cur().is(tok::l_paren) && !FieldPacks.empty()) {
    error(Name.getLocation(), "a function returns one value, not a pack");
    return nullptr;
  }
  if (cur().is(tok::l_paren)) {
    size_t FirstInvented = InventedParams.size();
    FunctionDecl *F = parseFunctionAfterName(Start, Type, Name,
                                             /*IsExternC=*/false,
                                             /*IsMember=*/true, OperatorName);
    if (F)
      F->setAccess(Access);
    // "void show(const auto& x)": a member template whose parameters have
    // no names. After "template<...>" they join the ones written there
    // (parseMemberTemplate).
    if (!F || InMemberTemplate || InventedParams.size() == FirstInvented) {
      if (!InMemberTemplate)
        InventedParams.resize(FirstInvented);
      return F;
    }
    noteTravellingNames(StartIndex);
    llvm::SmallVector<TemplateParam, 2> Params;
    return wrapInventedParams(F, Params, nullptr, FirstInvented, Start);
  }
  // "T elems_[N];": only the standard library may write it, which is
  // checked once the module is known (Sema::checkRecordFields).
  Expr *Bound = nullptr;
  if (tryConsume(tok::l_square)) {
    Bound = parseExpression();
    if (!Bound || !expect(tok::r_square, "after the number of elements"))
      return nullptr;
  }
  auto rejectSecondName = [&] {
    if (cur().isNot(tok::comma))
      return false;
    errorAtCur("a declaration introduces exactly one name; write a separate "
               "declaration for each member");
    return true;
  };
  if (rejectSecondName())
    return nullptr;

  if (!FieldPacks.empty() && cur().isOneOf(tok::equal, tok::l_brace)) {
    errorAtCur("a member pack cannot have a default value yet; give the "
               "values in a constructor: '" + Name.getText() + "{...}...'");
    return nullptr;
  }
  Expr *DefaultInit = nullptr;
  // Evaluated where an object is created, which can be another module.
  // (Index is the parameter here, hence this->.)
  llvm::scope_exit Travels(
      [this, Begin = this->Index] { noteTravellingNames(Begin); });
  // "uint32_t flags : 3;": C++'s bit-field. The member is kept whole.
  if (cur().is(tok::colon) && !rejectBitField())
    return nullptr;
  if (tryConsume(tok::equal)) {
    DefaultInit =
        cur().is(tok::l_brace) ? parseBracedList() : parseExpression();
    if (!DefaultInit)
      return nullptr;
  } else if (cur().is(tok::l_brace)) {
    // "T m{a, b};" means the same as "T m = T{a, b};".
    DefaultInit = parseInitList(Type, cur().getLocation());
    if (!DefaultInit)
      return nullptr;
  }
  if (rejectSecondName()) // "int32_t a = 1, b = 2;": a is a member
    skipToStmtEnd();
  else
    expect(tok::semi, "after the member declaration");

  rejectTemplateParamName(Name.getText(), Name.getLocation());
  auto *Field =
      Ctx.create<FieldDecl>(Type, Name.getText(), Name.getLocation(), Access,
                            DefaultInit, Index, rangeFrom(Start));
  Field->setPack(FieldPacks);
  Field->setBound(Bound);
  return Field;
}

// function-rest:
//   '(' param-list? ')' 'const'? ('->' type)? (';' | compound-stmt)
// param-list:
//   param (',' param)* (',' '...')?
//   '...'
llvm::StringRef Parser::parseOperatorName(const char *TypeName) {
  consume(); // 'operator'
  Token Op = cur();
  switch (Op.getKind()) {
  case tok::l_square:
    if (peek().isNot(tok::r_square)) {
      error(peek().getLocation(), "expected ']' after 'operator['");
      return {};
    }
    consume();
    consume();
    return "operator[]";

  case tok::plus:
  case tok::minus:
  case tok::star:
  case tok::slash:
  case tok::percent:
  case tok::caret:
  case tok::amp:
  case tok::pipe:
  case tok::tilde:
  case tok::exclaim:
  case tok::lessless:
  case tok::greatergreater:
  case tok::equal:
  case tok::plusequal:
  case tok::minusequal:
  case tok::starequal:
  case tok::slashequal:
  case tok::percentequal:
  case tok::caretequal:
  case tok::ampequal:
  case tok::pipeequal:
  case tok::lesslessequal:
  case tok::greatergreaterequal:
  case tok::equalequal:
  case tok::spaceship:
  case tok::plusplus:
  case tok::minusminus:
    consume();
    return Ctx.copyString(("operator" + Op.getText()).str());

  case tok::exclaimequal:
    errorAtCur("'!=' cannot be overloaded: 'a != b' always means "
               "'!(a == b)'; define 'operator==' and both work");
    return {};
  case tok::less:
  case tok::greater:
  case tok::lessequal:
  case tok::greaterequal:
    errorAtCur("'" + Op.getText() + "' cannot be overloaded: '<', '<=', '>' "
               "and '>=' are generated from 'operator<=>'; define that one");
    return {};
  case tok::ampamp:
  case tok::pipepipe:
  case tok::comma:
    errorAtCur("operator '" + Op.getText() + "' cannot be overloaded");
    return {};
  case tok::l_paren:
    if (peek().isNot(tok::r_paren)) {
      error(peek().getLocation(), "expected ')' after 'operator('; the call "
                                  "operator is written 'operator()(...)'");
      return {};
    }
    consume();
    consume();
    return "operator()";
  case tok::arrow:
    if (peek().is(tok::star)) {
      errorAtCur("operator '->*' cannot be overloaded: Kern has no pointers "
                 "to members");
      return {};
    }
    consume();
    return "operator->";
  default:
    if (isTypeStart(Op))
      errorAtCur(TypeName);
    else if (Op.is(tok::kw_delete))
      errorAtCur("Kern has no 'operator delete': memory is freed with "
                 "'std::deallocate', and a type that needs its own "
                 "allocation takes an allocator as a template parameter");
    else if (!(Op.is(tok::identifier) && Op.getText() == "new"))
      // The lexer already said what Kern has instead of 'new'.
      errorAtCur("expected an operator after 'operator'");
    return {};
  }
}

FunctionDecl *Parser::parseConversionOperator(llvm::SMLoc Start,
                                              bool OutOfClass) {
  Token Op = consume();
  if (typeNameLength() == 0 && !cur().isOneOf(tok::kw_const, tok::kw_typename,
                                              tok::kw_decltype, tok::kw_auto)) {
    error(Op.getLocation(),
          "an operator function needs its return type in front, as in "
          "'bool operator==(...)'; only a conversion operator, 'operator "
          "T()', starts with 'operator'");
    return nullptr;
  }
  TypeRepr *To = parseType();
  if (!To)
    return nullptr;
  if (cur().isNot(tok::l_paren)) {
    errorAtCur("expected '()' after the type a conversion operator "
               "converts to");
    return nullptr;
  }
  std::string Name = "operator ";
  {
    llvm::raw_string_ostream OS(Name);
    printTypeRepr(To, OS);
  }
  FunctionDecl *F = parseFunctionAfterName(Start, To, Op, /*IsExternC=*/false,
                                           /*IsMember=*/true,
                                           Ctx.copyString(Name), OutOfClass);
  if (!F)
    return nullptr;
  // The declaration has been read to its end, so it is kept after this
  // error: nothing has to be skipped.
  if (F->getParams().size() != F->isExplicitObject() || F->isVariadic())
    error(Op.getLocation(), "a conversion operator takes no parameters: "
                            "it converts the object it is called on");
  else
    F->setConversion();
  return F;
}

FunctionDecl *Parser::parseFunctionAfterName(llvm::SMLoc Start,
                                             TypeRepr *ReturnType, Token Name,
                                             bool IsExternC, bool IsMember,
                                             llvm::StringRef OperatorName,
                                             bool OutOfClass) {
  NumLocals = 0;
  // The parameters are local names until the function ends.
  auto ParamNames = lambdaScope();
  NumLambdas = 0;
  bool IsConstexpr = std::exchange(PendingConstexpr, false);
  bool IsConsteval = std::exchange(PendingConsteval, false);
  consume(); // '('

  llvm::SaveAndRestore<const char *> AutoParams(
      NoAutoParams,
      IsExternC    ? "an extern \"C\" function cannot be a template, so "
                     "'auto' cannot be the type of a parameter"
      : OutOfClass ? "'auto' as a parameter type makes a member function a "
                     "template, which is defined inside its class for now"
                   : nullptr);
  llvm::SmallVector<ParamDecl *, 8> Params;
  bool IsVariadic = false;
  llvm::SMLoc ObjectLoc = cur().getLocation();
  ObjectParamAllowed = IsMember || OutOfClass;
  ObjectParamSeen = false;
  if (cur().isNot(tok::r_paren)) {
    do {
      if (tryConsume(tok::ellipsis)) {
        IsVariadic = true;
        if (cur().is(tok::comma)) {
          errorAtCur("'...' must be the last parameter");
          return nullptr;
        }
        // va_list is not part of Kern, so nothing could be done with
        // them (spec §6).
        if (!IsExternC) {
          error(Tokens[Index - 1].getLocation(),
                "only the declaration of an extern \"C\" function can end "
                "with '...'; to take any number of arguments write "
                "'auto... args'");
          IsVariadic = false;
        }
        break;
      }
      ParamDecl *P = parseParam();
      if (!P)
        return nullptr;
      Params.push_back(P);
      // "f(int32_t n...)", which C++26 takes back.
      if (cur().is(tok::ellipsis) && !P->isPack()) {
        if (IsExternC)
          errorAtCur("write a ',' in front of '...'");
        else
          errorAtCur("only the declaration of an extern \"C\" function can end "
                     "with '...'; to take any number of arguments write "
                     "'auto... args'");
        consume();
        IsVariadic = IsExternC;
        break;
      }
    } while (tryConsume(tok::comma));
  }
  bool ExplicitObject = std::exchange(ObjectParamSeen, false);
  ObjectParamAllowed = false;
  if (!checkDefaultArgOrder(Params))
    return nullptr;
  if (!expect(tok::r_paren, "to close the parameter list"))
    return nullptr;
  if (ExplicitObject &&
      cur().isOneOf(tok::kw_const, tok::amp, tok::ampamp)) {
    errorAtCur("'" + cur().getText() + "' after the parameters is about "
               "'this', which a function with an explicit object parameter "
               "does not have; write it in the type of that parameter");
    consume();
    tryConsume(tok::amp) || tryConsume(tok::ampamp);
  }

  bool IsConst = false;
  if (cur().is(tok::kw_const)) {
    if (!IsMember) {
      errorAtCur("only a member function can be 'const'");
      return nullptr;
    }
    consume();
    IsConst = true;
  }
  // "f() &", "f() const&", "f() &&"
  auto RefQual = FunctionDecl::RefQualifier::None;
  if (cur().isOneOf(tok::amp, tok::ampamp)) {
    if (!IsMember) {
      errorAtCur("only a member function can have '" + cur().getText() +
                 "' after its parameters");
      return nullptr;
    }
    RefQual = consume().is(tok::amp) ? FunctionDecl::RefQualifier::LValue
                                     : FunctionDecl::RefQualifier::RValue;
  }
  dropNoexcept();

  // auto f() -> T
  if (cur().is(tok::arrow)) {
    const auto *Leading = llvm::dyn_cast<BuiltinTypeRepr>(ReturnType);
    if (!Leading || Leading->getBuiltinKind() != BuiltinTypeKind::Auto ||
        Leading->isConst() || Leading->getPlaceholderConstraint()) {
      errorAtCur("a trailing return type requires 'auto' before the function "
                 "name");
      return nullptr;
    }
    consume();
    ReturnType = parseTypeId();
    if (!ReturnType)
      return nullptr;
  }
  dropNoexcept();

  if ((!IsMember || OutOfClass) && cur().is(tok::identifier) &&
      (cur().getText() == "override" || cur().getText() == "final")) {
    errorAtCur("'" + cur().getText() + "' is written " +
               (OutOfClass ? "in the class, where the function is declared"
                           : "on a member function that overrides a virtual "
                             "one; this function is not a member"));
    consume();
  }
  // "double area() const override", "void f() final", "= 0".
  bool IsOverride = false, IsFinal = false, IsPure = false;
  if (IsMember && !parseVirtSpecifiers(IsOverride, IsFinal, IsPure))
    return nullptr;
  if (ExplicitObject && (IsOverride || IsFinal || IsPure)) {
    error(ObjectLoc, "a member function with an explicit object parameter "
                     "cannot be virtual, so it is never 'override', 'final' "
                     "or '= 0'");
    IsOverride = IsFinal = IsPure = false;
  }

  // "void sort() requires Ordered<T>"
  Expr *Requires = nullptr;
  if (cur().is(tok::kw_requires)) {
    if (!InTemplate && InventedParams.empty()) {
      errorAtCur("a requires-clause is for a function template or a member "
                 "function of a class template; there are no template "
                 "arguments here to require anything of");
      return nullptr;
    }
    consume();
    Requires = parseConstraintClause();
    if (!Requires)
      return nullptr;
    if (cur().is(tok::arrow)) {
      errorAtCur("the return type comes before the requires-clause: "
                 "'auto f(T x) -> R requires C<T>'");
      return nullptr;
    }
  }

  CompoundStmt *Body = nullptr;
  bool IsDefaulted = false, IsDeleted = false;
  // The body of a template is parsed even where bodies are skipped, and
  // 'auto' parameters make this function one. So is that of "auto f()":
  // what a call gives comes out of it.
  bool DeducesReturn = findPlaceholder(ReturnType) != nullptr;
  // So is that of a constexpr function: another module may run it.
  llvm::SaveAndRestore<bool> ParseBody(
      SkipBodies, SkipBodies && InventedParams.empty() && !DeducesReturn &&
                      !IsConstexpr);
  bool HasTry = !IsPure && skipFunctionTry();
  if (!IsPure && cur().is(tok::colon)) {
    errorAtCur("only a constructor has a member initializer list");
    do {
      consume(); // the ':' or a ','
      if (cur().is(tok::identifier))
        consume();
      if (cur().isOneOf(tok::l_brace, tok::l_paren))
        skipBalanced();
    } while (cur().is(tok::comma));
    if (cur().isNot(tok::l_brace))
      return nullptr;
  }
  if (IsPure) {
    if (cur().is(tok::l_brace)) {
      errorAtCur("a pure virtual function has no body: '= 0' says the "
                 "classes derived from this one define it");
      return nullptr;
    }
    expect(tok::semi, "after '= 0'");
  } else if (cur().is(tok::l_brace) || HasTry) {
    Body = parseFunctionBody();
    if (!Body)
      return nullptr;
    if (HasTry)
      skipHandlers();
  } else if (cur().is(tok::equal) && peek().is(tok::kw_delete)) {
    // "void f(double) = delete;": any function, so that a call that would
    // convert to another overload's parameters is an error instead.
    consume();
    consume();
    IsDeleted = true;
    expect(tok::semi, "after '= delete'");
  } else if (!IsMember && cur().is(tok::equal)) {
    errorAtCur(peek().is(tok::kw_default)
                   ? "'= default' is written in a class: on a constructor, "
                     "a destructor, an assignment operator, 'operator==' or "
                     "'operator<=>'"
                   : "expected the body of the function; after '=' only "
                     "'delete' can follow here");
    return nullptr;
  } else if (IsMember && tryConsume(tok::equal)) {
    // "T& operator=(const T&) = default;". Semantic analysis checks that
    // the function is one the compiler knows how to write.
    if (!expect(tok::kw_default, "after '=' in a member function declaration"))
      return nullptr;
    IsDefaulted = true;
    expect(tok::semi, "after '= default'");
  } else if (!expect(tok::semi, "after function declaration")) {
    return nullptr;
  }

  // What a comparison does is known once the class is (CompareStmt).
  if (IsDefaulted &&
      (OperatorName == "operator==" || OperatorName == "operator<=>")) {
    Stmt *Compare = Ctx.create<CompareStmt>(rangeFrom(Name.getLocation()));
    Body = Ctx.create<CompoundStmt>(Ctx.copyArray<Stmt *>(Compare),
                                    Compare->getRange());
  }

  auto *F = Ctx.create<FunctionDecl>(ReturnType,
                                     OperatorName.empty() ? Name.getText()
                                                          : OperatorName,
                                     Name.getLocation(),
                                     Ctx.copyArray<ParamDecl *>(Params), Body,
                                     IsExternC, IsVariadic, rangeFrom(Start));
  F->setConstexpr(IsConstexpr);
  if (IsConsteval)
    F->setConsteval();
  F->setNumLocals(NumLocals);
  F->setConst(IsConst);
  F->setRefQualifier(RefQual);
  if (ExplicitObject)
    F->setExplicitObject();
  if (IsDefaulted)
    F->setDefaulted();
  // [class.compare.default]/4
  if (F->isDefaultedComparison())
    F->setConstexpr();
  if (IsDeleted)
    F->setDeleted();
  if (IsOverride)
    F->setOverrideWritten();
  if (IsFinal)
    F->setFinal();
  if (IsPure)
    F->setPure();
  F->setRequiresClause(Requires);
  return F;
}

bool Parser::parseVirtSpecifiers(bool &IsOverride, bool &IsFinal,
                                 bool &IsPure) {
  while (cur().is(tok::identifier) &&
         (cur().getText() == "override" || cur().getText() == "final")) {
    bool &Flag = cur().getText() == "override" ? IsOverride : IsFinal;
    if (Flag) {
      errorAtCur("'" + cur().getText() + "' is written twice");
      return false;
    }
    Flag = true;
    consume();
  }
  if (cur().is(tok::equal) && peek().is(tok::integer_literal)) {
    if (peek().getText() != "0") {
      error(peek().getLocation(), "a pure virtual function is declared with "
                                  "'= 0', and no other number");
      return false;
    }
    consume();
    consume();
    IsPure = true;
  }
  return true;
}

// constructor:
//   class-name '(' params? ')' (';' | '=' 'default' ';' | member-inits? body)
// destructor:
//   '~' class-name '(' ')' (';' | '=' 'default' ';' | body)
// member-inits:
//   ':' member-init (',' member-init)*
// member-init:
//   name '{' args? '}' | name '(' args? ')'
FunctionDecl *Parser::parseConstructorOrDestructor(llvm::SMLoc Start,
                                                   Token Name,
                                                   bool IsDestructor,
                                                   bool OutOfClass) {
  NumLocals = 0;
  // The parameters are local names until the function ends.
  auto ParamNames = lambdaScope();
  NumLambdas = 0;
  const char *What = IsDestructor ? "destructor" : "constructor";
  bool IsConstexpr = std::exchange(PendingConstexpr, false);
  bool IsConsteval = std::exchange(PendingConsteval, false);
  // An object of the program is destroyed when the program runs, as C++
  // says ([dcl.constexpr]).
  if (IsConsteval && IsDestructor) {
    error(ConstevalLoc, "a destructor cannot be consteval: objects of the "
                        "program are destroyed when it runs; write "
                        "'constexpr'");
    IsConsteval = false;
  }
  // Another module may run the body of a constexpr one.
  llvm::SaveAndRestore<bool> ParseBody(SkipBodies, SkipBodies && !IsConstexpr);
  consume(); // '('
  // "Box(const auto& v)" inside the class is a constructor template.
  llvm::SaveAndRestore<const char *> AutoParams(
      NoAutoParams, OutOfClass ? "'auto' as a parameter type makes a "
                                 "constructor a template, which is defined "
                                 "inside its class for now"
                               : nullptr);

  llvm::SmallVector<ParamDecl *, 8> Params;
  if (cur().isNot(tok::r_paren)) {
    if (IsDestructor) {
      errorAtCur("a destructor takes no parameters");
      return nullptr;
    }
    do {
      if (cur().is(tok::ellipsis)) {
        errorAtCur("a constructor cannot be variadic");
        return nullptr;
      }
      ParamDecl *P = parseParam();
      if (!P)
        return nullptr;
      Params.push_back(P);
    } while (tryConsume(tok::comma));
  }
  if (!checkDefaultArgOrder(Params))
    return nullptr;
  if (!expect(tok::r_paren, "to close the parameter list"))
    return nullptr;
  if (cur().is(tok::kw_const)) {
    errorAtCur(llvm::Twine("a ") + What + " cannot be 'const'");
    return nullptr;
  }
  dropNoexcept();
  // "~Circle() override": allowed, as in C++, though the destructor of a
  // class with virtual functions is virtual anyway (spec §5.7).
  bool IsOverride = false, IsFinal = false, IsPure = false;
  llvm::SMLoc SpecLoc = cur().getLocation();
  if (!parseVirtSpecifiers(IsOverride, IsFinal, IsPure))
    return nullptr;
  if (!IsDestructor && (IsOverride || IsFinal || IsPure)) {
    error(SpecLoc, "a constructor cannot be virtual, so it is never "
                   "'override', 'final' or '= 0'");
    return nullptr;
  }
  if (IsPure) {
    error(SpecLoc, "a pure virtual destructor is not part of Kern: a class "
                   "with a pure virtual function is abstract already, and "
                   "its destructor always needs a body");
    return nullptr;
  }
  // "~optional() requires (!std::is_trivially_destructible_v<T>)"
  Expr *Requires = nullptr;
  if (cur().is(tok::kw_requires)) {
    if (!InTemplate) {
      errorAtCur("a requires-clause is for a function template or a member "
                 "function of a class template; there are no template "
                 "arguments here to require anything of");
      return nullptr;
    }
    consume();
    Requires = parseConstraintClause();
    if (!Requires)
      return nullptr;
  }

  llvm::SmallVector<MemberInit, 8> Inits;
  CompoundStmt *Body = nullptr;
  bool IsDefaulted = false, IsDeleted = false;
  bool HasTry = skipFunctionTry();
  if (cur().is(tok::equal) && peek().is(tok::kw_delete)) {
    // "T(const T&) = delete;": the object cannot be made that way.
    if (IsDestructor) {
      errorAtCur("a destructor cannot be deleted: every object is destroyed "
                 "when its lifetime ends");
      return nullptr;
    }
    consume();
    consume();
    IsDeleted = true;
    expect(tok::semi, "after '= delete'");
  } else if (tryConsume(tok::equal)) {
    // "= default" asks for the function the compiler would write: one with
    // an empty body. An empty body is exactly how it is represented.
    llvm::SMLoc DefaultLoc = cur().getLocation();
    if (!expect(tok::kw_default, llvm::Twine("after '=' in a ") + What +
                                     " declaration"))
      return nullptr;
    // For the default constructor and the destructor the generated
    // function is one with an empty body, and that is how it is
    // represented. A defaulted copy or move constructor has parameters and
    // no body; semantic analysis checks that it is one.
    IsDefaulted = true;
    if (Params.empty())
      Body = Ctx.create<CompoundStmt>(llvm::ArrayRef<Stmt *>(),
                                      rangeFrom(DefaultLoc));
    expect(tok::semi, "after '= default'");
  } else {
    if (cur().is(tok::colon)) {
      if (IsDestructor) {
        errorAtCur("a destructor has no member initializer list");
        return nullptr;
      }
      consume();
      do {
        // "T() : T{0} {}": the class's own name hands the object to
        // another of its constructors.
        bool Delegates = cur().is(tok::identifier) &&
                         cur().getText() == Name.getText() &&
                         peek().isNot(tok::less);
        // "Circle() : Shape{1} {}": another type is the base class, which
        // semantic analysis checks. So is a qualified name, "io::Shape{1}",
        // also of a class of another module the parser does not know.
        TypeRepr *BaseType = nullptr;
        llvm::SMLoc BaseLoc = cur().getLocation();
        size_t Mark = PackUses.size();
        if (!Delegates &&
            (isTypeName(cur()) || cur().is(tok::coloncolon) ||
             (cur().is(tok::identifier) && peek().is(tok::coloncolon)))) {
          BaseType = parseType();
          if (!BaseType)
            return nullptr;
        } else if (cur().isNot(tok::identifier)) {
          errorAtCur("expected a member name in the member initializer list");
          return nullptr;
        }
        Token Member = BaseType ? Token() : consume();
        llvm::StringRef Shown =
            BaseType ? llvm::StringRef("Base") : Member.getText();
        llvm::SmallVector<Expr *, 4> Args;
        // Both spellings are C++ and mean the same here.
        if (tryConsume(tok::l_brace)) {
          if (!parseInitListArgs(Args))
            return nullptr;
        } else if (tryConsume(tok::l_paren)) {
          if (!parseCallArgs(Args))
            return nullptr;
        } else {
          errorAtCur("expected '{' after the member name: '" + Shown +
                     "{value}'");
          return nullptr;
        }
        MemberInit Init;
        Init.Name = BaseType ? llvm::StringRef() : Member.getText();
        Init.NameLoc = BaseType ? BaseLoc : Member.getLocation();
        Init.Args = Ctx.copyArray<Expr *>(Args);
        Init.IsDelegation = Delegates;
        Init.BaseType = BaseType;
        Inits.push_back(Init);
        if (cur().is(tok::ellipsis)) {
          // "elems{vs}...": for each element of the member pack.
          Inits.back().IsExpansion = true;
          Inits.back().EllipsisLoc = consume().getLocation();
          Inits.back().Packs = takePackUses(Mark);
          Inits.back().Candidates = TakenCandidates;
        }
      } while (tryConsume(tok::comma));
      if (cur().isNot(tok::l_brace)) {
        errorAtCur("expected the constructor body after the member "
                   "initializer list");
        return nullptr;
      }
    }
    if (cur().is(tok::l_brace)) {
      Body = parseFunctionBody();
      if (!Body)
        return nullptr;
      if (HasTry)
        skipHandlers();
    } else if (!expect(tok::semi, llvm::Twine("after ") + What +
                                      " declaration")) {
      return nullptr;
    }
  }

  auto *F = Ctx.create<FunctionDecl>(/*ReturnType=*/nullptr, Name.getText(),
                                     Name.getLocation(),
                                     Ctx.copyArray<ParamDecl *>(Params), Body,
                                     /*IsExternC=*/false, /*IsVariadic=*/false,
                                     rangeFrom(Start));
  F->setNumLocals(NumLocals);
  F->setFunctionKind(IsDestructor ? FunctionDecl::FunctionKind::Destructor
                                  : FunctionDecl::FunctionKind::Constructor);
  F->setMemberInits(Ctx.copyArray<MemberInit>(Inits));
  F->setConstexpr(IsConstexpr);
  if (IsConsteval)
    F->setConsteval();
  if (IsOverride)
    F->setOverrideWritten();
  if (IsFinal)
    F->setFinal();
  F->setRequiresClause(Requires);
  if (IsDefaulted)
    F->setDefaulted();
  if (IsDeleted)
    F->setDeleted();
  return F;
}

CompoundStmt *Parser::parseFunctionBody() {
  if (!SkipBodies) {
    unsigned Before = Diags.getNumErrors() + NumDropped;
    CompoundStmt *Body = parseCompoundStmt();
    if (Body && Diags.getNumErrors() + NumDropped != Before)
      Body->setParseErrors();
    return Body;
  }
  // The body was parsed and checked when the module was last compiled and
  // has not changed since, so its braces are known to balance.
  llvm::SMLoc Start = cur().getLocation();
  unsigned Depth = 0;
  do {
    if (cur().is(tok::l_brace))
      ++Depth;
    else if (cur().is(tok::r_brace))
      --Depth;
    else if (cur().is(tok::eof))
      break;
    consume();
  } while (Depth != 0);
  return Ctx.create<CompoundStmt>(llvm::ArrayRef<Stmt *>(), rangeFrom(Start));
}

// param:
//   type name?
bool Parser::checkDefaultArgOrder(llvm::ArrayRef<ParamDecl *> Params) {
  // A call leaves out arguments from the end only, so once a parameter
  // has a default argument every one after it needs one (but a pack,
  // which can be empty).
  const ParamDecl *First = nullptr;
  for (const ParamDecl *P : Params) {
    if (P->getDefaultArg()) {
      if (!First)
        First = P;
      continue;
    }
    if (First && !P->isPack()) {
      error(P->getNameLoc().isValid() ? P->getNameLoc() : P->getLoc(),
            "parameter '" + P->getName() + "' needs a default argument: an "
            "earlier one has one, and a call can only leave out arguments "
            "at the end");
      return false;
    }
  }
  return true;
}

ParamDecl *Parser::parseParam() {
  if (cur().is(tok::l_square) && peek().is(tok::l_square)) {
    error(peek(2).getLocation(),
          peek(2).getText() == "maybe_unused"
              ? "a parameter that is not used has no name: leave the name out"
              : "a parameter has no attributes");
    skipBalanced();
  }
  // "int32_t next(constexpr int32_t x)": as in C++, an error; the
  // parameter is declared all the same.
  rejectMemberSpecifiers("a parameter");
  if (cur().isOneOf(tok::kw_constexpr, tok::kw_consteval, tok::kw_constinit,
                    tok::kw_static)) {
    errorAtCur("a parameter cannot be '" + cur().getText() +
               "': it is made at each call, with the value the call gives it");
    consume();
  }
  // "this S& self"
  bool IsObject = cur().is(tok::kw_this);
  if (IsObject) {
    if (!ObjectParamAllowed)
      errorAtCur("'this' in front of a parameter makes it the object a member "
                 "function or a lambda is called on, so it is only for the "
                 "first parameter of one of those");
    else
      ObjectParamSeen = true;
    consume();
  }
  ObjectParamAllowed = false;
  llvm::SMLoc Start = cur().getLocation();
  size_t Mark = PackUses.size();
  // "auto x", "const auto& x", "Key auto x", "const ds::Key auto& x": the
  // type is a template parameter of the function, which has to satisfy
  // the concept if there is one.
  unsigned Const = cur().is(tok::kw_const);
  unsigned Concept = conceptNameLength(Const);
  if (Concept != 0 && peek(Const + Concept).isNot(tok::kw_auto))
    Concept = 0;
  bool IsAuto = Concept != 0 || peek(Const).is(tok::kw_auto);
  InventedParam Invented{};
  if (IsAuto) {
    if (NoAutoParams) {
      errorAtCur(NoAutoParams);
      return nullptr;
    }
    Invented.Name = Ctx.copyString(
        "auto:" + std::to_string(InventedParams.size() + 1));
    AutoIsConst = false;
    if (Concept != 0) {
      if (Const)
        consume();
      AutoIsConst = Const;
      ConceptName C;
      if (!parseConceptName(C))
        return nullptr;
      Invented.Constraint = makeConceptCheck(C, Invented.Name);
    }
    AutoName = Invented.Name;
  }
  // "f(struct S { ... } s)"
  if (cur().isOneOf(tok::kw_struct, tok::kw_class, tok::kw_union,
                    tok::kw_enum)) {
    unsigned Brace = 1;
    while (peek(Brace).isNot(tok::eof) &&
           !peek(Brace).isOneOf(tok::l_brace, tok::l_paren, tok::r_paren,
                                tok::comma, tok::semi))
      ++Brace;
    if (peek(Brace).is(tok::l_brace)) {
      errorAtCur("a type cannot be defined in the type of a parameter; define "
                 "it on its own, in front of the function");
      for (; Brace != 0; --Brace)
        consume();
      skipBalanced();
      return nullptr;
    }
  }
  TypeRepr *Type = parseTypeId();
  AutoName = {};
  if (!Type)
    return nullptr;
  // "int32_t(*)(int32_t) f" is not C++: the name goes inside, and there
  // the type needs one of its own in Kern.
  if (Tokens[Index - 1].is(tok::r_paren) && cur().is(tok::identifier) &&
      isFunctionPointer(Type)) {
    errorAtCur("give the function pointer type a name to declare '" +
               cur().getText() + "' with it: 'using Fn = R(*)(Args...);', "
               "then 'Fn " + cur().getText() + "'");
    return nullptr;
  }
  if (IsAuto) {
    Invented.IsPack = cur().is(tok::ellipsis);
    if (Invented.IsPack && Invented.Constraint) {
      // "C auto... xs": each of them satisfies C.
      Invented.Constraint = makeForEach(Invented.Constraint, Invented.Name);
    }
    InventedParams.push_back(Invented);
  }

  // "Ts... args": a parameter for each element of the pack Ts.
  bool IsPack = cur().is(tok::ellipsis);
  llvm::ArrayRef<llvm::StringRef> Packs;
  if (IsPack) {
    Packs = IsAuto ? Ctx.copyArray<llvm::StringRef>(Invented.Name)
                   : takePackUses(Mark);
    if (IsObject) {
      errorAtCur("the object a function is called on is one parameter, not a "
                 "pack");
      return nullptr;
    }
    if (Packs.empty()) {
      errorAtCur("a parameter pack has a type that names a template "
                 "parameter pack, as in 'template<typename... Ts>' and "
                 "'Ts... args'");
      return nullptr;
    }
    consume();
  }

  llvm::StringRef Name;
  llvm::SMLoc NameLoc = cur().getLocation();
  if (cur().is(tok::identifier))
    Name = consume().getText();
  PackUses.resize(std::min(Mark, PackUses.size()));

  if (Name.empty() && !Invented.Name.empty() &&
      rejectBinding("a parameter cannot be a structured binding; give it a "
                    "name, and take it apart in the function with 'const "
                    "auto& [a, b] = p;'"))
    return nullptr;
  if (cur().is(tok::l_square)) {
    errorAtCur("C array parameters are not part of Kern; pass a pointer or a "
               "'std::span'");
    return nullptr;
  }
  if (cur().is(tok::l_paren)) {
    rejectDeclarator();
    return nullptr;
  }
  // "int32_t base = 10": the value when a call leaves the argument out.
  // It is evaluated at each such call, in the module that makes it.
  Expr *Default = nullptr;
  if (cur().is(tok::equal)) {
    if (IsPack) {
      errorAtCur("a parameter pack cannot have a default argument");
      return nullptr;
    }
    if (IsObject) {
      errorAtCur("the object a function is called on has no default "
                 "argument: every call gives it");
      return nullptr;
    }
    consume();
    size_t Begin = Index;
    Default = cur().is(tok::l_brace) ? parseBracedList() : parseExpression();
    if (!Default)
      return nullptr;
    noteTravellingNames(Begin);
  }
  rejectTemplateParamName(Name, NameLoc);
  auto *P = Ctx.create<ParamDecl>(Type, Name, NameLoc, rangeFrom(Start));
  if (Default) {
    P->setDefaultArg(Default);
  }
  if (IsPack) {
    P->setPack(Packs);
    if (!Name.empty())
      PackNames.push_back(Name);
  }
  if (!Name.empty())
    LocalNames.push_back(Name);
  return P;
}

// var-decl:
//   'static'? ('constinit' | 'constexpr')? type name initializer ';'
VarDecl *Parser::parseVarDecl(bool InForInit) {
  orderSpecifiers();
  rejectMemberSpecifiers("a variable in a function");
  llvm::SMLoc Start = cur().getLocation();

  // "static T x = f();": one object, initialized the first time control
  // gets here (spec §3.3).
  bool IsStatic = tryConsume(tok::kw_static);
  if (cur().is(tok::kw_union) && peek().is(tok::l_brace)) {
    errorAtCur("a union without a name cannot be 'static'; give it a name "
               "and declare a static variable of it");
    return nullptr;
  }
  bool IsConstinit = false;
  if (cur().is(tok::kw_constinit)) {
    // Without 'static', reported, and the variable is declared all the
    // same, so that its uses are not errors too.
    if (!IsStatic)
      errorAtCur("'constinit' is for a variable that is not made each time "
                 "its declaration runs: write 'static constinit' in a "
                 "function");
    consume();
    IsConstinit = IsStatic;
  }
  if (IsConstinit && cur().is(tok::kw_constexpr)) {
    errorAtCur("a declaration is 'constexpr', a constant, or 'constinit', a "
               "variable, not both");
    return nullptr;
  }
  bool IsConstexpr = tryConsume(tok::kw_constexpr) || tryConsumeConsteval();
  rejectConstevalVariable();

  TypeRepr *Type = parseType(/*NeedsTypename=*/true);
  if (!Type)
    return nullptr;

  if (cur().is(tok::l_paren)) {
    Token Name = rejectDeclarator();
    if (Name.isNot(tok::identifier))
      return nullptr;
    return invalidVar(parseVarDeclAfterName(Start, IsConstexpr, nullptr, Name,
                                            InForInit, IsStatic));
  }
  if (tok::isKeyword(cur().getKind())) {
    // "int32_t import = 0;": C++ names that are Kern keywords (spec §1).
    // Taken as the name, so that the rest of the declaration is checked.
    errorAtCur("'" + cur().getText() +
               "' is a keyword in Kern; it cannot name a variable");
  } else if (cur().is(tok::l_square) && isBindingList()) {
    return parseBinding(Start, Type, InForInit, IsStatic, IsConstexpr,
                        IsConstinit);
  } else if (rejectArrayAfterType()) {
    if (cur().isNot(tok::identifier))
      return nullptr;
    Token Name = consume();
    return invalidVar(parseVarDeclAfterName(Start, IsConstexpr, nullptr, Name,
                                            InForInit, IsStatic));
  } else if (cur().isNot(tok::identifier)) {
    errorAtCur("expected a variable name after the type");
    return nullptr;
  }
  Token Name = consume();
  // "int32_t A::f() { ... }"
  if (cur().is(tok::coloncolon)) {
    error(Name.getLocation(), "a member of '" + Name.getText() +
                                  "' cannot be "
                                  "declared or defined inside a function");
    return nullptr;
  }
  VarDecl *V = parseVarDeclAfterName(Start, IsConstexpr, Type, Name, InForInit,
                                     IsStatic);
  if (V && IsStatic)
    V->setStaticLocal();
  if (V && IsConstinit)
    V->setConstinit();
  if (V) {
    rejectTemplateParamName(V->getName(), V->getNameLoc());
    noteLocalName(V->getName());
  }
  return V;
}

bool Parser::isBindingList() const {
  // "int32_t [N] a": the name comes after the brackets.
  unsigned Depth = 0;
  for (unsigned I = 0;; ++I) {
    const Token &T = peek(I);
    if (T.isOneOf(tok::eof, tok::semi, tok::l_brace, tok::r_brace))
      return false;
    if (T.is(tok::l_square))
      ++Depth;
    else if (T.is(tok::r_square) && --Depth == 0)
      return peek(I + 1).isOneOf(tok::equal, tok::l_brace, tok::l_paren,
                                 tok::colon, tok::semi, tok::comma,
                                 tok::r_paren) &&
             !peek(1).isOneOf(tok::integer_literal, tok::l_square);
  }
}

bool Parser::parseBindingNames(llvm::SmallVectorImpl<Token> &Names,
                               Token &All) {
  Token Open = consume(); // '['
  if (cur().is(tok::r_square)) {
    errorAtCur("a structured binding names at least one member");
    return false;
  }
  while (true) {
    if (cur().is(tok::ellipsis)) {
      errorAtCur("a structured binding names each member; a pack of names "
                 "is not part of Kern");
      return false;
    }
    if (tok::isKeyword(cur().getKind())) {
      errorAtCur("'" + cur().getText() +
                 "' is a keyword in Kern; it cannot name a variable");
    } else if (cur().isNot(tok::identifier)) {
      errorAtCur("expected a name for a member");
      return false;
    }
    Names.push_back(consume());
    if (cur().is(tok::l_square) && peek().is(tok::l_square)) {
      errorAtCur("a name of a structured binding cannot have an attribute");
      skipBalanced();
    }
    if (!tryConsume(tok::comma))
      break;
  }
  if (cur().isNot(tok::r_square)) {
    errorAtCur("expected ',' or ']' after the name of a member");
    return false;
  }
  Token Close = consume();
  const char *Begin = Open.getText().begin();
  All = Token(tok::identifier,
              llvm::StringRef(Begin, Close.getText().end() - Begin));
  return true;
}

void Parser::addBindingNames(VarDecl *V, llvm::ArrayRef<Token> Names) {
  llvm::SmallVector<VarDecl *, 4> Vars;
  for (const Token &N : Names) {
    auto *Var = Ctx.create<VarDecl>(
        nullptr, N.getText(), N.getLocation(), VarDecl::InitStyle::None,
        llvm::ArrayRef<Expr *>(), /*IsConstexpr=*/false, NumLocals++,
        N.getRange());
    if (V->isStaticLocal())
      Var->setStaticLocal();
    rejectTemplateParamName(Var->getName(), Var->getNameLoc());
    noteLocalName(Var->getName());
    Vars.push_back(Var);
  }
  V->setBindings(Ctx.copyArray<VarDecl *>(Vars));
}

VarDecl *Parser::makeBinding(llvm::SMLoc Start, TypeRepr *Type,
                             const Token &All, llvm::ArrayRef<Token> Names,
                             VarDecl::InitStyle Style,
                             llvm::ArrayRef<Expr *> Args, bool Invalid) {
  auto *V = Ctx.create<VarDecl>(Type, All.getText(), All.getLocation(), Style,
                                Args, /*IsConstexpr=*/false, NumLocals++,
                                rangeFrom(Start));
  if (Invalid)
    invalidVar(V);
  addBindingNames(V, Names);
  return V;
}

// structured-binding:
//   'static'? 'const'? 'auto' ('&' | '&&')? '[' name (',' name)* ']'
//       initializer ';'
VarDecl *Parser::parseBinding(llvm::SMLoc Start, TypeRepr *Type,
                              bool InForInit, bool IsStatic, bool IsConstexpr,
                              bool IsConstinit) {
  bool Invalid = false;
  // The type is that of the whole object, and it is worked out.
  const TypeRepr *Object = Type;
  if (const auto *Ref = llvm::dyn_cast<ReferenceTypeRepr>(Object))
    Object = Ref->getReferent();
  const auto *Auto = llvm::dyn_cast<BuiltinTypeRepr>(Object);
  if (!Auto || Auto->getBuiltinKind() != BuiltinTypeKind::Auto ||
      Auto->getPlaceholderConstraint()) {
    error(Start, "a structured binding is declared 'auto', 'auto&', 'const "
                 "auto&' or 'auto&&': the names in the brackets take the "
                 "types of the members");
    Invalid = true;
  } else if (IsConstexpr || IsConstinit) {
    error(Start, llvm::Twine("a structured binding cannot be '") +
                     (IsConstexpr ? "constexpr" : "constinit") +
                     "'; declare the object '" +
                     (IsConstexpr ? "constexpr" : "static constinit") +
                     "' and bind to it with 'auto&'");
    Invalid = true;
  }
  llvm::SmallVector<Token, 4> Names;
  Token All;
  if (!parseBindingNames(Names, All))
    return nullptr;
  VarDecl *V = parseVarDeclAfterName(Start, /*IsConstexpr=*/false, Type, All,
                                     InForInit, IsStatic);
  if (!V)
    return nullptr;
  if (Invalid)
    invalidVar(V);
  if (IsStatic)
    V->setStaticLocal();
  addBindingNames(V, Names);
  return V;
}

bool Parser::rejectBinding(const char *Why) {
  if (cur().isNot(tok::l_square) || !isBindingList())
    return false;
  errorAtCur(Why);
  return true;
}

void Parser::rejectTemplateParamName(llvm::StringRef Name, llvm::SMLoc Loc) {
  if (Name.empty() ||
      (!llvm::is_contained(TemplateParams, Name) &&
       llvm::none_of(EnclosingParams,
                     [&](const TemplateParam &P) { return P.Name == Name; })))
    return;
  error(Loc, "'" + Name + "' is a parameter of the template; a declaration "
             "inside the template cannot reuse its name");
}

// initializer:
//   <empty>
//   '=' expression
//   '{' (expression (',' expression)*)? '}'
//
// These are the only forms (spec §3.2). The C++ forms that Kern bans are
// recognized here so that each gets an error saying what to write instead.
VarDecl *Parser::parseVarDeclAfterName(llvm::SMLoc Start, bool IsConstexpr,
                                       TypeRepr *Type, Token Name,
                                       bool InForInit, bool IsStatic) {
  VarDecl::InitStyle Style = VarDecl::InitStyle::None;
  llvm::SmallVector<Expr *, 2> Args;

  if (tryConsume(tok::equal)) {
    // "T x = {1, 2, 3};" (spec §3.2 ③)
    Expr *Init = cur().is(tok::l_brace) ? parseBracedList() : parseExpression();
    if (!Init)
      return nullptr;
    Style = VarDecl::InitStyle::Copy;
    Args.push_back(Init);
  } else if (tryConsume(tok::l_brace)) {
    Style = VarDecl::InitStyle::Direct;
    if (!parseInitListArgs(Args))
      return nullptr;
  } else if (cur().is(tok::l_paren)) {
    // "T f();", "T f(int32_t);", "T f(U u, V v);": C++ reads a function
    // declaration ([dcl.fct]), which Kern has only at namespace scope and
    // in classes. The name is still declared, so that its uses are quiet.
    unsigned TypeLength = typeNameLength(1);
    if (!InForInit &&
        (peek().is(tok::r_paren) ||
         (peek().is(tok::kw_const) && typeNameLength(2) != 0) ||
         (TypeLength != 0 &&
          peek(1 + TypeLength)
              .isOneOf(tok::identifier, tok::r_paren, tok::comma, tok::star,
                       tok::amp, tok::ampamp, tok::kw_const)))) {
      error(Name.getLocation(),
            "this declares a function '" + Name.getText() + "' in C++; Kern "
            "declares functions only outside of functions, so move it there" +
                (peek().is(tok::r_paren)
                     ? ", or to create a value write '" + Name.getText() +
                           "{}'"
                     : std::string()));
      skipToStmtEnd();
      return invalidVar(Ctx.create<VarDecl>(
          Type, Name.getText(), Name.getLocation(), VarDecl::InitStyle::Direct,
          llvm::ArrayRef<Expr *>(), IsConstexpr, NumLocals++,
          rangeFrom(Start)));
    }
    // "T x(args);" is where C++'s most vexing parse comes from.
    errorAtCur("'" + Name.getText() + "(...)' is not a valid initializer; "
               "write '" + Name.getText() + "{...}' or '" + Name.getText() +
               " = ...'");
    // Read as the braces were meant, so that the name is still declared
    // (VarDecl::isInvalid) and errors in the arguments are reported.
    consume();
    if (!parseCallArgs(Args))
      return nullptr;
    Style = VarDecl::InitStyle::Direct;
    if (!expect(tok::semi, "after variable declaration") && InForInit)
      return nullptr;
    return invalidVar(Ctx.create<VarDecl>(
        Type, Name.getText(), Name.getLocation(), Style,
        Ctx.copyArray<Expr *>(Args), IsConstexpr, NumLocals++,
        rangeFrom(Start)));
  } else if (cur().is(tok::l_square)) {
    errorAtCur(peek().is(tok::l_square)
                   ? "attributes go in front of the declaration"
                   : "C arrays are not part of Kern; use 'std::array<T, N>'");
    while (cur().is(tok::l_square))
      skipBalanced();
    return invalidVar(parseVarDeclAfterName(Start, IsConstexpr, Type, Name,
                                            InForInit, IsStatic));
  } else if (InForInit && cur().is(tok::colon)) {
    // "for (T x : range)": each time round x is "*<begin>" (RangeForStmt).
    if (IsConstexpr || IsStatic) {
      error(Start, "the variable of a range-based for cannot be '" +
                       llvm::Twine(IsStatic ? "static" : "constexpr") +
                       "': it is a different element each time round");
      return nullptr;
    }
    llvm::SMRange At = Name.getRange();
    Expr *Begin = Ctx.create<DeclRefExpr>("<begin>", At);
    Args.push_back(
        Ctx.create<UnaryExpr>(UnaryOp::Deref, Begin, At.Start, At));
    return Ctx.create<VarDecl>(Type, Name.getText(), Name.getLocation(),
                               VarDecl::InitStyle::Copy,
                               Ctx.copyArray<Expr *>(Args), false, NumLocals++,
                               rangeFrom(Start));
  }

  if (cur().is(tok::comma)) {
    errorAtCur("a declaration introduces exactly one name; write a separate "
               "declaration for each variable");
    return nullptr;
  }
  // A for-loop header needs its ';' to make sense of what follows; anywhere
  // else a missing ';' is reported and the declaration is kept.
  if (!expect(tok::semi, "after variable declaration") && InForInit)
    return nullptr;

  return Ctx.create<VarDecl>(Type, Name.getText(), Name.getLocation(), Style,
                             Ctx.copyArray<Expr *>(Args), IsConstexpr,
                             NumLocals++, rangeFrom(Start));
}
