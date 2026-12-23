#ifndef KERN_AST_BODYINFO_H
#define KERN_AST_BODYINFO_H

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/Support/Casting.h"
#include <atomic>
#include <memory>
#include <vector>

namespace kern::hir {
class Body;
}

namespace kern {

/// What semantic analysis finds out about one expression.
struct ExprInfo {
  /// The type of the expression itself. Null for an expression that
  /// contains an error.
  QualType Ty;
  /// If not null: the value is implicitly converted to this type where it
  /// is used ("int64_t x = i;" converts i).
  QualType Converted;
  /// "IPrintable& p = shape;": the object is of a class derived from the
  /// one a reference to it is bound to, and the reference refers to this
  /// base in it, which may be elsewhere than its start (spec §5.7).
  const RecordDecl *BoundBase = nullptr;
  /// "d.B::x": the base the member is reached through, which says which
  /// of two A's in a D is meant when A has x (spec §5.7).
  const RecordDecl *NamingClass = nullptr;
  /// The declaration the expression resolves to, whichever kind of
  /// expression it is:
  ///  - a name: what it names;
  ///  - obj.name: the member, a FieldDecl, or a FunctionDecl when the
  ///    expression is the callee of a member function call;
  ///  - a call: the function being called, whichever way the callee was
  ///    written: f(x), obj.f(x), ptr->f(x), or a member function calling
  ///    another one on the same object;
  ///  - an operator applied to an object of class type: the operator
  ///    function (spec §5.6). "a != b" refers to operator== and negates its
  ///    result. Null for the built-in operators;
  ///  - T{a, b}: the constructor the values are passed to. Null when the
  ///    class is an aggregate and the values initialize its members.
  Decl *Target = nullptr;
  /// An integer literal: its value. A character literal: the code unit it
  /// stands for. sizeof, alignof or a type trait: the answer. The
  /// condition of an "if constexpr": 1 if it is true.
  uint64_t Value = 0;
  bool LValue = false;
  bool XValue = false;
  /// "T{x}" where x is itself a T and T has no constructors: the new
  /// object is a copy of x, or x itself if x is a temporary.
  bool IsCopy = false;
  /// "return local;": the variable is about to be destroyed, so where it
  /// is returned it is an rvalue, as if std::move(local) had been written.
  bool Moved = false;
  /// Checking the expression reported an error. A null type alone does not
  /// say so: it is also the type of one not checked yet.
  bool Failed = false;
  /// After errors elsewhere: checking it reported an error, or it uses
  /// something whose own errors left it without a type or a layout. It
  /// cannot be turned into KIR, and a constant it is the value of cannot
  /// be run (Sema::isSoundType).
  bool Unsound = false;
};

/// A conversion through a function of a class that nobody wrote out
/// (spec §5.2): "return x;" in a function returning expected<T, E> calls
/// the constructor of expected marked 'implicit'; "if (o)" calls
/// "operator bool". The expression is first converted as its own record
/// says, to what the function takes, and then handed to the function.
struct UserConversion;

/// What "try e" calls (spec §9). The compiler knows std::optional,
/// std::expected and std::unexpected by name and uses these members of
/// them:
///
///   bool has_value() const;
///   T& operator*();                      the value
///   E& error();                          expected only
///   unexpected(E&&), unexpected(const E&)
///   expected(unexpected<E>&&)            the function's result on failure
///   optional()                           the same for an optional: empty
struct TryInfo {
  const FunctionDecl *HasValue = nullptr;
  const FunctionDecl *Deref = nullptr;
  /// Null for an optional, like the next two.
  const FunctionDecl *Error = nullptr;
  const FunctionDecl *MakeUnexpected = nullptr;
  const FunctionDecl *FromUnexpected = nullptr;
  /// std::unexpected<E>.
  QualType UnexpectedTy;
  /// What the function returns.
  QualType ResultTy;
  /// "*o": the value where it is, inside the operand; Moves if it may be
  /// moved from there.
  QualType ValueTy;
  bool Moves = false;
};

/// "T x = {1, 2, 3};" (spec §3.2 ③): the elements are created in an
/// array of the compiler's, a std::initializer_list<Elem> is made to view
/// them, and the list constructor is called with it. Without a
/// constructor the list itself is what is initialized
/// ("std::initializer_list<int32_t> l = {1, 2};").
struct ListInit {
  const FunctionDecl *Ctor = nullptr;
  QualType ListTy;
  QualType ElemTy;
};

struct UserConversion {
  /// A constructor, called with the expression as its argument, or a
  /// conversion operator, called on it.
  const FunctionDecl *Fn = nullptr;
  /// What comes out.
  QualType Ty;
  /// If not null: what a conversion operator gives is then converted to
  /// this type, as a number or pointer is ("operator int32_t" where an
  /// int64_t is wanted).
  QualType Converted;
  /// The conversion operator returns a reference.
  bool LValue = false;
};

/// What semantic analysis finds out about a call of a memory builtin.
struct BuiltinCallInfo {
  /// The type the function works on: what is allocated, constructed or
  /// destroyed.
  QualType ObjectTy;
  /// For construct_at: the value the new object is created from, "T{...}"
  /// built from the arguments after the pointer.
  Expr *Init = nullptr;
};

/// What semantic analysis finds out about a local variable.
struct VarInfo {
  /// The type; for "auto", the deduced one. Null if the declaration is
  /// ill-formed.
  QualType Ty;
  /// For a variable of class type written "T x{a, b};" or "T x;": the
  /// expression "T{a, b}" that builds it, so that later stages see a single
  /// way of initializing an object from a list. Null otherwise: the
  /// initializer is the one that was written.
  Expr *Init = nullptr;
  /// For a static local variable: its first value, if the compiler could
  /// work it out; then nothing is done when control first gets there.
  const ConstValue *StaticInit = nullptr;
  /// For a constexpr variable that is not static: its value, worked out
  /// while compiling. The code stores it rather than computing it again.
  const ConstValue *Constant = nullptr;
  /// For a static local variable: what its storage holds (see
  /// StaticLocalRef::Object).
  QualType StaticObject;
  /// For a reference that keeps a temporary alive (extendedTemporary):
  /// the members and bases to go through, outermost first, from the
  /// temporary to the object the reference names.
  llvm::ArrayRef<const FieldDecl *> BoundPath;
  /// For a name of a structured binding: the member it stands for.
  const BindingInfo *Binding = nullptr;
};

/// What semantic analysis finds out about one entry of a constructor's
/// member initializer list.
struct MemberInitInfo {
  /// The member being initialized.
  const FieldDecl *Field = nullptr;
  /// One expression of the member's type that produces its initial value,
  /// built from the values that were written.
  Expr *Init = nullptr;
  /// Which entry of the list as written this is. "elems{vs}..." is one
  /// entry that gives several of these.
  unsigned Written = 0;
};

/// The result of checking one piece of code: the body of a function, or the
/// default member initializers of a class.
///
/// The syntax tree is only read by semantic analysis. Everything that is
/// found out about it - the type of each expression, which declaration a
/// name refers to, where a value is converted - is recorded here, beside
/// the tree. That is what lets one tree be checked more than once: a
/// template is a single tree, and each instantiation is one more BodyInfo
/// for it.
///
/// Expressions are numbered as they are parsed, so those of one function
/// have consecutive numbers and their records are a plain array.
/// Something default code (a default argument, a default member
/// initializer) computes where it is used, recorded where it is written
/// (Sema::useDefault).
struct UseComputation {
  enum Kind : uint8_t {
    Call,          // E calls immediate function Fn, for a value of type T
    Conversion,    // E is converted by immediate function Fn, to a T
    Builtin,       // E is a consteval builtin, BuiltinName, giving a T
    CopyOf,        // E is copied to a T by immediate constructor Fn
    DefaultObject, // an object of class R is made by its immediate
                   // default constructor Fn
    Copy,          // an object is copied or moved (Assign: assigned) by
                   // immediate Fn, which cannot be done in the program
    Name,          // E names immediate function Fn other than to call it
    Default,       // default code Used, of function Fn or of class R, is
                   // used at Loc by this code (Fresh: a constructor's own)
  };
  Kind TheKind = Call;
  /// The parameter or member whose default code this is about.
  const class Decl *Owner = nullptr;
  const class Expr *E = nullptr;
  const class FunctionDecl *Fn = nullptr;
  QualType T;
  const class RecordDecl *R = nullptr;
  const class Decl *Used = nullptr;
  llvm::SMLoc Loc;
  bool Fresh = false;
  bool Assign = false;
  llvm::StringRef BuiltinName;
};

class BodyInfo {
public:
  /// The expressions numbered First to First + Count - 1 are those written
  /// in the code this is about. Others can be recorded too: semantic
  /// analysis creates a few expressions of its own.
  /// NumLocals is the number of local variables declared in it.
  BodyInfo(uint32_t First, uint32_t Count, unsigned NumLocals = 0)
      : First(First), Serial(nextSerial()), Dense(Count), Vars(NumLocals) {}

