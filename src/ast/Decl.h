#ifndef KERN_AST_DECL_H
#define KERN_AST_DECL_H

#include "ast/ASTContext.h"
#include "ast/Type.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kern {

class ASTContext;
namespace hir {
class Body;
}
class CompoundStmt;
class AliasDecl;
class EnumDecl;
class Expr;
class FieldDecl;
class ModuleDecl;
class UsingDecl;
class RecordDecl;
class StaticAssertStmt;
struct RecordLayout;
class TemplateDecl;
class TranslationUnit;
class TypeRepr;

/// What is worked out about a declaration when something first asks for it
/// (Sema::ask). Each is worked out once; asked for again meanwhile, it
/// depends on itself.
enum class Property : uint8_t {
  /// What an alias stands for, the type of a data member, the signature of
  /// a function, the type an enum is stored as.
  Type,
  /// The value of a constant and its type, the values of the names of an
  /// enum, the default argument of a parameter, the default member
  /// initializers of a class.
  Value,
  /// Of a specialization, also a partial one: which template it is for,
  /// and which arguments.
  Specialized,
  /// Of a class: the types of its data members and the signatures of its
  /// member functions.
  Members,
  /// Of a class: whether it would contain itself.
  Contents,
  /// Of a class: the classes its using-declarations name.
  Usings,
  /// Of a class: how its objects are copied, moved and destroyed, and its
  /// table of virtual functions.
  SpecialMembers,
  /// Of a class: the classes and functions it gives access to.
  FriendClasses,
  FriendFunctions,
  /// Of a function made from a template: its body, once the program uses it.
  Body,
  /// Of a comparison that is "= default": whether there is one, and what
  /// it returns.
  Comparison,
};

/// Base class of everything that introduces a name.
/// What the attributes in front of a declaration, or behind 'struct' and
/// 'enum class', say (spec §6).
struct DeclAttributes {
  /// Where the first one is written; invalid if there is none.
  llvm::SMLoc Loc;
  /// "[[nodiscard]]": a value of this type, or one this function returns,
  /// should not be thrown away.
  bool Nodiscard = false;
  /// "[[noreturn]]": a call of the function never comes back.
  bool Noreturn = false;
  /// "[[no_unique_address]]": an empty member takes no space.
  bool NoUniqueAddress = false;
  /// "[[deprecated]]": using the declaration gets a warning.
  bool Deprecated = false;
  /// "[[nodiscard("why")]]": the text between the quotes as written.
  llvm::StringRef NodiscardReason, DeprecatedReason;
};

class Decl {
public:
  enum Kind : uint8_t {
    K_Function,
    K_Param,
    K_Var,
    K_Record,
    K_Field,
    K_Template,
    K_TypeAlias,
    K_Constant,
    K_Concept,
    K_Alias,
    K_Enum,
    K_Enumerator,
    K_Pack,
    K_StaticAssert,
    K_Using
  };

  Kind getKind() const { return TheKind; }
  llvm::SMRange getRange() const { return Range; }
  llvm::SMLoc getLoc() const { return Range.Start; }

  /// Empty for an unnamed parameter.
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }
  /// Where it is written, if that is known only after it is made: a class
  /// can turn out to be made from a partial specialization.
  void setPlace(llvm::SMLoc Name, llvm::SMRange Whole) {
    NameLoc = Name;
    Range = Whole;
  }

  /// For a declaration at namespace scope: whether it was written with
  /// 'export' and can be named from other modules (spec §2.2).
  bool isExported() const { return Exported; }
  void setExported(bool E = true) { Exported = E; }
  /// The module a class or a function at namespace scope belongs to. Set
  /// by semantic analysis; null for everything else.
  const ModuleDecl *getModule() const { return Module; }
  void setModule(const ModuleDecl *M) { Module = M; }

  /// For a class or function made from a template (spec §8): the template
  /// and what its parameters stand for. Null for everything written out
  /// in the source.
  const TemplateDecl *getTemplate() const { return Template; }
  llvm::ArrayRef<TemplateArg> getTemplateArgs() const { return TemplateArgs; }
  void setTemplate(const TemplateDecl *T, llvm::ArrayRef<TemplateArg> Args) {
    Template = T;
    TemplateArgs = Args;
  }
  /// Null, as for most declarations, if it has none.
  const DeclAttributes *getAttributes() const { return Attributes; }
  void setAttributes(const DeclAttributes *A) { Attributes = A; }
  bool isNodiscard() const { return Attributes && Attributes->Nodiscard; }
  bool isNoreturn() const { return Attributes && Attributes->Noreturn; }
  bool isDeprecated() const { return Attributes && Attributes->Deprecated; }

  /// Whether P has been worked out, or is being worked out right now.
  bool isKnown(Property P) const { return Known & (1u << unsigned(P)); }
  bool isAsked(Property P) const { return Asked & (1u << unsigned(P)); }
  void setAsked(Property P) { Asked |= 1u << unsigned(P); }
  void setKnown(Property P) {
    Asked &= ~(1u << unsigned(P));
    Known |= 1u << unsigned(P);
  }

  /// For a function made from a template: whether the program uses it,
  /// which is what gets its body checked and its code generated.
  bool isUsed() const { return Used; }
  void setUsed() { Used = true; }

  /// For a function: how many local variables it declares.
  unsigned getNumLocals() const { return NumLocals; }
  void setNumLocals(unsigned N) { NumLocals = N; }
  /// The typed tree of code that others run, written in this declaration:
  /// the default argument of a parameter, the default values of the members
  /// of a class. Null until it has been checked, or if it has an error. The
  /// body of a function is not kept: it is turned into KIR at once.
  const hir::Body *getCode() const { return Code; }
  void setCode(const hir::Body *B) { Code = B; }

protected:
  Decl(Kind K, llvm::StringRef Name, llvm::SMLoc NameLoc, llvm::SMRange Range)
      : TheKind(K), Range(Range), Name(Name), NameLoc(NameLoc) {}

private:
  Kind TheKind;
  bool Exported = false;
  bool Used = false;
  /// One bit for each Property.
  uint16_t Known = 0;
  uint16_t Asked = 0;
  unsigned NumLocals = 0;
  const hir::Body *Code = nullptr;
  const DeclAttributes *Attributes = nullptr;
  const TemplateDecl *Template = nullptr;
  llvm::ArrayRef<TemplateArg> TemplateArgs;
  llvm::SMRange Range;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  const ModuleDecl *Module = nullptr;
};

enum class AccessSpecifier : uint8_t { Public, Protected, Private };

inline const char *getSpelling(AccessSpecifier Access) {
  switch (Access) {
  case AccessSpecifier::Public:
    return "public";
  case AccessSpecifier::Protected:
    return "protected";
  case AccessSpecifier::Private:
    return "private";
  }
  llvm_unreachable("unknown access specifier");
}

class ParamDecl : public Decl {
public:
  ParamDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
            llvm::SMRange Range)
      : Decl(K_Param, Name, NameLoc, Range), Type(Type) {}
  TypeRepr *getTypeRepr() const { return Type; }
  /// The resolved type. Set by semantic analysis.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }

  /// "Ts... args" in a template: a parameter pack (spec §8.5). It stands
  /// for one parameter for each element of the packs its type names. A
  /// function made from the template has those parameters instead, each
  /// with the type as written and its number in the pack.
  bool isPack() const { return IsPack; }
  llvm::ArrayRef<llvm::StringRef> getPacks() const { return Packs; }
  void setPack(llvm::ArrayRef<llvm::StringRef> Names) {
    IsPack = true;
    Packs = Names;
  }
  /// "int32_t base = 10": what a call that leaves the argument out
  /// passes, or null. What it means is the parameter's getCode, kept for
  /// every call. A parameter of a function made from a template shares the
  /// expression and has a meaning of its own, found out when a call first
  /// leaves the argument out.
  Expr *getDefaultArg() const { return DefaultArg; }
  void setDefaultArg(Expr *E) { DefaultArg = E; }
  /// The default argument calls an immediate function, directly or
  /// through the default arguments of a call in it: C++ (CWG2631) computes
  /// that where the argument is used, once for each call that leaves it
  /// out (Sema::checkDefaultAt).
  bool isComputedPerUse() const { return ComputedPerUse; }
  void setComputedPerUse() { ComputedPerUse = true; }

  /// For a parameter made from a pack: which element it is; -1 otherwise.
  int getPackIndex() const { return PackIndex; }
  void setPackIndex(unsigned I, llvm::ArrayRef<llvm::StringRef> Names) {
    PackIndex = I;
    Packs = Names;
  }
  static bool classof(const Decl *D) { return D->getKind() == K_Param; }

private:
  TypeRepr *Type;
  QualType Ty;
  Expr *DefaultArg = nullptr;
  llvm::ArrayRef<llvm::StringRef> Packs;
  int PackIndex = -1;
  bool IsPack = false;
  bool ComputedPerUse = false;
};

/// A variable, local or at namespace scope.
/// The value of a constant that lives in the program's data (a constexpr
/// variable at namespace scope), found at compile time.
struct ConstValue {
  enum Kind : uint8_t {
    Zero,      // every byte zero: 0, false, nullptr, a class without values
    Int,       // an integer, bool, char or enum
    Float,     // the digits as written (getFloatDigits)
    String,    // the address of byte Int64 of these bytes, with a 0
               // behind them
    Aggregate, // a class: its members in order, then for a whole object
               // its virtual bases (RecordDecl::getVirtualBases); the
               // member that is a virtual base is Zero
    Union,     // a union: member Int64 holding Members[0]; no Members if
               // it holds none
    Function,  // the address of function Fn
    Address,   // the address of a part of Var, an object that lives as
               // long as the program. Path leads to the part as the
               // interpreter's memory does: in a class, the index of a
               // member, or of a virtual base counted after the members;
               // in an array, of an element. Int64 is 1 for one past the
               // end of the part.
    Object,    // the address of a part of a constant object without a
               // name that lives as long as the program, as a String is:
               // its value is Members[0], its type ObjectType; Path and
               // Int64 as for an Address. What a consteval function can
               // give, such as the place __builtin_source_location()
               // makes, and a template parameter of a class type.
  };
  Kind TheKind = Zero;
  uint64_t Int64 = 0;
  const class FunctionDecl *Fn = nullptr;
  /// For an Address: a variable at namespace scope or of a class; with
  /// Temporary, the temporary that the constant reference Var is bound to
  /// (VarDecl::getTemporaryValue); or, with Var null, static local
  /// variable Static.
  const class VarDecl *Var = nullptr;
  bool Temporary = false;
  const struct StaticLocalRef *Static = nullptr;
  llvm::ArrayRef<uint32_t> Path;
  /// The digits of a Float, the bytes of a String.
  llvm::StringRef Digits;
  llvm::ArrayRef<const ConstValue *> Members;
  QualType ObjectType;
  /// The value of a template parameter of a class type: the symbol of the
  /// one object of the program that has it, whichever modules name it
  /// ([temp.param]/8).
  llvm::StringRef Symbol;
};

/// A template argument that is a value but not an integer, bool, char or
/// enum. ASTContext::getTemplateValue makes one for all equal values of a
/// type.
struct TemplateValue {
  /// Written in one way only: what is all zero is Zero, however it was
  /// computed, and a Float has the digits of getFloatDigits.
  const ConstValue *Value;
  /// The address of an object with that value (ConstValue::Object). In the
  /// template the parameter is that object if it is of a class type
  /// ([temp.param]/8).
  const ConstValue *Object;
  /// The value in a symbol name.
  llvm::StringRef Mangled;
};

/// The digits of a Float constant that read back as exactly F: the
/// shortest decimal that does for a number, "inf" or "-inf", and for a NaN
/// its bits, "nan:0x7ff8000000000001", so that its sign and payload are
/// kept (std::bit_cast can make any NaN).
std::string getFloatDigits(const llvm::APFloat &F);
/// The value of such digits, or of those of a literal, in format S.
llvm::APFloat parseFloatDigits(const llvm::fltSemantics &S,
                               llvm::StringRef Digits);

class VarDecl : public Decl {
public:
  /// The three ways to write an initializer (spec §3.2).
  enum class InitStyle : uint8_t {
    None,   // T x;
    Copy,   // T x = expr;
    Direct, // T x{args...};
  };

  VarDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
          InitStyle Style, llvm::ArrayRef<Expr *> InitArgs, bool IsConstexpr,
          unsigned Index, llvm::SMRange Range)
      : Decl(K_Var, Name, NameLoc, Range), Type(Type), InitArgs(InitArgs),
        Index(Index), Style(Style), IsConstexpr(IsConstexpr) {}

  TypeRepr *getTypeRepr() const { return Type; }
  InitStyle getInitStyle() const { return Style; }
  /// One expression for Copy, any number for Direct, none for None.
  llvm::ArrayRef<Expr *> getInitArgs() const { return InitArgs; }
  /// Position among the local variables of the function, in the order they
  /// are written. The variable's type is recorded under this number in the
  /// CodeRecord of the function.
  unsigned getIndex() const { return Index; }
  bool isConstexpr() const { return IsConstexpr; }
  /// "constinit T x = 0;" at namespace scope, "static constinit" in a
  /// class (spec §3.3): a variable whose first value is worked out when
  /// the program is compiled, as for a constant, but which the program
  /// can change. It is not a constant: constant expressions cannot use
  /// it.
  bool isConstinit() const { return IsConstinit; }
  void setConstinit() { IsConstinit = true; }
  /// The parser reported an error in the declaration ("Foo x = 1;" with no
  /// type Foo, "int32_t a[4];") but kept it, so that the name is declared
  /// and its uses do not each report it as undeclared. The type may be
  /// null; semantic analysis checks only the initializer.
  bool isInvalid() const { return Invalid; }
  void setInvalid() { Invalid = true; }
  /// "static T x = f();" in a function (spec §3.3): one object for the
  /// whole program (for each function made from a template), initialized
  /// the first time control passes the declaration, by one thread while
  /// any other waits, and destroyed when the program exits. Not global:
  /// it is a name of the function, and its type and first value are part
  /// of the function's body (CodeRecord::var).
  bool isStaticLocal() const { return IsStaticLocal; }
  void setStaticLocal() { IsStaticLocal = true; }
  /// The hidden variable of a range-based for that holds what is looped
  /// over: the temporaries of its initializer live as long as it does.
  bool keepsTemporaries() const { return KeepsTemporaries; }
  void setKeepsTemporaries() { KeepsTemporaries = true; }

  //===--- Structured bindings (spec §3.5) --------------------------------===//
  //
  // "auto [a, b] = e;" is one variable, which holds e or refers to it and
  // cannot be named, and a name for each of its members. The variable is
  // declared like any other; what is written in the brackets, "[a, b]",
  // stands for its name in messages. The names are variables without a
  // type or an initializer of their own: what each stands for is found
  // where the variable is checked (BindingInfo).

  /// The names of the members, for the variable.
  llvm::ArrayRef<VarDecl *> getBindings() const { return Bindings; }
  void setBindings(llvm::ArrayRef<VarDecl *> Names) {
    Bindings = Names;
    for (VarDecl *V : Names)
      V->BoundTo = this;
  }
  /// For a name: the variable it names a member of. Null for any other
  /// variable.
  const VarDecl *getBoundTo() const { return BoundTo; }

  //===--- At namespace scope (spec §3.3) ---------------------------------===//
  //
  // A constant: an object in the read-only data of the program whose
  // value the compiler works out. It is checked the first time anything
  // names it, which may be before the code of its own module is.

  bool isGlobal() const { return IsGlobal; }
  void setGlobal() {
    IsGlobal = true;
    Index = 0; // the one variable of its own CodeRecord
  }
  TranslationUnit *getFile() const { return File; }
  void setFile(TranslationUnit *TU) { File = TU; }
  /// Null if the declaration is ill-formed.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  /// Null if it has no value the compiler could work out.
  const ConstValue *getValue() const { return Value; }
  void setValue(const ConstValue *V) { Value = V; }
  /// "constexpr const T& r = T{...};": the temporary r is bound to lives
  /// as long as the program, as in C++. Its type and value; r's value is
  /// its address (ConstValue::Temporary). Null type for none.
  QualType getTemporaryType() const { return TempTy; }
  const ConstValue *getTemporaryValue() const { return TempValue; }
  void setTemporary(QualType T, const ConstValue *V) {
    TempTy = T;
    TempValue = V;
  }
  /// "static constexpr int32_t N = 4;" inside a class: the class. Such a
  /// constant is global like one at namespace scope, and named through
  /// its class. Null for every other variable.
  const RecordDecl *getParentClass() const { return ParentClass; }
  void setParentClass(const RecordDecl *R) { ParentClass = R; }
  AccessSpecifier getAccess() const { return Access; }
  void setAccess(AccessSpecifier A) { Access = A; }

  static bool classof(const Decl *D) { return D->getKind() == K_Var; }

private:
  TypeRepr *Type;
  llvm::ArrayRef<Expr *> InitArgs;
  unsigned Index;
  InitStyle Style;
  bool IsConstexpr;
  bool IsConstinit = false;
  bool Invalid = false;
  bool IsStaticLocal = false;
  bool KeepsTemporaries = false;
  bool IsGlobal = false;
  llvm::ArrayRef<VarDecl *> Bindings;
  const VarDecl *BoundTo = nullptr;
  TranslationUnit *File = nullptr;
  QualType Ty;
  const ConstValue *Value = nullptr;
  QualType TempTy;
  const ConstValue *TempValue = nullptr;
  const RecordDecl *ParentClass = nullptr;
  AccessSpecifier Access = AccessSpecifier::Public;
};

/// One entry of a constructor's member initializer list: "x{a}" in
/// "Point(int32_t a) : x{a}, y{0} { }".
struct MemberInit {
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  /// The values as written.
  llvm::ArrayRef<Expr *> Args;
  /// "T() : T{0} {}": the class's own name, so another constructor
  /// creates the object (a delegating constructor). It is then the only
  /// entry.
  bool IsDelegation = false;
  /// "Circle() : Shape{1} {}": the base class, as written. Name is then
  /// empty.
  TypeRepr *BaseType = nullptr;
  /// "elems{vs}...": one entry for each element of the member pack
  /// 'elems', with the packs named in the values standing for the same
  /// element. "Ts{vs}...": the same for the bases that BaseType names. Packs
  /// and Candidates are as in PackExpansionExpr.
  bool IsExpansion = false;
  llvm::SMLoc EllipsisLoc;
  llvm::ArrayRef<llvm::StringRef> Packs;
  llvm::ArrayRef<Expr *> Candidates;
};

class FunctionDecl : public Decl {
public:
  /// A constructor or destructor is a member function with no name of its
  /// own and no return type. Everything else about it (parameters, body,
  /// 'this', definition outside the class) works the same way, so it is the
  /// same kind of node.
  enum class FunctionKind : uint8_t { Function, Constructor, Destructor };

  FunctionDecl(TypeRepr *ReturnType, llvm::StringRef Name, llvm::SMLoc NameLoc,
               llvm::ArrayRef<ParamDecl *> Params, CompoundStmt *Body,
               bool IsExternC, bool IsVariadic, llvm::SMRange Range)
      : Decl(K_Function, Name, NameLoc, Range), ReturnType(ReturnType),
        Params(Params), Body(Body), IsExternC(IsExternC),
        IsVariadic(IsVariadic) {}

  TypeRepr *getReturnTypeRepr() const { return ReturnType; }
  /// The resolved return type. Set by semantic analysis.
  QualType getReturnType() const { return ReturnTy; }
  void setReturnType(QualType T) { ReturnTy = T; }
  llvm::ArrayRef<ParamDecl *> getParams() const { return Params; }
  /// Null for a declaration without a definition.
  CompoundStmt *getBody() const { return Body; }
  bool isExternC() const { return IsExternC; }
  /// Whether the parameter list ends in "...".
  bool isVariadic() const { return IsVariadic; }
  /// In a template: the last parameter if it is a pack, or null. A call's
  /// arguments for it give the elements of its packs; a pack before
  /// other parameters ("Ts... xs, int32_t n") takes as many as its packs
  /// have, and nothing is worked out from them.
  const ParamDecl *getParamPack() const {
    return !Params.empty() && Params.back()->isPack() ? Params.back() : nullptr;
  }
  /// Whether a parameter is a pack, wherever it is.
  bool hasParamPacks() const {
    return llvm::any_of(Params, [](const ParamDecl *P) { return P->isPack(); });
  }
  /// For a function made from a template with parameter packs: the packs
  /// as written. The function's own parameters do not show one that is
  /// empty.
  llvm::ArrayRef<const ParamDecl *> getPackPatterns() const {
    return PackPatterns;
  }
  void setPackPatterns(llvm::ArrayRef<const ParamDecl *> P) {
    PackPatterns = P;
  }

  //===--- Member functions -----------------------------------------------===//

  /// The class this function is a member of, or null for a free function.
  /// The parser sets it for a function written inside a class; semantic
  /// analysis sets it for "T C::f() { }" once it has found C.
  const RecordDecl *getParent() const { return Parent; }
  void setParent(const RecordDecl *R) { Parent = R; }
  /// A member function, which is called on an object: not a free
  /// function and not a static member.
  bool isMethod() const {
    return Parent != nullptr && !IsStatic && !IsFriend && !IsExplicitObject;
  }
  /// "friend bool operator==(const P&, const P&);" written in class P. It
  /// is not a member: it has no 'this', and member lookup does not find
  /// it. Parent is the class it is written in, whose names it sees. With
  /// a body it is a function of its own, found only through the classes
  /// of the arguments of a call (C++'s "hidden friend"); without one it
  /// names a function at namespace scope, which gets access.
  bool isFriend() const { return IsFriend; }
  void setFriend() { IsFriend = true; }
  /// "friend void f<int32_t>(int32_t);", "friend void f<>(T);": the
  /// declaration names one instance of a function template, with these
  /// arguments written.
  bool namesInstance() const { return NamesInstance; }
  llvm::ArrayRef<TypeRepr *> getInstanceArgs() const { return InstanceArgs; }
  void setInstanceArgs(llvm::ArrayRef<TypeRepr *> Args) {
    NamesInstance = true;
    InstanceArgs = Args;
  }
  /// A member function without 'this': "static T make();", or the
  /// operator() of a lambda that captures nothing, as C++23 allows
  /// ("static operator()"), so that a pointer to it is a pointer to an
  /// ordinary function.
  bool isStatic() const { return IsStatic; }
  void setStatic() { IsStatic = true; }
  /// "int32_t f(this const S& self)": a member function that takes the
  /// object it is called on as its first parameter (C++23). It has no
  /// 'this', so isMethod is false, and is called as an ordinary function
  /// is, but only on an object, so isStatic is false as well.
  bool isExplicitObject() const { return IsExplicitObject; }
  void setExplicitObject() { IsExplicitObject = true; }
  /// "operator R(*)(Args...)() const" of a lambda that captures nothing:
  /// the compiler makes it, and its code, which gives the address of the
  /// static operator().
  bool isClosureConversion() const { return ClosureCall; }
  /// That operator(). Of a generic lambda the conversion is a template,
  /// whose pattern has the operator() that is one.
  FunctionDecl *getClosureCall() const { return ClosureCall; }
  void setClosureCall(FunctionDecl *F) { ClosureCall = F; }
  /// The operator() of a lambda's closure type, or an instance of it.
  bool isInClosure() const;
  /// Whether it is a member of a class made inside a function: a lambda's
  /// closure type or a class declared there. Its code is made with that of
  /// the function, in every module that needs it.
  bool isInLocalType() const;
  /// Whether every module that uses the function makes it itself: one
  /// made from a template, or the operator() of a lambda written in one
  /// or in the value of a constant, or a constructor taken over from a base
  /// (getInheritedFrom).
  bool isMadeByUsers() const;
  /// A constructor the compiler writes the body of: the default, copy or
  /// move constructor of a class with virtual bases that declares none,
  /// or declares it "= default". Unlike those of other classes it is a
  /// function of its own: it has a version for a whole object and one
  /// for a base (spec §5.7). Also the default constructor of a class that
  /// declares none and has "using B::B;", and those it has from that.
  bool isSynthesized() const;
  /// Meaningful for member functions only.
  AccessSpecifier getAccess() const { return Access; }
  void setAccess(AccessSpecifier A) { Access = A; }
  /// Whether the function was declared "... f() const": 'this' points to a
  /// const object and the function may be called on one.
  bool isConst() const { return IsConst; }
  void setConst(bool C) { IsConst = C; }
  /// "f() &" and "f() &&": called only on an lvalue, only on an rvalue
  /// ("f() const&" on either, as a "const T&" takes both).
  enum class RefQualifier : uint8_t { None, LValue, RValue };
  RefQualifier getRefQualifier() const { return RefQual; }
  void setRefQualifier(RefQualifier Q) { RefQual = Q; }
  /// Whether the function can be called on an object of this kind. An
  /// assignment is for lvalues unless it says otherwise (spec §5.6).
  bool acceptsObject(bool IsConst, bool IsRValue) const {
    if (IsConst && !takesConstObject())
      return false;
    if (isForRValues())
      return IsRValue;
    if (IsExplicitObject || RefQual == RefQualifier::LValue ||
        getName() == "operator=")
      return !IsRValue || takesConstObject();
    return true;
  }
  /// "f() &&", or "f(this S&& self)", "f(this auto&& self)".
  bool isForRValues() const {
    return IsExplicitObject
               ? getParams()[0]->getType()->isRValueReference()
               : RefQual == RefQualifier::RValue;
  }
  /// "f() const", or "f(this const S& self)".
  bool takesConstObject() const {
    return IsExplicitObject
               ? getParams()[0]->getType().getNonReferenceType().isConst()
               : IsConst;
  }
  /// How many arguments a call has to pass: the parameters in front of
  /// the first one with a default argument. Those are written on the
  /// declaration in the class for a member function defined outside it.
  unsigned getMinArgs() const {
    llvm::ArrayRef<ParamDecl *> Ps = getCanonical()->getParams();
    for (unsigned I = 0; I != Ps.size(); ++I)
      if (Ps[I]->getDefaultArg())
        return I;
    return Ps.size();
  }
  /// Whether a call can pass exactly one argument: "T(const T&)", and
  /// also "T(const T&, int32_t n = 0)", which C++ makes the copy
  /// constructor all the same.
  bool takesOneArgument() const {
    return !Params.empty() && !Params[0]->isPack() && getMinArgs() <= 1;
  }
  /// The parameter a call that leaves out argument I takes the default
  /// argument of.
  ParamDecl *getDefaultParam(unsigned I) const {
    return getCanonical()->getParams()[I];
  }

