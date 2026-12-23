#ifndef KERN_SEMA_CODECONTEXT_H
#define KERN_SEMA_CODECONTEXT_H

#include "ast/BodyInfo.h"
#include "ast/Decl.h"
#include "ast/Dependencies.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/iterator_range.h"
#include "llvm/Support/SMLoc.h"
#include <string>
#include <utility>
#include <vector>

namespace kern {

/// Everything Sema knows about the code it is checking right now, as
/// opposed to what it has found out about the program.
///
/// Checking one thing often leads to another that is written elsewhere: a
/// constant, a constraint, a class made from a template, a function whose
/// return type is asked for. That is checked where it is written, and
/// nothing of the code that asked may show there. So the context is
/// replaced as a whole (Sema::ContextSwitch): what is not set for the new
/// code has its default value, and a field added here cannot be forgotten
/// where the switching is done.
///
/// It comes in three parts, since some switches are for less than all:
/// what the code that asked wants, where the code is written, and the one
/// piece of running code being checked there.

/// What the code that asked wants to know, and on what terms. A
/// constraint or an alias template is part of the question, and keeps
/// these; what is checked once for good does not.
struct QuestionContext {
  /// While one is set, errors are counted in it and not reported: the
  /// question is only whether some code is valid (spec §8.7).
  struct DiagTrap {
    unsigned Errors = 0;
    /// The first error, to say why the code is not valid.
    std::string First;
    /// The first error is a name that nothing in the program has: a
    /// mistake, whatever the template arguments are.
    bool Undeclared = false;
  };
  DiagTrap *Trap = nullptr;
  /// What is reported while computing an immediate invocation: whoever
  /// asked for its value decides whether it is said (Sema::runImmediate).
  struct HeldDiag {
    enum Kind : uint8_t { Error, Warning, Note };
    Kind TheKind;
    llvm::SMLoc Loc;
    std::string Msg;
    std::vector<llvm::SMRange> Ranges;
    bool Harmless = false;
    /// The error is that the computation needs an object it does not
    /// have: a member, 'this' (Sema::computeWholeObject).
    bool NoObject = false;
  };
  std::vector<HeldDiag> *Held = nullptr;
  /// The code being checked is never run: what it calls does not count as
  /// used, so nothing is compiled because of it.
  bool Unevaluated = false;
  /// Whether a missing value would leave the trees whole: while working
  /// out the value of a constant or the condition of a static_assert,
  /// not while checking some other code that needs.
  bool ValueOnly = false;
  /// Whether the error being reported is about a missing value.
  bool ReportingValue = false;
  /// Checking the body of a function of another module only for its
  /// return type: its code is that module's, not made here.
  bool OnlyForReturnType = false;
  /// While a member alias of a class made from a template is resolved:
  /// a class it names is only named, as in C++, where that does not
  /// instantiate it, so its own aliases are not resolved with it. Else
  /// "using doubled = seq<Is..., (N + Is)...>;" inside seq would make
  /// seq of twice the length, then of four times, and so on.
  bool NamedByMemberAlias = false;
  /// How many instantiations led to the code being checked, each asked
  /// for by the one before (Sema::InstantiationDepths).
  unsigned InstantiationDepth = 0;
  /// The use set of the code being checked: that of the module, or of
  /// the instantiation or class the code belongs to.
  UseSet *CurUses = nullptr;
};

/// The names one block declares, and the scope around it. A lookup walks
/// outwards, which is all C++ shadowing needs. Namespace scope is no
/// Scope: its names live in the module, and the outermost one has nothing
/// around it.
///
/// A scope is entered where the object is made and left where it ends, so
/// the chain is always that of the C++ calls that check the code. Whoever
/// has to remember a place in it keeps a pointer to the scope.
class Scope {
public:
  explicit Scope(Scope *&Current) : Outer(Current), Current(Current) {
    Current = this;
  }
  ~Scope() { Current = Outer; }
  Scope(const Scope &) = delete;
  Scope &operator=(const Scope &) = delete;

  Scope *const Outer;
  llvm::StringMap<Decl *> Names;
  /// In the body of a statement that declares variables of its own: the
  /// outermost scope of those. The body cannot declare their names again,
  /// though it is a scope inside theirs ([basic.scope.block]/2).
  const Scope *Statement = nullptr;

private:
  Scope *&Current;
};

/// The scopes from Inner outwards, up to Around, which is not one of them.
inline auto scopesWithin(const Scope *Inner, const Scope *Around = nullptr) {
  struct Iterator {
    const Scope *At;
    const Scope &operator*() const { return *At; }
    void operator++() { At = At->Outer; }
    bool operator!=(const Iterator &Other) const { return At != Other.At; }
  };
  return llvm::make_range(Iterator{Inner}, Iterator{Around});
}

/// Where the code being checked is written: what its names mean.
struct PlaceContext {
  /// The innermost scope; null at namespace scope.
  Scope *CurScope = nullptr;
  ModuleDecl *CurModule = nullptr;
  /// The file the declaration being checked is in.
  TranslationUnit *CurFile = nullptr;
  /// The class whose member types and member function signatures are
  /// being resolved, outside of any function body.
  const RecordDecl *CurRecord = nullptr;
  /// Whether the code being checked is an instantiation of a template.
  bool InInstantiation = false;
  /// The enum whose values are being worked out: between its braces its
  /// names are integers, also when written "Flags::A".
  const EnumDecl *EnumBeingValued = nullptr;
};

/// The piece of code being checked: the body of a function, a default
/// argument, the default member initializers of a class, the value of a
/// constant. One inside another, as a lambda in a function, starts afresh
/// in the same place.
struct PieceContext {
  /// The record of the code: a function body, or the default member
  /// initializers of a class.
  BodyInfo *Body = nullptr;
  /// The function whose body is being checked.
  FunctionDecl *CurFunction = nullptr;
  /// The function whose return type, written behind its parameters, is
  /// being worked out: CurFunction is it, but its body is not checked.
  const FunctionDecl *SignatureOf = nullptr;
  /// The function a default argument of which is being checked. The
  /// parameters in front of that one are in scope there, but have no value
  /// yet ([dcl.fct.default]/9).
  const FunctionDecl *DefaultArgOf = nullptr;
  /// The scope the piece is written in, usually that of the template
  /// parameters: those inside it are its own.
  Scope *AroundPiece = nullptr;
  /// The errors there were before the statement being checked, and what
  /// had been said (Sema::buildTyped).
  unsigned ErrorsBefore = 0;
  size_t RecordBefore = 0;
  /// How many loops enclose the current statement.
  unsigned LoopDepth = 0;
  /// How many switch statements the statement being checked is inside of.
  unsigned SwitchDepth = 0;
  /// Inside an expansion (spec §8.5): which element each pack being
  /// expanded stands for. A name of one of these packs then means that
  /// element (Sema::lookup).
  llvm::SmallVector<std::pair<const PackDecl *, unsigned>, 4> PackIndices;