  BodyInfo() : First(0), Serial(nextSerial()) {}
  /// A number no other record, and no other use of this one (reset), has:
  /// what is kept about the code it records is kept by this number.
  uint64_t serial() const { return Serial; }
  /// Empties the record and makes it ready for another piece of code. The
  /// memory is kept: semantic analysis uses one record for all function
  /// bodies, one after the other.
  void reset(uint32_t FirstExpr, uint32_t Count, unsigned NumLocals) {
    First = FirstExpr;
    Serial = nextSerial();
    Dense.assign(Count, ExprInfo());
    Vars.assign(NumLocals, VarInfo());
    Enclosing = nullptr;
    Overlay = false;
    Extra.clear();
    Strings.clear();
    Builtins.clear();
    MemberInits.clear();
    Expansions.clear();
    UserConvs.clear();
    Tries.clear();
    Lists.clear();
    ArrowChains.clear();
    Immediates.clear();
    ConvertedImmediates.clear();
    DefaultValues.clear();
    UsedDefaults.clear();
    PerUse.clear();
    Typed.reset();
  }

  /// Whether the expression is written in the code this is about.
  bool contains(const Expr *E) const {
    return E->getId() - First < Dense.size() ||
           (Overlay && Enclosing->contains(E));
  }
  ExprInfo &get(const Expr *E) {
    uint32_t Index = E->getId() - First;
    return Index < Dense.size() ? Dense[Index] : Extra[E->getId()];
  }
  const ExprInfo &get(const Expr *E) const {
    return const_cast<BodyInfo *>(this)->get(E);
  }