  /// For "T C::f() { }" written outside the class: the name C. Empty
  /// otherwise.
  llvm::StringRef getQualifier() const { return Qualifier; }
  llvm::SMLoc getQualifierLoc() const { return QualifierLoc; }
  void setQualifier(llvm::StringRef Q, llvm::SMLoc Loc) {
    Qualifier = Q;
    QualifierLoc = Loc;
  }

  //===--- Constructors and destructors -----------------------------------===//

  FunctionKind getFunctionKind() const { return FnKind; }
  void setFunctionKind(FunctionKind K) { FnKind = K; }
  bool isConstructor() const { return FnKind == FunctionKind::Constructor; }
  bool isDestructor() const { return FnKind == FunctionKind::Destructor; }
  /// The member initializer list of a constructor definition.
  llvm::ArrayRef<MemberInit> getMemberInits() const { return Inits; }
  /// "T() : T{0} {}": whether another constructor creates the object.
  bool isDelegating() const {
    return !Inits.empty() && Inits[0].IsDelegation;
  }
  /// For a delegating constructor, once its body has been checked: the
  /// constructor it hands the object to. Kept on the declaration in the
  /// class (getCanonical), to find constructors that delegate in a circle.
  const FunctionDecl *getDelegateTarget() const { return DelegateTarget; }
  void setDelegateTarget(const FunctionDecl *F) { DelegateTarget = F; }
  void setMemberInits(llvm::ArrayRef<MemberInit> I) { Inits = I; }
  /// For a constructor the class has from "using B::B;": the constructor of
  /// B it stands for. The compiler writes one for each that is used
  /// (Sema::constructorFor). It has the parameters of the other one, the
  /// same declarations, and hands them on as they are; the other bases and
  /// the members get what a default constructor gives them.
  const FunctionDecl *getInheritedFrom() const { return InheritedFrom; }
  void setInheritedFrom(const FunctionDecl *F) { InheritedFrom = F; }
  /// Position among the constructors of the class, in declaration order.
  unsigned getConstructorIndex() const { return CtorIndex; }
  void setConstructorIndex(unsigned I) { CtorIndex = I; }
  /// The declaration inside the class. For "C::f() { }" written outside
  /// the class this is the declaration it defines; otherwise the function
  /// itself. Calls always refer to the canonical declaration.
  const FunctionDecl *getCanonical() const { return Canonical ? Canonical : this; }
  void setCanonical(const FunctionDecl *F) { Canonical = F; }
  /// The declaration with the body: this one if it has a body, else the
  /// later one that defines it, if semantic analysis has seen it.
  const FunctionDecl *getDefinition() const {
    if (Body)
      return this;
    return getCanonical()->Definition;
  }
  void setDefinition(const FunctionDecl *F) const { Definition = F; }
  /// Whether no other module can call this function, so that its symbol
  /// need not leave the object file of its module (spec §2.7). Set by
  /// semantic analysis on the canonical declaration.
  bool isInternal() const { return getCanonical()->Internal; }
  void setInternal(bool I = true) { Internal = I; }
  /// "= default": the function does what the compiler would generate. For
  /// a copy or move operation that is "do it member by member", which is
  /// expanded where the operation is used; there is no function to call.
  bool isDefaulted() const { return IsDefaulted; }
  void setDefaulted() { IsDefaulted = true; }
  /// "bool operator==(const P&) const = default;", or "operator<=>": a
  /// member or a friend. Unlike the special member functions it is a
  /// function like any other, with a body: a CompareStmt.
  bool isDefaultedComparison() const {
    return IsDefaulted && (getName() == "operator==" || isDefaultedOrder());
  }
  bool isDefaultedOrder() const {
    return IsDefaulted && getName() == "operator<=>";
  }
  /// The "operator==" a class gets with a defaulted "operator<=>" when it
  /// declares none ([class.compare.default]/5). Nobody wrote it, so it is
  /// no mistake if the members have no "==".
  bool isImpliedComparison() const { return IsImpliedComparison; }
  void setImpliedComparison() { IsImpliedComparison = true; }
  /// "void f(double) = delete;": the function takes part in overload
  /// resolution, and a call that chooses it is an error. Kept on the
  /// first declaration, which is the one that can say it.
  bool isDeleted() const { return getCanonical()->IsDeleted; }
  void setDeleted() { IsDeleted = true; }
  /// "void sort() requires Ordered<T>": what a member function of a class
  /// template requires of the template arguments of its class (spec
  /// §8.7). Null if nothing. For a function template, what is written
  /// here is part of the requires-clause of the template instead.
  Expr *getRequiresClause() const { return RequiresClause; }
  void setRequiresClause(Expr *E) { RequiresClause = E; }
  /// Whether the function comes from a template, as an instantiated
  /// function or as a member of an instantiated class.
  bool isInstantiated() const;
  /// Whether this is the function the program starts in: "main" in the
  /// root module.
  bool isMain() const;
  /// The module the symbol of this function is named after: its own, or
  /// for a member function the one its class is named after.
  const ModuleDecl *getOwningModule() const;
  /// For an operator function, the operator's spelling: "+" for
  /// "operator+", "[]" for "operator[]". Empty for every other function.
  /// An operator function is an ordinary function with a special name.
  llvm::StringRef getOperatorSpelling() const;
  bool isOperator() const { return !getOperatorSpelling().empty(); }
  /// std::debug_assert, whose calls -fno-debug-assert leaves out together
  /// with their arguments.
  bool isDebugAssert() const;
  /// Marked 'implicit' (spec §5.2): a constructor with one parameter, or
  /// a conversion operator, that converts without being asked.
  bool isConverting() const { return IsConverting; }
  /// Whether it decides how objects of its class are copied or destroyed.
  bool isSpecialMember() const;
  /// "constexpr int f()": the function may be called where a constant is
  /// needed (spec §10). Its body is kept in a module that is only read for
  /// its declarations, since another module may run it.
  bool isConstexpr() const { return IsConstexpr; }
  void setConstexpr(bool C = true) { IsConstexpr = C; }
  /// "consteval int f()": an immediate function (spec §10). Every call of
  /// it outside code that runs only while compiling is computed while
  /// compiling, and the program gets the value; it has no code of its
  /// own. It is constexpr too.
  bool isConsteval() const { return IsConsteval; }
  void setConsteval() {
    IsConsteval = true;
    IsConstexpr = true;
  }
  /// Consteval, or became so (C++23 P2564): a function made from a
  /// constexpr template, or the operator() of a lambda, whose body calls
  /// an immediate function with a value that is not a constant, or names
  /// one without calling it. Then it is an immediate function too, and
  /// getEscalation says where.
  bool isImmediate() const { return IsConsteval || Escalation.isValid(); }
  void setEscalation(llvm::SMLoc Loc, const FunctionDecl *Because) {
    Escalation = Loc;
    EscalatedBy = Because;
  }
  /// Where the body does what made it immediate, and the immediate
  /// function involved (null for std::is_within_lifetime).
  llvm::SMLoc getEscalation() const { return Escalation; }
  const FunctionDecl *getEscalatedBy() const { return EscalatedBy; }
  /// "auto f()", "auto& f()", "const auto& f()": the return type is worked
  /// out from the return statements (spec §6). Until the body has been
  /// checked that far, the return type is a placeholder that contains
  /// 'auto' (hasPendingReturnType).
  bool isReturnDeduced() const { return ReturnDeduced; }
  void setReturnDeduced() { ReturnDeduced = true; }
  bool hasPendingReturnType() const;
  /// For such a function written by hand, and for a constexpr one: the
  /// file it is in, where its body is checked when another module needs
  /// the type first, or runs the function while it is compiled.
  TranslationUnit *getBodyFile() const { return BodyFile; }
  void setBodyFile(TranslationUnit *TU) { BodyFile = TU; }
  void setConverting() { IsConverting = true; }
  /// "operator T()": a member function that turns the object into a T.
  /// Its name is "operator T" as written, which nothing looks up.
  bool isConversion() const { return IsConversion; }
  void setConversion() { IsConversion = true; }
  /// Whether the compiler declared it: the copy and move operations of a
  /// class that declares none of its own (spec §5.4).
  bool isImplicit() const { return IsImplicit; }
  void setImplicit() { IsImplicit = true; }

  /// What is written on a member function about virtual dispatch (spec
  /// §5.7): "virtual" in front, "override" and "final" behind the
  /// parameters, "= 0" at the end.
  bool isVirtualWritten() const { return VirtualWritten; }
  void setVirtualWritten() { VirtualWritten = true; }
  bool isOverrideWritten() const { return OverrideWritten; }
  void setOverrideWritten() { OverrideWritten = true; }
  bool isFinal() const { return getCanonical()->Final; }
  void setFinal() { Final = true; }
  bool isPure() const { return getCanonical()->Pure; }
  void setPure() { Pure = true; }
  /// Whether a call through an object chooses the function by the class
  /// the object really is: declared 'virtual', or overriding a virtual
  /// function of a base. Set by semantic analysis.
  bool isVirtual() const { return getCanonical()->Virtual; }
  void setVirtual() { Virtual = true; }
  /// The slot of the function in the table of virtual functions of its
  /// class, which it shares with every function it overrides.
  unsigned getVTableIndex() const { return getCanonical()->VTableIndex; }
  void setVTableIndex(unsigned I) { VTableIndex = I; }
  /// The virtual functions of the bases this one overrides, and those
  /// they override in turn. One function can override several: "f" of
  /// two interfaces (spec §5.7). Set by semantic analysis.
  llvm::ArrayRef<const FunctionDecl *> getOverridden() const {
    return getCanonical()->Overridden;
  }
  void setOverridden(llvm::ArrayRef<const FunctionDecl *> O) { Overridden = O; }
  bool overrides(const FunctionDecl *F) const {
    return llvm::is_contained(getOverridden(), F);
  }

  static bool classof(const Decl *D) { return D->getKind() == K_Function; }

private:
  TypeRepr *ReturnType;
  QualType ReturnTy;
  llvm::ArrayRef<ParamDecl *> Params;
  CompoundStmt *Body;
  const RecordDecl *Parent = nullptr;
  const FunctionDecl *Canonical = nullptr;
  mutable const FunctionDecl *Definition = nullptr;
  const FunctionDecl *DelegateTarget = nullptr;
  const FunctionDecl *InheritedFrom = nullptr;
  llvm::ArrayRef<MemberInit> Inits;
  unsigned CtorIndex = 0;
  FunctionKind FnKind = FunctionKind::Function;
  bool IsDefaulted = false;
  bool IsImpliedComparison = false;
  bool IsDeleted = false;
  bool IsConstexpr = false;
  bool IsConsteval = false;
  llvm::SMLoc Escalation;
  const FunctionDecl *EscalatedBy = nullptr;
  bool VirtualWritten = false;
  bool OverrideWritten = false;
  bool Final = false;
  bool Pure = false;
  bool Virtual = false;
  unsigned VTableIndex = 0;
  llvm::ArrayRef<const FunctionDecl *> Overridden;
  Expr *RequiresClause = nullptr;
  bool IsImplicit = false;
  bool IsConverting = false;
  bool IsConversion = false;
  bool Internal = false;
  bool ReturnDeduced = false;
  TranslationUnit *BodyFile = nullptr;
  llvm::StringRef Qualifier;
  llvm::SMLoc QualifierLoc;
  llvm::ArrayRef<const ParamDecl *> PackPatterns;
  bool IsExternC;
  bool IsVariadic;
  bool IsConst = false;
  RefQualifier RefQual = RefQualifier::None;
  bool IsStatic = false;
  bool IsExplicitObject = false;
  bool IsFriend = false;
  bool NamesInstance = false;
  llvm::ArrayRef<TypeRepr *> InstanceArgs;
  FunctionDecl *ClosureCall = nullptr;
  AccessSpecifier Access = AccessSpecifier::Public;
};