  /// "decltype(a + 1)" in the type of a member: the members of the class
  /// can be named, as in C++, though there is no object. The member whose
  /// type it is, DeclaringField: only those before it can.
  const RecordDecl *UnevaluatedClass = nullptr;
  const FieldDecl *DeclaringField = nullptr;
  /// The default member initializers of this class are being checked:
  /// a member named on its own and 'this' are of the object being
  /// created, as in C++ ("int32_t area = width * height;").
  const RecordDecl *DefaultInitClass = nullptr;
  /// While the value of a member or a base is checked, in a constructor or
  /// a default member initializer (Sema::EarlyUseScope): the members of
  /// this class from the one with index FirstUnmade on have no value yet,
  /// and the uses of them so far, by name or as "this->x". Those that
  /// only take the address or bind a reference are in NotReads; the rest
  /// read a member before it is made.
  const RecordDecl *MakingClass = nullptr;
  unsigned FirstUnmade = 0;
  llvm::SmallVector<std::pair<const Expr *, const FieldDecl *>, 2> EarlyUses;
  llvm::SmallPtrSet<const Expr *, 2> NotReads;
  /// The operand of the decltype being worked out: a call there may
  /// return a class that is not complete, as in C++.
  const Expr *DecltypeOperand = nullptr;
  /// Set while the return type of a member function defined outside its
  /// class is resolved: it is written before "Token::", so a plain name
  /// in it is not looked up among the members.
  bool BeforeClassName = false;
  /// Set while resolveOrDeduceType resolves BareFor: a class template
  /// named without arguments there is handed back, not reported.
  const TypeRepr *BareFor = nullptr;
  const TemplateDecl *BareTemplate = nullptr;
  /// The list that initializes the base in the member initializer list
  /// being checked: the one place an abstract class is created.
  const InitListExpr *BaseInit = nullptr;
  /// The member whose default value this code is.
  const FieldDecl *DefaultOf = nullptr;

  /// Outside every function, where a lambda may be written
  /// (ClosureInfo::Variable): the declaration of the constant or
  /// constinit variable LambdaVariable, or code that only runs while
  /// compiling, whose expressions CompileTimeBody holds: a static_assert
  /// at namespace or class scope, the values of an enum. Each only
  /// while Body is that one: not in a signature checked meanwhile.
  const VarDecl *LambdaVariable = nullptr;
  const BodyInfo *CompileTimeBody = nullptr;
  /// Above zero while checking code that only runs while compiling: the
  /// value of a constant, of a constexpr variable, of a name of an enum,
  /// a template argument, a static_assert. A function body checked
  /// meanwhile is not.
  unsigned CompileTimeOnly = 0;
  /// The bodies whose code being checked is in the first branch of an
  /// "if consteval" (or the second of "if !consteval"), innermost last.
  llvm::SmallVector<const BodyInfo *, 2> CompileTimeBranches;

  /// Set while the copy an immediate invocation makes is marked used: it
  /// is not done by the program.
  bool CopyComputed = false;
  /// Set while default code of DeferOwner is checked where it is
  /// written: what it computes is recorded in its BodyInfo (perUse), and
  /// DeferredImmediate is set if there is anything.
  unsigned DeferImmediates = 0;
  bool DeferredImmediate = false;
  const Decl *DeferOwner = nullptr;
  /// The use of default code that source_location reports: the outermost
  /// one, since default code used by other default code is part of the
  /// same use; a constructor starts a use of its own.
  struct UseSite {
    /// Invalid outside any use.
    llvm::SMLoc Loc;
    /// The function the use is in; for a constructor, itself.
    const FunctionDecl *Function = nullptr;
    /// Or: the constructor the compiler would write for this class, which
    /// has no declaration (a class without constructors made without a
    /// value).
    const RecordDecl *ImplicitConstructorOf = nullptr;
    /// The code that keeps the records of the use.
    BodyInfo *Root = nullptr;
  };
  UseSite CurrentSite;
  /// Set while what a constructor the compiler writes uses is marked used:
  /// the default code it uses is computed with its own body.
  bool DefaultUsesElsewhere = false;
};

struct CodeContext : QuestionContext, PlaceContext, PieceContext {};

} // namespace kern

#endif