  //===--- As the expression is used --------------------------------------===//
  //
  // An implicit conversion is part of how the surrounding code sees an
  // expression: "i" in "int64_t x = i;" is an int64_t value there, not an
  // int32_t object.

  /// Null for an expression that contains an error.
  QualType typeOf(const Expr *E) const {
    if (const UserConversion *C = userConversionOf(E))
      return C->Converted ? C->Converted : C->Ty;
    const ExprInfo &I = get(E);
    return I.Converted ? I.Converted : I.Ty;
  }
  /// The type of the expression itself, before any conversion.
  QualType ownTypeOf(const Expr *E) const { return get(E).Ty; }
  /// Whether the expression names an object (a variable, *p, p[i]) rather
  /// than producing a temporary value.
  bool isLValue(const Expr *E) const {
    if (const UserConversion *C = userConversionOf(E))
      return C->LValue;
    const ExprInfo &I = get(E);
    return I.LValue && !I.Converted && !I.Moved;
  }
  /// Whether the expression is an rvalue that nevertheless refers to an
  /// existing object: std::move(x), a call returning T&&, a member of a
  /// temporary. To the programmer it is simply an rvalue (spec §4.4); the
  /// compiler has to know that the object is already there, so that it
  /// moves from it instead of building a new one.
  bool isXValue(const Expr *E) const {
    if (userConversionOf(E))
      return false;
    const ExprInfo &I = get(E);
    return (I.XValue || I.Moved) && !I.Converted;
  }
  /// Whether the expression refers to an object that has an address.
  bool isGLValue(const Expr *E) const { return isLValue(E) || isXValue(E); }
  /// A reference initialized with E keeps a temporary alive for as long
  /// as it lives ([class.temporary]/6): the whole object, also when the
  /// reference names only a member or base of it ("const T& r = f().m;",
  /// "const Base& r = Derived{};"). Returns the expression that makes that
  /// temporary, or null if E names an object that lives on its own.
  /// See forEachBranchTemporary for the ones only '?:' decides about.
  const Expr *extendedTemporary(const Expr *E) const {
    if (const auto *M = llvm::dyn_cast<MemberExpr>(E);
        M && !M->isArrow() && !get(E).Converted && !userConversionOf(E) &&
        llvm::isa_and_nonnull<FieldDecl>(get(E).Target)) {
      // What a reference member is bound to is not part of the object.
      QualType Member = llvm::cast<FieldDecl>(get(E).Target)->getType();
      if (Member && Member->isReference())
        return nullptr;
      if (const Expr *Temp = extendedTemporary(M->getBase()))
        return Temp;
    }
    // "static_cast<T&&>(f())" names the temporary, or a base of it.
    if (const auto *C = llvm::dyn_cast<CastExpr>(E); C && isGLValue(E))
      return extendedTemporary(C->getOperand());
    // "(f().m)"
    if (const auto *P = llvm::dyn_cast<ParenExpr>(E); P && isGLValue(E))
      return extendedTemporary(P->getInner());
    return isGLValue(E) ? nullptr : E;
  }
  /// "T&& r = c ? f() : std::move(x);": a temporary that lives as long as r
  /// if its branch is the one chosen. Calls Found with each expression that
  /// makes such a temporary in E, what a reference is bound to.
  void forEachBranchTemporary(
      const Expr *E, llvm::function_ref<void(const Expr *)> Found) const;
  /// Some temporary a reference bound to E keeps alive, or null.
  const Expr *anyExtendedTemporary(const Expr *E) const {
    const Expr *Temp = extendedTemporary(E);
    if (!Temp)
      forEachBranchTemporary(E, [&](const Expr *T) { Temp = Temp ? Temp : T; });
    return Temp;
  }
  /// "S s{f()};" where f() gives a temporary that a reference member of s,
  /// or of a member of s, is bound to: the temporary lives as long as s
  /// does ([class.temporary]/6). Calls Found with each expression that
  /// makes such a temporary in E, the initializer of an object. Only a
  /// list that gives the members their values does this, not a constructor.
  void forEachExtendedByMember(
      const Expr *E, llvm::function_ref<void(const Expr *)> Found) const;