/// A non-static data member.
class FieldDecl : public Decl {
public:
  FieldDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
            AccessSpecifier Access, Expr *DefaultInit, unsigned Index,
            llvm::SMRange Range)
      : Decl(K_Field, Name, NameLoc, Range), Type(Type),
        DefaultInit(DefaultInit), Index(Index), Access(Access) {}

  TypeRepr *getTypeRepr() const { return Type; }
  /// The resolved type. Set by semantic analysis.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  AccessSpecifier getAccess() const { return Access; }
  /// The "= value" written after the member, or null. It is used whenever
  /// an object is created without a value for this member.
  Expr *getDefaultInit() const { return DefaultInit; }
  void setDefaultInit(Expr *E) { DefaultInit = E; }
  /// The default value calls an immediate function: as for a default
  /// argument (ParamDecl::isComputedPerUse), that is computed for each
  /// constructor and each aggregate initialization that uses it.
  bool isComputedPerUse() const { return ComputedPerUse; }
  void setComputedPerUse() { ComputedPerUse = true; }
  /// Position among the fields of the class, in declaration order. This is
  /// also the field's position in the object's layout.
  unsigned getIndex() const { return Index; }

  /// "Ts... elems;": a member for each element of the template's pack.
  /// In the template it is this one declaration; a class made from the
  /// template has one FieldDecl for each element, all with this name.
  bool isPack() const { return !Packs.empty(); }
  /// The packs the type names.
  llvm::ArrayRef<llvm::StringRef> getPacks() const { return Packs; }
  void setPack(llvm::ArrayRef<llvm::StringRef> Names) { Packs = Names; }
  /// Which element this is, in a class made from a template; -1 in the
  /// template itself and for an ordinary member.
  int getPackIndex() const { return PackIndex; }
  void setPackIndex(unsigned I) { PackIndex = I; }

  /// "T elems_[N];", which only the standard library may write: N objects
  /// of type T one after the other, the storage of std::array (spec
  /// §4.5). Once resolved, the member's type is the array type "T[N]".
  /// Naming the member gives the first element. The compiler creates,
  /// copies and destroys the elements one at a time, as it does members.
  /// Called "lanes_", the elements are numbers that one instruction works
  /// on together (std::simd::vec): a call passes them in vector registers.
  bool isArray() const { return Bound; }
  bool isLanes() const { return Bound && getName() == "lanes_"; }
  Expr *getBound() const { return Bound; }
  void setBound(Expr *E) { Bound = E; }

  /// "[[no_unique_address]] D deleter;"
  bool isNoUniqueAddress() const { return NoUniqueAddress; }
  void setNoUniqueAddress(bool V = true) { NoUniqueAddress = V; }
  /// A [[no_unique_address]] member of a class without anything in it:
  /// it is not part of the object's layout, and its address is where the
  /// next member is. Known once the type is resolved.
  bool takesNoRoom() const;
  /// "mutable T m;": the member can be changed in a const object, as in
  /// a const member function. It is never const itself.
  bool isMutable() const { return Mutable; }
  void setMutable(bool V = true) { Mutable = V; }
  /// "struct Circle : Shape": the Shape inside every Circle (spec §5.7).
  /// It is the first member, without a name, so that it starts where the
  /// object starts: a Circle* is a Shape* without any adjustment. Being
  /// a member is also how it is created, copied and destroyed: before
  /// the other members and after them, as C++ does with a base.
  bool isBase() const { return IsBase; }
  void setBase() { IsBase = true; }
  /// "struct B : virtual A": one A for the whole object, however many of
  /// its bases have it too (spec §5.7). It is not where the member is:
  /// it is after everything else in the object, at a distance the table
  /// of virtual functions records, so the member takes no room in B.
  bool isVirtualBase() const { return IsVirtualBase; }
  void setVirtualBase() { IsVirtualBase = true; }
  /// The class the member belongs to.
  const RecordDecl *getParent() const { return Parent; }
  void setParent(const RecordDecl *R) { Parent = R; }
  /// "union { int32_t i; float f; };" in a class (C++ [class.union.anon]):
  /// a member without a name, and i and f are named as members of the class.
  /// The union it is made of; null for every other member.
  RecordDecl *getAnonymousUnion() const { return AnonymousUnion; }
  void setAnonymousUnion(RecordDecl *R) { AnonymousUnion = R; }
  /// For a member of an anonymous union: the member of the class around
  /// it that holds this one, through any number of them. Every other
  /// member itself.
  const FieldDecl *getOutermost() const;
  /// The class whose member this is by name: getParent(), or the class
  /// around the anonymous unions.
  const RecordDecl *getOwner() const { return getOutermost()->getParent(); }
  static bool classof(const Decl *D) { return D->getKind() == K_Field; }

private:
  TypeRepr *Type;
  QualType Ty;
  Expr *DefaultInit;
  unsigned Index;
  AccessSpecifier Access;
  llvm::ArrayRef<llvm::StringRef> Packs;
  int PackIndex = -1;
  Expr *Bound = nullptr;
  const RecordDecl *Parent = nullptr;
  RecordDecl *AnonymousUnion = nullptr;
  bool NoUniqueAddress = false;
  bool Mutable = false;
  bool ComputedPerUse = false;
  bool IsBase = false;
  bool IsVirtualBase = false;
};

class PackDecl;

/// The keyword a class is introduced with. 'struct' and 'class' differ
/// only in the default access of the members, as in C++. In a 'union' all
/// the members share one piece of storage, and only the program knows
/// which of them is there (spec §4.6).
enum class TagKind : uint8_t { Struct, Class, Union };

inline const char *getSpelling(TagKind Tag) {
  return Tag == TagKind::Union   ? "union"
         : Tag == TagKind::Class ? "class"
                                 : "struct";
}

class LambdaExpr;

/// What a closure type (LambdaExpr) holds, and where it comes from.
struct ClosureCapture {
  enum Kind : uint8_t {
    Copy,     ///< a copy of the variable, or the value of "x = e"
    Ref,      ///< the variable's address: the member is a pointer
    This,     ///< the enclosing member function's 'this'
    CopyThis, ///< a copy of *this
  };
  Kind TheKind;
  const FieldDecl *Field;
  /// What is copied or referred to: a local variable or parameter of the
  /// enclosing function, or a member of the closure of an enclosing
  /// lambda. Null for this, *this and "x = e".
  const Decl *Source = nullptr;
  /// "x = e"
  const Expr *Init = nullptr;
  /// The type the captured variable was declared with, a reference
  /// included: what "decltype(x)" in the body gives, as in C++, rather
  /// than the type of the member that holds it.
  QualType Declared;
};

/// The closure type of a lambda (spec §6).
/// A static local variable as code names it: which function's object it
/// is, of what type, and its first value if that is a constant (null if
/// it is computed the first time control passes the declaration).
struct StaticLocalRef {
  const VarDecl *Var = nullptr;
  const FunctionDecl *Owner = nullptr;
  /// The type names of it have: for a reference, the reference type.
  QualType Ty;
  /// What the storage holds: the object, of type Ty; for a reference, the
  /// temporary it was bound to (whose life is extended to the program's),
  /// or null if it holds the address of an object that lives on its own.
  QualType Object;
  const ConstValue *Init = nullptr;
  /// For a reference whose storage holds a temporary: the members and
  /// bases from it to the object the reference names (VarInfo::BoundPath).
  llvm::ArrayRef<const FieldDecl *> Path;
};

/// What a name of a structured binding stands for: a member of the object
/// the variable (VarDecl::getBoundTo) holds or refers to.
struct BindingInfo {
  const VarDecl *Name = nullptr;
  /// What decltype gives: the type the member is declared with, const if
  /// the object is.
  QualType Ty;
  /// The class of the object. The member may be one of a base of it.
  const RecordDecl *Class = nullptr;
  const FieldDecl *Field = nullptr;
  /// If Field is the storage of std::array: which element.
  unsigned Element = 0;
};

/// Where a class is written that is made inside a function: the closure type
/// of a lambda, or a class declared there. The names of the function are gone
/// by the time some of its code is checked, so what they mean is kept here.
struct Surroundings {
  /// The function the class is written in: a lambda's operator() for one
  /// inside a lambda.
  const FunctionDecl *Enclosing = nullptr;
  /// The class whose member function that is, through enclosing lambdas, or
  /// null. The code has its access to members.
  const RecordDecl *Owner = nullptr;
  /// The variables a lambda captured; none for a class declared in a
  /// function.
  llvm::ArrayRef<ClosureCapture> Captures;
  /// What the names of the enclosing code stand for that it can use:
  /// template parameters, constants, static variables.
  llvm::ArrayRef<Decl *> Outer;
  /// The static local variables of the enclosing functions among them; they
  /// are used without a capture, as in C++.
  llvm::ArrayRef<StaticLocalRef> StaticLocals;
  const StaticLocalRef *findStatic(const VarDecl *V) const {
    for (const StaticLocalRef &S : StaticLocals)
      if (S.Var == V)
        return &S;
    return nullptr;
  }
  /// The names of members of those variables ("static auto [a, b] = e;")
  /// among them.
  llvm::ArrayRef<const BindingInfo *> StaticBindings;
  const BindingInfo *findStaticBinding(const VarDecl *Name) const {
    for (const BindingInfo *Bound : StaticBindings)
      if (Bound->Name == Name)
        return Bound;
    return nullptr;
  }
  /// What else the scopes of the enclosing functions declare that needs no
  /// capture, innermost first: types, and what "using enum" and
  /// using-declarations brought in.
  llvm::ArrayRef<Decl *> LocalNames;
  /// Of those that are functions, all the using-declarations.
  llvm::ArrayRef<const UsingDecl *> Usings;
  /// The modules of "using namespace geom;" there.
  llvm::ArrayRef<const ModuleDecl *> Namespaces;
  /// Inside "(..., ...)": which element each pack expanded around the class
  /// stands for. The code of the class can use the pack in the same way.
  llvm::ArrayRef<std::pair<const PackDecl *, unsigned>> Expanding;
};

/// "void f() { struct S { ... }; }": C++'s local class (spec §5.1).
struct LocalClassInfo : Surroundings {
  /// Its number among the types declared in the function.
  unsigned Index = 0;
};

struct ClosureInfo : Surroundings {
  const LambdaExpr *Lambda = nullptr;
  /// Outside every function: the constant or constinit variable at
  /// namespace scope, or static one of a class, whose initializer the
  /// lambda is in. With neither, it is in a static_assert or in the value
  /// of a name of an enum, and its code only ever runs while compiling.
  const VarDecl *Variable = nullptr;
  /// In "([xs] { f(xs); }(), ...)": for which element of the pack this one
  /// is, for each pack expanded around it. They are different types.
  llvm::ArrayRef<unsigned> Elements;
  /// What '*this' is in the enclosing code, captured or not: operands that
  /// are not evaluated can name it. Null where there is none.
  QualType OuterObject;
  /// The member holding 'this' (a pointer) or '*this' (a copy), or null.
  const FieldDecl *ThisField = nullptr;

  /// The capture a member of the closure type holds.
  const ClosureCapture *find(const FieldDecl *F) const {
    for (const ClosureCapture &C : Captures)
      if (C.Field == F)
        return &C;
    return nullptr;
  }
};

/// "using Shape::area;" in a class: the member functions called area in
/// the base are members of this class too, beside its own, with the
/// access of the using-declaration (spec §5.7). Those of its own with the
/// same parameters hide them. "using Ts::operator()...;" is one for each
/// element of the pack.
struct UsingMember {
  /// What is written before the last "::": a base class.
  TypeRepr *Base = nullptr;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  llvm::SMRange Range;
  AccessSpecifier Access = AccessSpecifier::Public;
  /// For "using Ts::operator()...;": the packs Base names, and in a class
  /// made from the template, which element this one is (-1 otherwise).
  llvm::ArrayRef<llvm::StringRef> Packs;
  int PackIndex = -1;
  /// "using B::B;": the constructors of B create objects of this class too.
  bool NamesConstructor = false;
  /// The base, once semantic analysis has checked the declaration; null
  /// before, or if it is wrong.
  const RecordDecl *Class = nullptr;
};

/// A class, struct or union definition.
class RecordDecl : public Decl {
public:
  RecordDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, TagKind Tag,
             llvm::ArrayRef<FieldDecl *> Fields,
             llvm::ArrayRef<FunctionDecl *> Methods,
             llvm::ArrayRef<FunctionDecl *> Constructors,
             FunctionDecl *Destructor, llvm::SMRange Range)
      : Decl(K_Record, Name, NameLoc, Range) {
    Inside.Tag = Tag;
    setMembers(Fields, Methods, Constructors, Destructor);
  }
  void setMembers(llvm::ArrayRef<FieldDecl *> Fields,
                  llvm::ArrayRef<FunctionDecl *> Methods,
                  llvm::ArrayRef<FunctionDecl *> Constructors,
                  FunctionDecl *Destructor) {
    Inside.Fields = Fields;
    Inside.Methods = Methods;
    Inside.Constructors = Constructors;
    Inside.Destructor = Destructor;
    for (FieldDecl *F : Fields)
      F->setParent(this);
  }

  /// A class made from a template, or declared inside one, is made in two
  /// steps, as in C++ ([temp.inst]/2). Naming it, "box<T>* next;", only
  /// makes the type. What is inside it is worked out the first time anything
  /// here asks about it, by whoever is in charge then (ClassMaker).
  bool isMade() const { return !Pending; }
  void setPending(const PendingClasses *P) { Pending = P; }
  /// Until the class is made: what it is written as, for a class declared
  /// inside one made from a template.
  const RecordDecl *getWrittenAs() const { return WrittenAs; }
  void setWrittenAs(const RecordDecl *R) { WrittenAs = R; }
  /// Whether it turned out that there is nothing to make the class from,
  /// which has been reported: "hash<T>" of a template without a definition.
  bool isMissing() const {
    make();
    return !isMade() || !IsDefined;
  }
  /// Makes the class if it is not made yet.
  void make() const {
    if (Pending)
      makeNow();
  }

  TagKind getTagKind() const { return in().Tag; }
  void setTagKind(TagKind T) { in().Tag = T; }
  bool isUnion() const { return in().Tag == TagKind::Union; }
  /// "struct", "class" or "union".
  const char *getTagName() const {
    return in().Tag == TagKind::Union   ? "union"
           : in().Tag == TagKind::Class ? "class"
                                        : "struct";
  }
  /// For a union: the member an object holds when it is created without
  /// saying which, the one that has a default value. Null if there is
  /// none.
  const FieldDecl *getDefaultUnionMember() const {
    for (const FieldDecl *F : in().Fields)
      if (F->getDefaultInit())
        return F;
    return nullptr;
  }
  llvm::ArrayRef<FieldDecl *> getFields() const { return in().Fields; }
  /// "struct Circle : Shape": the member that holds the Shape, or null.
  /// With several bases, the first.
  const FieldDecl *getBaseField() const {
    return !in().Fields.empty() && in().Fields[0]->isBase() ? in().Fields[0]
                                                            : nullptr;
  }
  /// The members that hold the bases, in the order they are written:
  /// they are the first members.
  llvm::ArrayRef<FieldDecl *> getBaseFields() const {
    size_t N = 0;
    while (N != in().Fields.size() && in().Fields[N]->isBase())
      ++N;
    return in().Fields.take_front(N);
  }
  /// The primary base (RecordLayout): the first base that is not virtual
  /// and has a pointer to a table, or else a virtual base that has
  /// nothing but such a pointer. It is at the start of the object and
  /// shares that pointer, so this class's table extends its table. A
  /// virtual one is only there in an object of this class itself, or of
  /// a class where no other class claims it first.
  const RecordDecl *getPrimaryBase() const;
  /// Whether the primary base is a virtual base.
  bool isPrimaryBaseVirtual() const;
  /// The virtual bases at every depth, each once, in the order the
  /// object of this class creates them: depth first, left to right, a
  /// class after its own virtual bases.
  void getVirtualBases(llvm::SmallVectorImpl<const RecordDecl *> &Out) const;
  bool hasVirtualBases() const;
  /// The virtual bases in the order the table says where they are: those
  /// of the primary base first, in its order, so that the table of this
  /// class is also one of the primary base.
  void getVBaseTableOrder(
      llvm::SmallVectorImpl<const RecordDecl *> &Out) const;
  /// Where in the table, in steps of 8 bytes from the address objects
  /// hold, the place of virtual base number K of that order is. At -1 is
  /// how far the object starts before this pointer, -2 is unused: where the
  /// Itanium C++ ABI has its type information. lldb finds virtual bases by
  /// that ABI, whatever the debug information says.
  static int64_t getVBaseTableIndex(unsigned K) { return -3 - int64_t(K); }
  /// Whether an object has a pointer to a table: for virtual functions,
  /// or to find its virtual bases.
  bool isDynamic() const { return isPolymorphic() || hasVirtualBases(); }
  /// "T elems_[N]" when it is the class's only member (std::array, spec
  /// §4.5): the class's values are then its elements. Null otherwise.
  const FieldDecl *getArrayStorage() const {
    return in().Fields.size() == 1 && in().Fields[0]->isArray() ? in().Fields[0]
                                                                : nullptr;
  }
  /// The class of the objects member F is made of: the class a base
  /// holds, the class of a member, or that of the elements of an array
  /// (std::array's storage). Null for anything else, and before F's type
  /// is resolved.
  static const RecordDecl *classOf(const FieldDecl *F);
  /// Whether B is this class or one it derives from, at any depth.
  bool derivesFrom(const RecordDecl *B) const;
  /// The base members to go through, outermost first, from an object of
  /// this class to a B in it. False if it does not derive from B. With
  /// more than one B in the object (isAmbiguousBase), the first.
  bool findBasePath(const RecordDecl *B,
                    llvm::SmallVectorImpl<const FieldDecl *> &Path) const;
  /// Whether an object of this class has more than one B in it: B is a
  /// non-virtual base of two of its bases.
  bool isAmbiguousBase(const RecordDecl *B) const;
  /// Whether the way to B goes through a virtual base, so that where B is
  /// depends on the class of the whole object.
  bool isVirtualPath(const RecordDecl *B) const;
  /// A member that is not a pack. One of an anonymous union in the class
  /// is found as well (FieldDecl::getOwner).
  const FieldDecl *findField(llvm::StringRef Name) const {
    for (const FieldDecl *F : in().Fields) {
      if (const RecordDecl *Union = F->getAnonymousUnion()) {
        if (const FieldDecl *Inner = Union->findField(Name))
          return Inner;
      } else if (F->getName() == Name && !F->isPack()) {
        return F;
      }
    }
    return nullptr;
  }
  /// A union without a name: the member of the class around it that it is
  /// the type of. Null for every other class.
  const FieldDecl *getUnionMember() const { return UnionMember; }
  void setUnionMember(FieldDecl *F) {
    UnionMember = F;
    F->setAnonymousUnion(this);
  }
  /// Whether this is a union without a name.
  bool isAnonymous() const { return getName().empty() && isUnion(); }
  /// The member packs of a class made from a template: for "Ts... elems;"
  /// the pack 'elems', whose elements are the FieldDecls it became.
  llvm::ArrayRef<PackDecl *> getFieldPacks() const { return in().FieldPacks; }
  void setFieldPacks(llvm::ArrayRef<PackDecl *> P) { in().FieldPacks = P; }
  const PackDecl *findFieldPack(llvm::StringRef Name) const;
  /// The member functions declared inside the class, in order.
  llvm::ArrayRef<FunctionDecl *> getMethods() const { return in().Methods; }
  FunctionDecl *findMethod(llvm::StringRef Name) const {
    for (FunctionDecl *M : in().Methods)
      if (M->getName() == Name)
        return M;
    return nullptr;
  }
  /// "template<typename... Args> T& emplace_back(Args&&... args)": the
  /// member function templates declared inside the class, in order. Each
  /// class made from a class template has its own, which know the class
  /// (TemplateDecl::getOuterClass); their patterns are shared.
  llvm::ArrayRef<TemplateDecl *> getMemberTemplates() const {
    return in().MemberTemplates;
  }
  void setMemberTemplates(llvm::ArrayRef<TemplateDecl *> T) {
    in().MemberTemplates = T;
  }
  /// The first member template of that name, or null.
  TemplateDecl *findMemberTemplate(llvm::StringRef Name) const;

  /// The constructors declared inside the class, in order, without the
  /// constructor templates.
  llvm::ArrayRef<FunctionDecl *> getConstructors() const {
    return in().Constructors;
  }
  void setConstructors(llvm::ArrayRef<FunctionDecl *> C) {
    in().Constructors = C;
  }
  /// "template<typename U> implicit optional(U&& v)": the constructor
  /// templates, in order. Kept apart from the member templates, whose
  /// names are looked up as members; like those, each class made from a
  /// class template has its own copies.
  llvm::ArrayRef<TemplateDecl *> getConstructorTemplates() const {
    return in().ConstructorTemplates;
  }
  void setConstructorTemplates(llvm::ArrayRef<TemplateDecl *> T) {
    in().ConstructorTemplates = T;
  }
  /// Whether the class declares a constructor, or a constructor template.
  /// A class that declares none is an aggregate: it is initialized member
  /// by member (spec §5.5). One that does is only ever created through
  /// them.
  bool hasConstructors() const {
    return !in().Constructors.empty() || !in().ConstructorTemplates.empty() ||
           inheritsConstructors();
  }
  /// Whether there is a "using B::B;", with which the class is not an
  /// aggregate even if B has no constructors.
  bool inheritsConstructors() const {
    return llvm::any_of(
        in().Usings, [](const UsingMember *U) { return U->NamesConstructor; });
  }
  /// The constructors and constructor templates of the bases that "using
  /// B::B;" names, without those a constructor of the class itself hides.
  /// Their class is still the base. Set with the special members.
  llvm::ArrayRef<FunctionDecl *> getInheritedConstructors() const {
    return in().InheritedConstructors;
  }
  llvm::ArrayRef<TemplateDecl *> getInheritedConstructorTemplates() const {
    return in().InheritedConstructorTemplates;
  }
  void setInheritedConstructors(llvm::ArrayRef<FunctionDecl *> C,
                                llvm::ArrayRef<TemplateDecl *> T) {
    in().InheritedConstructors = C;
    in().InheritedConstructorTemplates = T;
  }
  /// All that can create an object: the class's own, then those.
  auto getUsableConstructors() const {
    return llvm::concat<FunctionDecl *const>(in().Constructors,
                                             in().InheritedConstructors);
  }
  auto getUsableConstructorTemplates() const {
    return llvm::concat<TemplateDecl *const>(
        in().ConstructorTemplates, in().InheritedConstructorTemplates);
  }
  /// The constructor that takes no arguments, or null. Without one
  /// declared, what a constructor template makes for no arguments
  /// ("template<typename... A> T(A... a)"), once semantic analysis has
  /// looked for it (Sema::findDefaultConstructor).
  /// Of two that can be called without arguments, neither is: the call
  /// is ambiguous, as in C++. Nor is one that is deleted.
  FunctionDecl *getDefaultConstructor() const {
    // One whose parameters all have default arguments counts. A function
    // wins over a template, and two functions that take no argument
    // never tie (Sema::winsTie).
    FunctionDecl *Found = nullptr;
    for (FunctionDecl *C : in().Constructors)
      if (C->getMinArgs() == 0) {
        if (Found)
          return nullptr;
        Found = C;
      }
    if (Found)
      return Found->isDeleted() ? nullptr : Found;
    return in().DefaultFromTemplate;
  }
  /// Whether more than one constructor can be called without arguments.
  bool hasAmbiguousDefault() const {
    return llvm::count_if(in().Constructors, [](const FunctionDecl *C) {
             return C->getMinArgs() == 0;
           }) > 1;
  }
  void setDefaultFromTemplate(FunctionDecl *F) { in().DefaultFromTemplate = F; }
  /// The destructor the class declares, or null.
  FunctionDecl *getDestructor() const { return in().Destructor; }
  /// The enums declared inside the class, in order.
  llvm::ArrayRef<EnumDecl *> getEnums() const { return in().Enums; }
  void setEnums(llvm::ArrayRef<EnumDecl *> E) { in().Enums = E; }
  EnumDecl *findEnum(llvm::StringRef Name) const;
  /// The type aliases declared inside the class, in order.
  llvm::ArrayRef<AliasDecl *> getAliases() const { return in().Aliases; }
  void setAliases(llvm::ArrayRef<AliasDecl *> A) { in().Aliases = A; }
  AliasDecl *findAlias(llvm::StringRef Name) const;
  /// "static constexpr int32_t N = 4;": the constants of the class.
  llvm::ArrayRef<VarDecl *> getStaticVars() const { return in().StaticVars; }
  void setStaticVars(llvm::ArrayRef<VarDecl *> V) { in().StaticVars = V; }
  VarDecl *findStaticVar(llvm::StringRef Name) const;
  /// The static_asserts written in the class. They are checked once the
  /// class is complete, with its default member initializers; for a class
  /// made from a template, for each one (Sema::checkDefaultMemberInits).
  llvm::ArrayRef<StaticAssertStmt *> getStaticAsserts() const {
    return in().StaticAsserts;
  }
  void setStaticAsserts(llvm::ArrayRef<StaticAssertStmt *> A) {
    in().StaticAsserts = A;
  }
  /// The friend functions declared in the class, in order (see
  /// FunctionDecl::isFriend).
  llvm::ArrayRef<FunctionDecl *> getFriends() const { return in().Friends; }
  /// The member functions of the class: its constructors, destructor,
  /// other member functions and the friend functions declared in it, in
  /// the order they are written, then those the compiler declared.
  /// WithCompilerCopies: also the copy and move constructors the compiler
  /// declared, which are kept apart from the others (getCopyConstructor).
  llvm::SmallVector<FunctionDecl *, 16>
  getMemberFunctions(bool WithCompilerCopies = false) const;
  void setFriends(llvm::ArrayRef<FunctionDecl *> F) { in().Friends = F; }
  /// "template <typename U> friend void f(U);" and "friend void f(auto);".
  /// Defined in the class, each is a template of its own, found only by
  /// the arguments of a call, as a friend function defined in the class
  /// is; only declared, it names a function template at namespace scope.
  llvm::ArrayRef<TemplateDecl *> getFriendFunctionTemplates() const {
    return in().FriendFunctionTemplates;
  }
  void setFriendFunctionTemplates(llvm::ArrayRef<TemplateDecl *> T) {
    in().FriendFunctionTemplates = T;
  }
  /// The function templates the declared ones name, at namespace scope or
  /// members of classes, set by semantic analysis: every instance of each
  /// is a friend.
  llvm::ArrayRef<const TemplateDecl *> getGrantedFriendTemplates() const {
    return in().GrantedFriendTemplates;
  }
  void setGrantedFriendTemplates(llvm::ArrayRef<const TemplateDecl *> T) {
    in().GrantedFriendTemplates = T;
  }
  /// "friend class X;" and "friend X;": the type as written, and the tag in
  /// front of it if there is one.
  struct FriendType {
    TypeRepr *Type;
    std::optional<TagKind> Tag;
  };
  llvm::ArrayRef<FriendType> getFriendTypes() const { return in().FriendTypes; }
  void setFriendTypes(llvm::ArrayRef<FriendType> T) { in().FriendTypes = T; }
  /// "template<typename U> friend class X;": X as written, perhaps with
  /// its module ("geo::Grid"), and where.
  struct FriendTemplateName {
    llvm::StringRef Name;
    llvm::SMRange Range;
    /// Has the template parameters and what they require.
    const TemplateDecl *Head;
  };
  llvm::ArrayRef<FriendTemplateName> getFriendTemplateNames() const {
    return in().FriendTemplateNames;
  }
  void setFriendTemplateNames(llvm::ArrayRef<FriendTemplateName> N) {
    in().FriendTemplateNames = N;
  }
  /// "friend R C::f(...);", "friend C::C();", "template <typename U> friend
  /// void C::f(U);": the class as written, and the function or template with
  /// the signature that says which of them is meant.
  struct FriendMember {
    TypeRepr *Class;
    Decl *Member;
  };
  llvm::ArrayRef<FriendMember> getFriendMembers() const {
    return in().FriendMembers;
  }
  void setFriendMembers(llvm::ArrayRef<FriendMember> M) {
    in().FriendMembers = M;
  }
  /// What the friend declarations name, set by semantic analysis: the
  /// classes, the class templates whose classes are all friends, and the
  /// functions, at namespace scope or members of classes.
  void setFriendClasses(llvm::ArrayRef<const RecordDecl *> R) {
    in().FriendClasses = R;
  }
  void setFriendClassTemplates(llvm::ArrayRef<const TemplateDecl *> T) {
    in().FriendClassTemplates = T;
  }
  void setFriendFunctions(llvm::ArrayRef<const FunctionDecl *> F) {
    in().FriendFunctions = F;
  }
  llvm::ArrayRef<const RecordDecl *> getFriendClasses() const {
    return in().FriendClasses;
  }
  llvm::ArrayRef<const TemplateDecl *> getFriendClassTemplates() const {
    return in().FriendClassTemplates;
  }
  llvm::ArrayRef<const FunctionDecl *> getFriendFunctions() const {
    return in().FriendFunctions;
  }
  /// "struct Node { ... };" written inside the class, in order.
  llvm::ArrayRef<RecordDecl *> getNested() const { return in().Nested; }
  void setNested(llvm::ArrayRef<RecordDecl *> N) { in().Nested = N; }
  /// "template<typename U> using ptr = U*;", "template<typename U> struct
  /// node { ... };", "template<typename U> static constexpr bool fits =
  /// ...;": the templates declared inside the class that are not functions,
  /// in order, the partial specializations among them. Like the member
  /// templates each class made from a class template has its own. A
  /// specialization for given arguments is one of the nested classes.
  llvm::ArrayRef<TemplateDecl *> getNestedTemplates() const {
    return in().NestedTemplates;
  }
  void setNestedTemplates(llvm::ArrayRef<TemplateDecl *> T) {
    in().NestedTemplates = T;
  }
  /// The one of that name that is no specialization, or null.
  TemplateDecl *findNestedTemplate(llvm::StringRef Name) const;
  /// "using Base::f;" (UsingMember).
  llvm::ArrayRef<UsingMember *> getUsings() const { return in().Usings; }
  void setUsings(llvm::ArrayRef<UsingMember *> U) { in().Usings = U; }
  bool hasUsing(llvm::StringRef Name) const {
    for (const UsingMember *U : in().Usings)
      if (U->Name == Name && !U->NamesConstructor)
        return true;
    return false;
  }
  RecordDecl *findNested(llvm::StringRef Name) const;
  /// The class this one is declared in, or that in turn, as far as it goes;
  /// the class itself if it is not declared in one.
  const RecordDecl *getOutermostClass() const;
  /// For a class declared inside another one: that class. Null for one at
  /// namespace scope.
  const RecordDecl *getParentClass() const { return ParentClass; }
  void setParentClass(const RecordDecl *R) { ParentClass = R; }
  /// For a class declared inside another one: public, protected or
  /// private, as a member of that class.
  AccessSpecifier getAccess() const { return Access; }
  void setAccess(AccessSpecifier A) { Access = A; }
  /// Whether the class is made from a template: an instantiation, or a
  /// class declared inside one ("list<int32_t>::node").
  bool isInstantiated() const { return getInstantiation() != nullptr; }
  /// Whether its code can depend on template arguments: also for a class
  /// declared in a function made from a template.
  bool isTemplated() const {
    return isInstantiated() || (getLocal() && isLocalTemplated());
  }
  /// The instantiation this class is, or is declared inside; null if
  /// none.
  const RecordDecl *getInstantiation() const;

  /// The name other modules use: "net::http::Response". Just the name for
  /// a class of the root module.
  std::string getQualifiedName() const;
  /// Whether something has to run when an object of this class dies: a
  /// destructor with a body, its own or that of a member. A union never
  /// destroys its members by itself: it does not know which one it holds.
  bool needsDestruction() const;

  //===--- Copy and move --------------------------------------------------===//
  //
  // Each of the four is the one the class declares, or the one the
  // compiler declares for a class that declares none of the five special
  // members (these four and the destructor), or null if the class cannot
  // do that operation. Set by semantic analysis.

  /// T(const T&)
  FunctionDecl *getCopyConstructor() const { return in().CopyCtor; }
  /// T(T&&)
  FunctionDecl *getMoveConstructor() const { return in().MoveCtor; }
  /// operator=(const T&)
  FunctionDecl *getCopyAssignment() const { return in().CopyAssign; }
  /// operator=(T&&)
  FunctionDecl *getMoveAssignment() const { return in().MoveAssign; }
  /// "T(const T&) = delete;" and the like: the special members the class
  /// declares deleted. They are not in the slots above, which hold what
  /// can be used, but they still count as declared: the class gets no
  /// others, and a deleted move constructor is not replaced by copying.
  enum SpecialMember : uint8_t {
    SM_CopyCtor = 1,
    SM_MoveCtor = 2,
    SM_CopyAssign = 4,
    SM_MoveAssign = 8,
  };
  bool isDeleted(SpecialMember M) const { return in().DeletedSpecial & M; }
  void setDeleted(SpecialMember M) { in().DeletedSpecial |= M; }
  /// Whether an object can be moved: with its move constructor, or by
  /// copying if it has none (unless that one is deleted).
  bool canMove() const {
    return in().MoveCtor || (!isDeleted(SM_MoveCtor) && in().CopyCtor);
  }
  bool canMoveAssign() const {
    return in().MoveAssign || (!isDeleted(SM_MoveAssign) && in().CopyAssign);
  }
  void setCopyConstructor(FunctionDecl *F) { in().CopyCtor = F; }
  void setMoveConstructor(FunctionDecl *F) { in().MoveCtor = F; }
  void setCopyAssignment(FunctionDecl *F) { in().CopyAssign = F; }
  void setMoveAssignment(FunctionDecl *F) { in().MoveAssign = F; }
  /// Whether the class declares any of the five special members itself.
  bool hasUserSpecialMember() const;
  /// Whether copying, moving and assigning an object is the same as
  /// copying its bytes: neither the class nor any member, at any depth,
  /// declares a special member.
  bool hasTrivialCopy() const;
  /// Whether an object can be copied by copying its bytes, as C++ defines
  /// it: every copy and move operation the class has is the compiler's,
  /// here and in the members, it has at least one, and nothing runs when
  /// an object dies. Unlike hasTrivialCopy this allows the class to
  /// declare operations as "= default", and with that to lack the others.
  bool isTriviallyCopyable() const;

  /// The type this definition introduces. Set by semantic analysis.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }

  /// False for "template<typename T> struct hash;": a class template
  /// that only its specializations give a meaning to.
  bool isDefined() const { return IsDefined; }
  void setDeclarationOnly() { IsDefined = false; }

  //===--- Specializations (spec §8.3) ------------------------------------===//
  //
  // "template<> struct hash<Point> { ... };" is the class hash<Point>,
  // written out instead of made from the template. It is an ordinary
  // class of the module it is written in. Semantic analysis finds the
  // template and the arguments (getTemplate, getTemplateArgs) and from
  // then on everybody who asks for hash<Point> gets this class.

  bool isSpecialization() const { return IsSpecialization; }
  /// For "struct std::hash<Point>": "std". Empty for a template of the
  /// same module.
  llvm::StringRef getSpecQualifier() const { return SpecQualifier; }
  /// The arguments as they are written.
  llvm::ArrayRef<TypeRepr *> getSpecArgs() const { return SpecArgs; }
  void setSpecialization(llvm::StringRef Qualifier,
                         llvm::ArrayRef<TypeRepr *> Args) {
    IsSpecialization = true;
    SpecQualifier = Qualifier;
    SpecArgs = Args;
  }
  /// The name of its module whose users depend on this specialization:
  /// the template, or the class among the arguments that lets the
  /// specialization be written in this module. Set by semantic analysis.
  llvm::StringRef getSpecOwner() const { return SpecOwner; }
  /// The module the class is named after. A specialization of
  /// core::hash written in module geom is "core::hash<geom::Point>": it
  /// belongs to geom, and is named like every other hash<...>.
  const ModuleDecl *getNamingModule() const;
  void setSpecOwner(llvm::StringRef Name) { SpecOwner = Name; }
  /// False if a field could not be resolved; such a class is not laid out.
  bool isValid() const { return in().Valid; }

  /// Virtual functions (spec §5.7). The table has, for each slot, the
  /// function a call through that slot runs for an object of this class:
  /// the destructor first, then the virtual functions of the bases, each
  /// replaced by the one here that overrides it, then the new ones. Empty
  /// for a class without virtual functions. Set by semantic analysis.
  llvm::ArrayRef<const FunctionDecl *> getVTable() const { return in().VTable; }
  void setVTable(llvm::ArrayRef<const FunctionDecl *> T) { in().VTable = T; }
  bool isPolymorphic() const { return !in().VTable.empty(); }
  /// For each slot, the function that introduced it: what a call through
  /// the slot expects back.
  llvm::ArrayRef<const FunctionDecl *> getVTableOwners() const {
    return in().VTableOwners;
  }
  void setVTableOwners(llvm::ArrayRef<const FunctionDecl *> T) {
    in().VTableOwners = T;
  }
  /// When a constructor makes the object one of this class, for calls of
  /// virtual functions: before the member of this index, once every base
  /// is made. (The pointer to the table itself is at offset 0.)
  unsigned getVPtrPosition() const { return getBaseFields().size(); }
  /// A class with a pure virtual function, of its own or of a base, that
  /// nothing overrides: there are no objects of it, only of classes
  /// derived from it. Set by semantic analysis.
  const FunctionDecl *getPureFunction() const { return in().PureFunction; }
  void setPureFunction(const FunctionDecl *F) { in().PureFunction = F; }
  bool isAbstract() const { return getPureFunction() != nullptr; }
  bool isVTableBuilt() const { return in().VTableBuilt; }
  void setVTableBuilt() { in().VTableBuilt = true; }
  /// Whether the table is done, and with it the layout (getRecordLayout).
  bool isLayoutFinal() const { return in().LayoutFinal; }
  void setLayoutFinal() { in().LayoutFinal = true; }
  /// getRecordLayout's answer, once it is final.
  mutable const RecordLayout *LayoutCache = nullptr;
  /// "struct Circle final : Shape": no class derives from it.
  bool isFinal() const { return in().Final; }
  void setFinal() { in().Final = true; }
  /// For a class with virtual functions that declares no destructor: the
  /// one the compiler makes, which the table needs.
  void setImplicitDestructor(FunctionDecl *D) { in().Destructor = D; }
  /// Takes a constructor, destructor or assignment operator out of the
  /// class: one whose requires clause does not hold for this class made
  /// from a template is not a member of it (spec §8.7).
  void dropSpecialMember(FunctionDecl *F);
  void setInvalid() { in().Valid = false; }
  /// For the closure type of a lambda (spec §6): what it captures. Null
  /// for every other class.
  const ClosureInfo *getClosure() const { return Closure; }
  void setClosure(const ClosureInfo *C) { Closure = C; }
  bool isClosure() const { return Closure != nullptr; }
  /// For a class declared inside a function, and those declared inside it:
  /// where it is. Null for every other class, a closure type included.
  const LocalClassInfo *getLocal() const {
    const RecordDecl *R = this;
    while (R->ParentClass)
      R = R->ParentClass;
    return R->Local;
  }
  void setLocal(const LocalClassInfo *L) { Local = L; }
  /// The class whose code this one is written in: the class it is declared
  /// inside, or the one whose member function it is declared in. Null if
  /// there is none.
  const RecordDecl *getClassAround() const {
    return ParentClass ? ParentClass : Local ? Local->Owner : nullptr;
  }
  /// "template<typename T> constexpr bool x_v = ...;" (spec §8.6): a
  /// variable template is kept as a class template whose classes have
  /// one static member, the variable, with the template's name. So its
  /// instances, specializations and partial specializations are those of
  /// a class template, and x_v<int32_t> names the member of
  /// x_v<int32_t>. The class cannot be named as a type.
  bool isVariableTemplate() const { return IsVariableTemplate; }
  void setVariableTemplate() { IsVariableTemplate = true; }
  /// The variable of such a class.
  VarDecl *getTemplateVariable() const {
    return IsVariableTemplate && !in().StaticVars.empty() ? in().StaticVars[0]
                                                          : nullptr;
  }

  /// For a class made from a partial specialization (spec §8.3):
  /// getTemplate and getTemplateArgs say which class it is,
  /// "function<int32_t(int32_t)>", and these what it is made from: the
  /// partial specialization, and what its own parameters stand for (R =
  /// int32_t, Args = int32_t). For every other class made from a
  /// template, the template and its arguments.
  const TemplateDecl *getPatternTemplate() const {
    return in().PatternTemplate ? in().PatternTemplate : getTemplate();
  }
  llvm::ArrayRef<TemplateArg> getPatternArgs() const {
    return in().PatternTemplate ? in().PatternArgs : getTemplateArgs();
  }
  void setPartialSpecialization(const TemplateDecl *T,
                                llvm::ArrayRef<TemplateArg> Args) {
    in().PatternTemplate = T;
    in().PatternArgs = Args;
  }
  static bool classof(const Decl *D) { return D->getKind() == K_Record; }