  //===--- Conversions through a function ---------------------------------===//

  /// The function E is handed to where it is used, or null.
  const UserConversion *userConversionOf(const Expr *E) const {
    if (UserConvs.empty() || E == Unconverted)
      return nullptr;
    auto It = UserConvs.find(E->getId());
    return It == UserConvs.end() ? nullptr : &It->second;
  }
  void setUserConversion(const Expr *E, UserConversion C) {
    UserConvs[E->getId()] = C;
  }
  const ListInit *listInitOf(const Expr *E) const {
    auto It = Lists.find(E->getId());
    return It == Lists.end() ? nullptr : &It->second;
  }
  void setListInit(const Expr *E, const ListInit &L) { Lists[E->getId()] = L; }
  /// "p->m" where the 'operator->' of p gives not a pointer but another
  /// object with one: the operators to call after the first, which is
  /// recorded as a conversion of p. The last gives a pointer.
  llvm::ArrayRef<const FunctionDecl *> arrowChainOf(const MemberExpr *E) const {
    return ArrowChains.lookup(E->getId());
  }
  void setArrowChain(const MemberExpr *E,
                     llvm::ArrayRef<const FunctionDecl *> Chain) {
    ArrowChains[E->getId()] = Chain;
  }

  //===--- Immediate invocations (spec §10) -------------------------------===//

  /// E calls a consteval function outside code that only runs while
  /// compiling: the value the call was computed to, which the program
  /// uses instead of calling. For a call returning a reference, the
  /// address of the object; for a void call, Zero. Null for any other E.
  const ConstValue *immediateOf(const Expr *E) const {
    return Immediates.empty() ? nullptr : Immediates.lookup(E);
  }
  void setImmediate(const Expr *E, const ConstValue *V) { Immediates[E] = V; }
  /// The same for E's conversion function (userConversionOf), when it is
  /// consteval: the value of the whole conversion, also converted to
  /// UserConversion::Converted if that is set. Null while E is seen
  /// before its conversion.
  const ConstValue *convertedImmediateOf(const Expr *E) const {
    if (ConvertedImmediates.empty() || E == Unconverted)
      return nullptr;
    return ConvertedImmediates.lookup(E);
  }
  void setConvertedImmediate(const Expr *E, const ConstValue *V) {
    ConvertedImmediates[E] = V;
  }
  /// An object of class R made without a value, where that runs a
  /// consteval constructor (Sema::defaultInitIsImmediate): the object the
  /// code being checked gets each time.
  const ConstValue *defaultValueOf(const RecordDecl *R) const {
    return DefaultValues.empty() ? nullptr : DefaultValues.lookup(R);
  }
  void setDefaultValue(const RecordDecl *R, const ConstValue *V) {
    DefaultValues[R] = V;
  }
  /// A default argument (of ParamDecl D) or default member initializer
  /// (of FieldDecl D) computed per use (isComputedPerUse), as used by this
  /// code at Site: the outermost use, whose location std::source_location
  /// reports (Sema::checkDefaultAt). Checked again there, with its own
  /// record, which holds the values of its immediate invocations. A use
  /// in another such default, at the same site, is recorded here too.
  const BodyInfo *usedDefaultOf(llvm::SMLoc Site, const Decl *D) const {
    return UsedDefaults.empty()
               ? nullptr
               : UsedDefaults.lookup({Site.getPointer(), D});
  }
  void setUsedDefault(llvm::SMLoc Site, const Decl *D, const BodyInfo *I) {
    UsedDefaults[{Site.getPointer(), D}] = I;
  }
  /// For default code where it is written: what it computes where it is
  /// used, in order.
  llvm::ArrayRef<UseComputation> perUse() const { return PerUse; }
  void addPerUse(const UseComputation &C) { PerUse.push_back(C); }
  /// An immediate invocation of Owner's code spanning Range is computed as
  /// a whole: what is inside it is part of that.
  void coverPerUse(const Decl *Owner, llvm::SMRange Range) {
    llvm::erase_if(PerUse, [&](const UseComputation &C) {
      const char *At = C.Loc.getPointer();
      return C.Owner == Owner && Range.Start.getPointer() <= At &&
             At <= Range.End.getPointer();
    });
  }
  void clearPerUse() { PerUse.clear(); }
  const TryInfo &tryOf(const Expr *E) const {
    return Tries.find(E->getId())->second;
  }
  void setTry(const Expr *E, const TryInfo &T) { Tries[E->getId()] = T; }
  /// For as long as it lives, E is seen as it is before it is handed to
  /// its conversion function: that is how the argument of that function
  /// is looked at.
  class BeforeConversion {
  public:
    BeforeConversion(const BodyInfo &Info, const Expr *E)
        : Info(Info), Outer(Info.Unconverted) {
      Info.Unconverted = E;
    }
    ~BeforeConversion() { Info.Unconverted = Outer; }

  private:
    const BodyInfo &Info;
    const Expr *Outer;
  };

  //===--- Recording ------------------------------------------------------===//

  void setType(const Expr *E, QualType T, bool IsLValue = false) {
    ExprInfo &I = get(E);
    I.Ty = T;
    I.LValue = IsLValue;
    I.XValue = false;
  }
  void setXValue(const Expr *E) {
    ExprInfo &I = get(E);
    I.LValue = false;
    I.XValue = true;
  }
  /// Copies type and value category from another expression.
  void setTypeFrom(const Expr *E, const Expr *Other) {
    QualType T = typeOf(Other);
    bool L = isLValue(Other), X = isXValue(Other);
    ExprInfo &I = get(E);
    I.Ty = T;
    I.LValue = L;
    I.XValue = X;
  }

  //===--- What an expression resolves to ---------------------------------===//