private:
  /// What a class made from a template has only once it is made.
  struct Contents {
    llvm::ArrayRef<const FunctionDecl *> VTableOwners;
    const TemplateDecl *PatternTemplate = nullptr;
    llvm::ArrayRef<TemplateArg> PatternArgs;
    llvm::ArrayRef<PackDecl *> FieldPacks;
    llvm::ArrayRef<FieldDecl *> Fields;
    llvm::ArrayRef<FunctionDecl *> Methods;
    llvm::ArrayRef<TemplateDecl *> MemberTemplates;
    llvm::ArrayRef<FunctionDecl *> Constructors;
    llvm::ArrayRef<TemplateDecl *> ConstructorTemplates;
    llvm::ArrayRef<FunctionDecl *> InheritedConstructors;
    llvm::ArrayRef<TemplateDecl *> InheritedConstructorTemplates;
    FunctionDecl *DefaultFromTemplate = nullptr;
    llvm::ArrayRef<EnumDecl *> Enums;
    llvm::ArrayRef<AliasDecl *> Aliases;
    llvm::ArrayRef<RecordDecl *> Nested;
    llvm::ArrayRef<TemplateDecl *> NestedTemplates;
    llvm::ArrayRef<UsingMember *> Usings;
    llvm::ArrayRef<VarDecl *> StaticVars;
    llvm::ArrayRef<StaticAssertStmt *> StaticAsserts;
    llvm::ArrayRef<FunctionDecl *> Friends;
    llvm::ArrayRef<FriendType> FriendTypes;
    llvm::ArrayRef<TemplateDecl *> FriendFunctionTemplates;
    llvm::ArrayRef<const TemplateDecl *> GrantedFriendTemplates;
    llvm::ArrayRef<FriendMember> FriendMembers;
    llvm::ArrayRef<FriendTemplateName> FriendTemplateNames;
    llvm::ArrayRef<const RecordDecl *> FriendClasses;
    llvm::ArrayRef<const TemplateDecl *> FriendClassTemplates;
    llvm::ArrayRef<const FunctionDecl *> FriendFunctions;
    FunctionDecl *Destructor = nullptr;
    FunctionDecl *CopyCtor = nullptr;
    FunctionDecl *MoveCtor = nullptr;
    FunctionDecl *CopyAssign = nullptr;
    FunctionDecl *MoveAssign = nullptr;
    uint8_t DeletedSpecial = 0;
    TagKind Tag = TagKind::Struct;
    bool Valid = true;
    bool VTableBuilt = false;
    bool LayoutFinal = false;
    bool Final = false;
    llvm::ArrayRef<const FunctionDecl *> VTable;
    const FunctionDecl *PureFunction = nullptr;
  };
  Contents &in() {
    make();
    return Inside;
  }
  const Contents &in() const {
    make();
    return Inside;
  }
  void makeNow() const;
  Contents Inside;
  const PendingClasses *Pending = nullptr;
  const RecordDecl *WrittenAs = nullptr;
  const ClosureInfo *Closure = nullptr;
  const LocalClassInfo *Local = nullptr;
  bool isLocalTemplated() const;
  const RecordDecl *ParentClass = nullptr;
  const FieldDecl *UnionMember = nullptr;
  AccessSpecifier Access = AccessSpecifier::Public;
  QualType Ty;
  bool IsDefined = true;
  bool IsSpecialization = false;
  bool IsVariableTemplate = false;
  llvm::StringRef SpecQualifier;
  llvm::ArrayRef<TypeRepr *> SpecArgs;
  llvm::StringRef SpecOwner;
};