  Decl *declOf(const DeclRefExpr *E) const { return get(E).Target; }
  const Decl *memberOf(const MemberExpr *E) const { return get(E).Target; }
  FunctionDecl *calleeOf(const CallExpr *E) const {
    return llvm::cast_or_null<FunctionDecl>(get(E).Target);
  }
  /// Whether E names a function, "f" or "*fp", rather than computing a
  /// pointer to one. Either way its value is the pointer; only '&' tells
  /// them apart.
  bool designatesFunction(const Expr *E) const {
    while (const auto *P = llvm::dyn_cast<ParenExpr>(E))
      E = P->getInner();
    if (const auto *R = llvm::dyn_cast<DeclRefExpr>(E))
      return llvm::isa_and_present<FunctionDecl>(declOf(R));
    // "S::f" and "o.f", a static member function.
    if (llvm::isa<EnumeratorExpr, MemberExpr>(E))
      return llvm::isa_and_present<FunctionDecl>(get(E).Target);
    if (const auto *U = llvm::dyn_cast<UnaryExpr>(E))
      return U->getOp() == UnaryOp::Deref && typeOf(U->getOperand()) &&
             typeOf(U->getOperand())->isFunctionPointer();
    return false;
  }
  /// The operator function an expression calls, if it is an operator
  /// applied to an object of class type; null otherwise.
  const FunctionDecl *operatorOf(const Expr *E) const {
    if (!llvm::isa<UnaryExpr>(E) && !llvm::isa<BinaryExpr>(E) &&
        !llvm::isa<SubscriptExpr>(E))
      return nullptr;
    return llvm::cast_or_null<FunctionDecl>(get(E).Target);
  }
  const FunctionDecl *constructorOf(const InitListExpr *E) const {
    return llvm::cast_or_null<FunctionDecl>(get(E).Target);
  }
  bool isCopy(const InitListExpr *E) const { return get(E).IsCopy; }
  uint64_t valueOf(const IntegerLiteral *E) const { return get(E).Value; }
  uint8_t valueOf(const CharLiteral *E) const {
    return static_cast<uint8_t>(get(E).Value);
  }
  uint64_t valueOf(const TypeTraitExpr *E) const { return get(E).Value; }
  /// Whether a requires-expression holds, or a concept for the arguments
  /// it is named with ("Hashable<T>").
  bool isSatisfied(const Expr *E) const { return get(E).Value != 0; }
  /// Which branch of an "if constexpr" becomes code.
  bool takesThen(const IfStmt *If) const {
    return get(If->getCond()).Value != 0;
  }
  /// The bytes of the string with escapes decoded and without a terminating
  /// NUL.
  llvm::StringRef bytesOf(const StringLiteral *E) const {
    return Strings.lookup(E->getId());
  }
  BuiltinCallInfo builtinOf(const BuiltinCallExpr *E) const {
    return Builtins.lookup(E->getId());
  }

  void setTarget(const Expr *E, const Decl *D) {
    get(E).Target = const_cast<Decl *>(D);
  }
  void setValue(const Expr *E, uint64_t V) { get(E).Value = V; }
  /// The value of "case E:", as a value of the type switched on: its low
  /// bits, the rest zero. Kept apart from setValue, which an expression
  /// that is a literal already uses for the value in its own type.
  void setCaseValue(const Expr *E, uint64_t V) { CaseValues[E] = V; }
  uint64_t caseValueOf(const Expr *E) const { return CaseValues.lookup(E); }
  /// A switch on an enum, without 'default', that has a case for every
  /// name. A value that is none of the names stops the program there.
  void setExhaustive(const Stmt *S) { Exhaustive.insert(S); }
  bool isExhaustive(const Stmt *S) const { return Exhaustive.count(S); }
  void setImplicitMove(const Expr *E) { get(E).Moved = true; }
  void setCopy(const InitListExpr *E) { get(E).IsCopy = true; }
  void setBytes(const StringLiteral *E, llvm::StringRef Bytes) {
    Strings[E->getId()] = Bytes;
  }
  BuiltinCallInfo &builtin(const BuiltinCallExpr *E) {
    return Builtins[E->getId()];
  }

  //===--- Parameter packs ------------------------------------------------===//

  /// The arguments of a call or of T{...}: Written, unless one of them is
  /// an expansion, "f(args...)"; then the list with the elements in its
  /// place.
  llvm::ArrayRef<Expr *> argsOf(const Expr *E,
                                llvm::ArrayRef<Expr *> Written) const {
    auto It = Expansions.find(E);
    return It == Expansions.end() ? Written : It->second;
  }
  /// What a fold stands for. With an operator: the one expression it was
  /// written out as. With a comma: its elements, in order.
  llvm::ArrayRef<Expr *> expansionOf(const Expr *E) const {
    return Expansions.lookup(E);
  }
  bool hasExpansion(const Expr *E) const { return Expansions.count(E); }
  /// What a cast converts: the operand, or, for "static_cast<S>(x)" with S a
  /// class, the "S(x)" it stands for.
  const Expr *operandOf(const CastExpr *E) const {
    return hasExpansion(E) ? expansionOf(E)[0] : E->getOperand();
  }
  void setExpansion(const Expr *E, llvm::ArrayRef<Expr *> Elements) {
    Expansions[E] = Elements;
  }
  /// The arguments of a call to "f(this S& self, ...)", with the object in
  /// front of those that are written.
  void setArgsWithObject(const Expr *E, llvm::ArrayRef<Expr *> Args) {
    Expansions[E] = Args;
    WithObject.insert(E);
  }
  /// Takes the object out again, for a call that is checked once more.
  bool hasObjectArg(const Expr *E) const { return WithObject.count(E); }
  void dropObjectArg(const Expr *E) {
    if (WithObject.erase(E))
      Expansions[E] = Expansions[E].drop_front();
  }

  //===--- Declarations inside the code -----------------------------------===//

  VarInfo &var(const VarDecl *V) {
    return Enclosing ? Enclosing->var(V) : Vars[V->getIndex()];
  }
  const VarInfo &var(const VarDecl *V) const {
    return Enclosing ? Enclosing->var(V) : Vars[V->getIndex()];
  }
  /// The record of one element of a pack expansion keeps what is found
  /// out about its expressions, but the variables are those of the code
  /// around the expansion: their records are in Outer.
  void setEnclosing(BodyInfo *Outer) { Enclosing = Outer; }
  /// This record stands in for Outer, for the few expressions it has.
  void setOverlay(BodyInfo *Outer) {
    Enclosing = Outer;
    Overlay = true;
  }
  /// The record of the function or initializer this one is a part of.
  BodyInfo *whole() { return Enclosing ? Enclosing->whole() : this; }
  const BodyInfo *whole() const {
    return Enclosing ? Enclosing->whole() : this;
  }
  /// The typed trees of the body (hir/Hir.h), while the pilot runs.
  std::shared_ptr<hir::Body> Typed;
  /// A constant at namespace scope is not a variable of this code: its
  /// type is kept with it.
  QualType typeOf(const VarDecl *V) const {
    return V->isGlobal() ? V->getType() : var(V).Ty;
  }

  /// The entries of the member initializer list of a constructor, in the
  /// order they are written.
  llvm::ArrayRef<MemberInitInfo> getMemberInits() const { return MemberInits; }
  void addMemberInit(const FieldDecl *Field, Expr *Init, unsigned Written) {
    MemberInits.push_back({Field, Init, Written});
  }

private:
  uint32_t First;
  uint64_t Serial;
  // Modules are checked on several threads at once.
  static uint64_t nextSerial() {
    static std::atomic<uint64_t> Last{0};
    return Last.fetch_add(1, std::memory_order_relaxed) + 1;
  }
  std::vector<ExprInfo> Dense;
  llvm::DenseMap<uint32_t, ExprInfo> Extra;
  std::vector<VarInfo> Vars;
  BodyInfo *Enclosing = nullptr;
  bool Overlay = false;
  std::vector<MemberInitInfo> MemberInits;
  // Kept apart because few expressions are of these kinds.
  llvm::DenseMap<uint32_t, llvm::StringRef> Strings;
  llvm::DenseMap<uint32_t, BuiltinCallInfo> Builtins;
  llvm::DenseMap<const Expr *, uint64_t> CaseValues;
  llvm::DenseSet<const Stmt *> Exhaustive;
  llvm::DenseMap<const Expr *, llvm::ArrayRef<Expr *>> Expansions;
  llvm::DenseSet<const Expr *> WithObject;
  llvm::DenseMap<uint32_t, UserConversion> UserConvs;
  llvm::DenseMap<uint32_t, TryInfo> Tries;
  llvm::DenseMap<uint32_t, ListInit> Lists;
  llvm::DenseMap<uint32_t, llvm::ArrayRef<const FunctionDecl *>> ArrowChains;
  llvm::DenseMap<const Expr *, const ConstValue *> Immediates;
  llvm::DenseMap<const Expr *, const ConstValue *> ConvertedImmediates;
  llvm::DenseMap<const RecordDecl *, const ConstValue *> DefaultValues;
  llvm::DenseMap<std::pair<const char *, const Decl *>, const BodyInfo *>
      UsedDefaults;
  std::vector<UseComputation> PerUse;
  mutable const Expr *Unconverted = nullptr;
};

} // namespace kern

#endif