/// "import net.http;" at the top of a file.
struct ImportDecl {
  /// The module's name as a namespace: "net::http".
  llvm::StringRef Namespace;
  llvm::SMLoc Loc;
  llvm::SMRange Range;
  /// The module the name refers to. Set when the module has been loaded;
  /// null if it could not be.
  const ModuleDecl *Target = nullptr;
  /// "export import a.b;": a file that imports this module can use a.b too.
  bool Exported = false;
  /// Not written in the file: a module it imports exports the import. Loc
  /// and Range are those of the import that is written.
  bool Implied = false;
};

/// "namespace h = net::http;" at namespace scope: "h::get" in this file is
/// "net::http::get". The parser puts the module in place of it.
struct NamespaceAlias {
  llvm::StringRef Name;
  /// With the aliases in it replaced.
  llvm::StringRef Target;
  llvm::SMLoc Loc;
};

/// The root of the tree: everything declared in one source file.
class TranslationUnit {
public:
  explicit TranslationUnit(llvm::ArrayRef<Decl *> Decls,
                           llvm::MutableArrayRef<ImportDecl> Imports = {},
                           llvm::ArrayRef<llvm::StringRef> TravellingNames = {},
                           llvm::ArrayRef<NamespaceAlias> Aliases = {},
                           llvm::SMRange Extent = {})
      : Decls(Decls), Imports(Imports), TravellingNames(TravellingNames),
        Aliases(Aliases), Extent(Extent) {}
  llvm::ArrayRef<Decl *> getDecls() const { return Decls; }
  /// The imports of this file. They apply to this file only (spec §2.2).
  /// Those the imported modules export are among them, at the end.
  llvm::MutableArrayRef<ImportDecl> getImports() const { return Imports; }
  /// Every identifier written in code of this file that other modules
  /// compile: templates, and default member initializers. Sorted, each
  /// once. A function with one of these names can be called from another
  /// module without being exported (spec §2.7).
  llvm::ArrayRef<llvm::StringRef> getTravellingNames() const {
    return TravellingNames;
  }
  llvm::ArrayRef<NamespaceAlias> getAliases() const { return Aliases; }
  /// The text of the file.
  llvm::SMRange getExtent() const { return Extent; }

private:
  llvm::ArrayRef<Decl *> Decls;
  llvm::MutableArrayRef<ImportDecl> Imports;
  llvm::ArrayRef<llvm::StringRef> TravellingNames;
  llvm::ArrayRef<NamespaceAlias> Aliases;
  llvm::SMRange Extent;
};

/// A name for a type. For now only semantic analysis creates these, to
/// say what a template parameter stands for inside an instantiation.
class TypeAliasDecl : public Decl {
public:
  TypeAliasDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, QualType Ty)
      : Decl(K_TypeAlias, Name, NameLoc, {NameLoc, NameLoc}), Ty(Ty) {}
  QualType getType() const { return Ty; }
  static bool classof(const Decl *D) { return D->getKind() == K_TypeAlias; }

private:
  QualType Ty;
};

/// What the name of a parameter pack stands for inside an instantiation:
/// one declaration for each element. For "typename... Ts" they are
/// TypeAliasDecls, for "size_t... Ns" ConstantDecls, for the function
/// parameters "Ts... args" the ParamDecls of the function.
class PackDecl : public Decl {
public:
  PackDecl(llvm::StringRef Name, llvm::SMLoc NameLoc,
           llvm::ArrayRef<Decl *> Elements)
      : Decl(K_Pack, Name, NameLoc, {NameLoc, NameLoc}), Elements(Elements) {}
  llvm::ArrayRef<Decl *> getElements() const { return Elements; }
  static bool classof(const Decl *D) { return D->getKind() == K_Pack; }

private:
  llvm::ArrayRef<Decl *> Elements;
};

/// A name for a value that is known while compiling. Inside an
/// instantiation, a template parameter like "size_t N" is one.
class ConstantDecl : public Decl {
public:
  ConstantDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, QualType Ty,
               uint64_t Value)
      : ConstantDecl(Name, NameLoc, TemplateArg::value(Ty, Value)) {}
  ConstantDecl(llvm::StringRef Name, llvm::SMLoc NameLoc,
               const TemplateArg &Arg)
      : Decl(K_Constant, Name, NameLoc, {NameLoc, NameLoc}), Arg(Arg) {}
  QualType getType() const { return Arg.Ty; }
  /// Zero-extended to 64 bits. Not for one with an Other value.
  uint64_t getValue() const { return Arg.Value; }
  const TemplateArg &getArg() const { return Arg; }
  static bool classof(const Decl *D) { return D->getKind() == K_Constant; }

private:
  TemplateArg Arg;
};

/// One parameter of a template: "typename T", or a value, "size_t N".
struct TemplateParam {
  llvm::StringRef Name;
  /// For a value: its type as written, "auto" if the argument decides it.
  /// Which type that is, semantic analysis finds out in the module of the
  /// template (Sema::valueParamType).
  TypeRepr *ValueType = nullptr;
  /// "typename... Ts": any number of arguments, also none. Only the last
  /// parameter can be one.
  bool IsPack = false;
  /// "typename D = default_delete<T>", "size_t N = 16": the argument when
  /// none is written. It can name the parameters before it. A value is a
  /// ValueTypeRepr, as among written arguments.
  TypeRepr *Default = nullptr;
  /// "template<typename T, T... Is>", "template<size_t N, Str<N> S>": the
  /// type of the value names a parameter before it, so it is known only with
  /// the arguments (Sema::valueParamType).
  bool TypeNamesParam = false;
};

/// "template<typename T> ..." in front of a class or a function (spec §8).
///
/// A template is kept as the tokens of the declaration it describes. Each
/// set of template arguments gets its own syntax tree, parsed from those
/// tokens again and then checked like code written by hand, with the
/// parameter names standing for the argument types. So semantic analysis
/// and code generation never see a type that is not known yet.
///
/// The pattern is the tree from parsing the declaration once where it is
/// written. It reports syntax errors and tells what the template looks
/// like: whether it is a class, and for a function, the parameter types
/// that template arguments are deduced from. It is never checked.
class TemplateDecl : public Decl {
public:
  TemplateDecl(llvm::StringRef Name, llvm::SMLoc NameLoc,
               llvm::ArrayRef<TemplateParam> Params, Decl *Pattern,
               llvm::SMRange Range)
      : Decl(K_Template, Name, NameLoc, Range), Params(Params),
        Pattern(Pattern) {}

  llvm::ArrayRef<TemplateParam> getParams() const { return Params; }
  /// The class or function as it is written, with the parameters still
  /// standing for nothing. Semantic analysis never checks it; it checks
  /// the instantiations made from it (cloneSignature).
  Decl *getPattern() const { return Pattern; }
  bool isClassTemplate() const;
  /// "template<typename R, typename... Args> class function<R(Args...)>":
  /// a class template whose pattern is a specialization of another one,
  /// for the arguments that fit what is written after the name (spec
  /// §8.3). It has no name of its own; it is found through its primary
  /// template.
  bool isPartialSpecialization() const;
  /// For a partial specialization: the template it specializes. Set by
  /// semantic analysis.
  const TemplateDecl *getPrimary() const { return Primary; }
  void setPrimary(const TemplateDecl *T) { Primary = T; }
  /// "template<typename T> using Vec = vector<T>;"
  bool isAliasTemplate() const;
  /// The file the template is written in, set by semantic analysis. Names
  /// in the template mean what they mean there.
  TranslationUnit *getFile() const { return File; }
  void setFile(TranslationUnit *TU) { File = TU; }

  /// "template<typename T> requires C<T>": what the template arguments
  /// have to satisfy (spec §8.7). Null if nothing is required.
  Expr *getRequiresClause() const { return Requires; }
  void setRequiresClause(Expr *E) { Requires = E; }
  /// Whether part of the clause was written after the parameters of the
  /// function, where it can name them: "T f(T a) requires requires { a.x; }".
  bool clauseNamesParams() const { return ClauseNamesParams; }
  void setClauseNamesParams() { ClauseNamesParams = true; }

  /// For a template declared inside a class: that class. That is
  /// the class as written, or one made from a class template, whose
  /// template arguments the member template sees as well. The pattern's
  /// own parent is the class as written. Null for a template at
  /// namespace scope.
  const RecordDecl *getOuterClass() const { return OuterClass; }
  void setOuterClass(const RecordDecl *R) { OuterClass = R; }
  /// For one declared inside a class: who can name it.
  AccessSpecifier getAccess() const;

  /// For a function that stands for one way of making an object of a class
  /// template (ClassDeduction.cpp): that template, whose parameters are the
  /// first ones of this.
  const TemplateDecl *getGuideFor() const { return GuideFor; }
  /// What the guide is made from. Between two that fit equally well the
  /// later kind is chosen ([over.match.best]).
  enum class GuideKind : uint8_t { ConstructorTemplate, Constructor, Copy };
  GuideKind getGuideKind() const { return Guide; }
  void setGuideFor(const TemplateDecl *T, GuideKind K) {
    GuideFor = T;
    Guide = K;
  }

  static bool classof(const Decl *D) { return D->getKind() == K_Template; }

private:
  llvm::ArrayRef<TemplateParam> Params;
  Decl *Pattern;
  bool ClauseNamesParams = false;
  Expr *Requires = nullptr;
  TranslationUnit *File = nullptr;
  const RecordDecl *OuterClass = nullptr;
  const TemplateDecl *Primary = nullptr;
  const TemplateDecl *GuideFor = nullptr;
  GuideKind Guide = GuideKind::Constructor;
};

/// "static_assert(cond, "message");" at namespace scope. It names nothing;
/// it is a declaration so that it is checked with the rest of the module, after
/// the constants, so it may use anything declared anywhere in the module.
class StaticAssertDecl : public Decl {
public:
  StaticAssertDecl(StaticAssertStmt *Assert, llvm::SMRange Range)
      : Decl(K_StaticAssert, "", Range.Start, Range), Assert(Assert) {}
  StaticAssertStmt *getAssert() const { return Assert; }
  static bool classof(const Decl *D) { return D->getKind() == K_StaticAssert; }

private:
  StaticAssertStmt *Assert;
};

/// "template<typename T> concept Hashable = ...;": a name for a condition
/// on template arguments (spec §8.7). Nothing is ever made from it; it is
/// asked whether it holds for given arguments.
class ConceptDecl : public Decl {
public:
  ConceptDecl(llvm::StringRef Name, llvm::SMLoc NameLoc,
              llvm::ArrayRef<TemplateParam> Params, Expr *Constraint,
              llvm::SMRange Range)
      : Decl(K_Concept, Name, NameLoc, Range), Params(Params),
        Constraint(Constraint) {}
  llvm::ArrayRef<TemplateParam> getParams() const { return Params; }
  Expr *getConstraint() const { return Constraint; }
  /// The file it is written in: names in it mean what they mean there.
  TranslationUnit *getFile() const { return File; }
  void setFile(TranslationUnit *TU) { File = TU; }
  static bool classof(const Decl *D) { return D->getKind() == K_Concept; }

private:
  llvm::ArrayRef<TemplateParam> Params;
  Expr *Constraint;
  TranslationUnit *File = nullptr;
};

/// "using Id = uint64_t;": another name for a type (spec §4.7). After
/// "template<typename T>" it is what an alias template describes, and the
/// type depends on the template arguments; nothing is ever made from it,
/// the name with arguments simply stands for the type.
class AliasDecl : public Decl {
public:
  AliasDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, TypeRepr *Target,
            llvm::SMRange Range)
      : Decl(K_Alias, Name, NameLoc, Range), Target(Target) {}
  TypeRepr *getTarget() const { return Target; }
  /// The file it is written in: names in it mean what they mean there.
  TranslationUnit *getFile() const { return File; }
  void setFile(TranslationUnit *TU) { File = TU; }

  /// The type, for an alias that is not a template. Null until it has
  /// been resolved, and if it could not be.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  /// For an alias declared inside a class ("using value_type = T;"):
  /// the class, and who may name it.
  const RecordDecl *getParentClass() const { return ParentClass; }
  void setParentClass(const RecordDecl *R) { ParentClass = R; }
  AccessSpecifier getAccess() const { return Access; }
  void setAccess(AccessSpecifier A) { Access = A; }

  static bool classof(const Decl *D) { return D->getKind() == K_Alias; }

private:
  TypeRepr *Target;
  TranslationUnit *File = nullptr;
  QualType Ty;
  const RecordDecl *ParentClass = nullptr;
  AccessSpecifier Access = AccessSpecifier::Public;
};

class EnumDecl;

/// One name of an enum: "Red", or "Red = 4".
class EnumeratorDecl : public Decl {
public:
  EnumeratorDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, Expr *Init,
                 llvm::SMRange Range)
      : Decl(K_Enumerator, Name, NameLoc, Range), Init(Init) {}
  /// The value as written, or null: one more than the name before it.
  Expr *getInit() const { return Init; }
  const EnumDecl *getParent() const { return Parent; }
  void setParent(const EnumDecl *E) { Parent = E; }
  /// The value as the underlying type holds it: its low bits, the rest
  /// zero. Set when the enum is completed.
  uint64_t getValue() const { return Value; }
  void setValue(uint64_t V) { Value = V; }
  /// Whether the value has been worked out.
  bool isValued() const { return Valued; }
  void setValued(bool V = true) { Valued = V; }
  /// An error left it without one: getValue is a guess, for the names that
  /// follow, and no code may use it.
  bool isGuessed() const { return Guessed; }
  void setGuessed() { Guessed = true; }
  static bool classof(const Decl *D) { return D->getKind() == K_Enumerator; }

private:
  Expr *Init;
  const EnumDecl *Parent = nullptr;
  uint64_t Value = 0;
  bool Valued = false;
  bool Guessed = false;
};

/// "enum class Color : uint8_t { Red, Green, Blue };" (spec §4.6).
class EnumDecl : public Decl {
public:
  EnumDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, TypeRepr *Underlying,
           llvm::ArrayRef<EnumeratorDecl *> Enumerators, llvm::SMRange Range)
      : Decl(K_Enum, Name, NameLoc, Range), UnderlyingRepr(Underlying),
        Enumerators(Enumerators) {}
  /// The type after ':' as written, or null for the default, int32_t.
  TypeRepr *getUnderlyingRepr() const { return UnderlyingRepr; }
  llvm::ArrayRef<EnumeratorDecl *> getEnumerators() const { return Enumerators; }
  const EnumeratorDecl *findEnumerator(llvm::StringRef Name) const {
    for (const EnumeratorDecl *E : Enumerators)
      if (E->getName() == Name)
        return E;
    return nullptr;
  }
  /// The file it is written in: names in it mean what they mean there.
  TranslationUnit *getFile() const { return File; }
  void setFile(TranslationUnit *TU) { File = TU; }

  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  /// The integer type the values are stored as. int32_t until what is
  /// written has been looked at, and if it is not usable.
  QualType getUnderlyingType() const { return Underlying; }
  void setUnderlyingType(QualType T) { Underlying = T; }

  /// "geom::Color"; just the name in the root module.
  std::string getQualifiedName() const;

  /// For an enum declared inside a function: the function, and the
  /// position of the enum among those of that function. Two functions
  /// can each have an enum of the same name, and so can two blocks of one
  /// function; this is what tells them apart in symbol names.
  const FunctionDecl *getLocalFunction() const { return LocalFunction; }
  unsigned getLocalIndex() const { return LocalIndex; }
  void setLocal(const FunctionDecl *F, unsigned Index) {
    LocalFunction = F;
    LocalIndex = Index;
  }
  /// For an enum declared inside a class: the class, and who may name
  /// the enum.
  const RecordDecl *getParentClass() const { return ParentClass; }
  void setParentClass(const RecordDecl *R) { ParentClass = R; }
  AccessSpecifier getAccess() const { return Access; }
  void setAccess(AccessSpecifier A) { Access = A; }

  static bool classof(const Decl *D) { return D->getKind() == K_Enum; }

private:
  TypeRepr *UnderlyingRepr;
  llvm::ArrayRef<EnumeratorDecl *> Enumerators;
  TranslationUnit *File = nullptr;
  QualType Ty;
  QualType Underlying;
  const FunctionDecl *LocalFunction = nullptr;
  unsigned LocalIndex = 0;
  const RecordDecl *ParentClass = nullptr;
  AccessSpecifier Access = AccessSpecifier::Public;
};

/// A new enum with the names of Pattern, without a type or values yet.
/// The expressions that give the values are shared.
EnumDecl *cloneEnum(const EnumDecl *Pattern, ASTContext &Ctx);

/// The "operator==" that goes with Order, a defaulted "operator<=>": the
/// same declaration but for the name and the return type.
FunctionDecl *makeImpliedEquality(const FunctionDecl *Order, ASTContext &Ctx);

/// Makes the declaration that an instantiation of a template is, from the
/// template's pattern.
///
/// What depends on the template arguments is the types in the signature:
/// those of parameters, return values and data members. So the
/// declarations that carry them are made anew - the class or function, its
/// parameters, the members of a class - with no types yet. Everything
/// below them is shared with the pattern and with every other
/// instantiation: the type expressions as written, the function bodies and
/// the default member initializers. What those mean for one instantiation
/// is a typed tree of its own (hir/Hir.h).
/// How many elements the parameter packs of a template have for one
/// instantiation. A template has one pack, except a partial
/// specialization, which can have several ("template<typename... As,
/// typename... Bs> struct concat<list<As...>, list<Bs...>>"): those are
/// told apart by name.
class PackSizes {
public:
  PackSizes(unsigned Size = 0) : Size(Size) {}
  void set(llvm::StringRef Pack, unsigned N) { Named.push_back({Pack, N}); }
  /// Those of Other as well: a member template's and its class's.
  void append(const PackSizes &Other) {
    Named.append(Other.Named.begin(), Other.Named.end());
  }
  /// The size of a declaration expanded over Packs: "Ts... elems;".
  /// Packs expanded together have the same size.
  unsigned of(llvm::ArrayRef<llvm::StringRef> Packs) const {
    for (llvm::StringRef P : Packs)
      for (const auto &[Name, N] : Named)
        if (Name == P)
          return N;
    return Size;
  }

private:
  unsigned Size;
  llvm::SmallVector<std::pair<llvm::StringRef, unsigned>, 2> Named;
};

/// The arguments of each of Params, from Args as an instance keeps them:
/// in the order of the parameters, a pack as its elements, and a pack
/// that is not the last parameter with its length in front of them.
llvm::SmallVector<llvm::ArrayRef<TemplateArg>, 4>
argsByParam(llvm::ArrayRef<TemplateParam> Params,
            llvm::ArrayRef<TemplateArg> Args);

/// Gives New, a class made from a template, copies of the members of R,
/// which it is written as. The classes declared inside it are made when they
/// are asked for if Pending says who does that.
void cloneMembers(RecordDecl *New, const RecordDecl *R, ASTContext &Ctx,
                  const PackSizes &Sizes, const PendingClasses *Pending);

/// Sizes: how many elements the parameter packs of the template have for
/// this instantiation; a parameter that is a pack becomes that many.
Decl *cloneSignature(const Decl *Pattern, ASTContext &Ctx,
                     const PackSizes &Sizes = {});

/// A module: all source files in one directory (spec §2.1). It is the unit
/// of compilation, and its name is also the namespace its declarations
/// live in.
/// "using geom::area;": the name area of the module geom is a name of this
/// module, or of the block it is written in, too, whatever it is there: a
/// type, a constant, a concept, or functions that then take part in
/// overload resolution beside those declared here (spec §2.2).
class UsingDecl : public Decl {
public:
  UsingDecl(llvm::StringRef Qualifier, llvm::StringRef Name,
            llvm::SMLoc NameLoc, bool Builtin, llvm::SMRange Range)
      : Decl(K_Using, Name, NameLoc, Range), Qualifier(Qualifier),
        Builtin(Builtin) {}
  /// The module as written: "geom".
  llvm::StringRef getQualifier() const { return Qualifier; }
  /// One of the names of std that the compiler provides, "std::move". The
  /// parser reads its uses.
  bool isBuiltin() const { return Builtin; }

  /// The module, and what the name is there: for functions one of them,
  /// for a name that is itself from a using-declaration what that one
  /// names. Null until semantic analysis has found them, and if there is
  /// no such name.
  const ModuleDecl *getSource() const { return Source; }
  Decl *getTarget() const { return Target; }
  void setTarget(const ModuleDecl *M, Decl *D) {
    Source = M;
    Target = D;
  }
  static bool classof(const Decl *D) { return D->getKind() == K_Using; }

private:
  llvm::StringRef Qualifier;
  bool Builtin;
  const ModuleDecl *Source = nullptr;
  Decl *Target = nullptr;
};

class ModuleDecl {
public:
  /// Namespace is "net::http" for the module in <root>/net/http, and empty
  /// for the root module, which is the global namespace.
  explicit ModuleDecl(std::string Namespace) : Namespace(std::move(Namespace)) {}

  llvm::StringRef getNamespace() const { return Namespace; }
  bool isRoot() const { return Namespace.empty(); }
  /// The name as written after 'import': "net.http".
  std::string getName() const;

  llvm::ArrayRef<TranslationUnit *> getFiles() const { return Files; }
  void addFile(TranslationUnit *TU) { Files.push_back(TU); }

  /// What the module declares at namespace scope, filled in by semantic
  /// analysis: the classes by name, and the functions by name, where
  /// functions sharing a name are overloads. Other modules look names up
  /// here and may use the exported ones.
  llvm::StringMap<RecordDecl *> Classes;
  llvm::StringMap<llvm::SmallVector<FunctionDecl *, 2>> Functions;
  /// The function templates of each name. A name can have functions and
  /// function templates at once; a call chooses among all of them.
  llvm::StringMap<llvm::SmallVector<TemplateDecl *, 1>> FunctionTemplates;
  /// Everything a plain name can mean at namespace scope: classes,
  /// templates, and the first function of each name. This is the outermost
  /// scope of name lookup while the module is checked, and again whenever
  /// one of its templates is instantiated from another module.
  /// For one that a using-declaration brought in it is the declaration of
  /// the other module.
  llvm::StringMap<Decl *> Names;
  /// The using-declarations of each name. A name can have several, and
  /// functions of this module as well.
  llvm::StringMap<llvm::SmallVector<UsingDecl *, 1>> Usings;
  /// Whether other modules can use Name of this one. For functions,
  /// whether they can use one of them.
  bool exports(llvm::StringRef Name) const;
  /// Whether D, what Name is here, is declared here: not by another module
  /// and named here by a using-declaration.
  bool declares(const Decl *D) const { return D->getModule() == this; }
  /// The specializations written in this module that are in effect.
  std::vector<RecordDecl *> Specializations;
  /// The same for partial specializations.
  std::vector<TemplateDecl *> PartialSpecializations;

private:
  std::string Namespace;
  std::vector<TranslationUnit *> Files;
};

/// Whether an object of type T has a 'mutable' member, in it or in one of
/// its members or elements.
bool hasMutableMember(QualType T);

} // namespace kern

#endif
