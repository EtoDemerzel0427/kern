#ifndef KERN_AST_DECL_H
#define KERN_AST_DECL_H

#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace kern {

class CompoundStmt;
class Expr;
class FieldDecl;
class RecordDecl;
class TypeRepr;

/// Base class of everything that introduces a name.
class Decl {
public:
  enum Kind : uint8_t { K_Function, K_Param, K_Var, K_Record, K_Field };

  Kind getKind() const { return TheKind; }
  llvm::SMRange getRange() const { return Range; }
  llvm::SMLoc getLoc() const { return Range.Start; }

  /// Empty for an unnamed parameter.
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }

protected:
  Decl(Kind K, llvm::StringRef Name, llvm::SMLoc NameLoc, llvm::SMRange Range)
      : TheKind(K), Range(Range), Name(Name), NameLoc(NameLoc) {}

private:
  Kind TheKind;
  llvm::SMRange Range;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
};

enum class AccessSpecifier : uint8_t { Public, Protected, Private };

class ParamDecl : public Decl {
public:
  ParamDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
            llvm::SMRange Range)
      : Decl(K_Param, Name, NameLoc, Range), Type(Type) {}
  TypeRepr *getTypeRepr() const { return Type; }
  /// The resolved type. Set by semantic analysis.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  static bool classof(const Decl *D) { return D->getKind() == K_Param; }

private:
  TypeRepr *Type;
  QualType Ty;
};

/// A variable, local or at namespace scope.
class VarDecl : public Decl {
public:
  /// The three ways to write an initializer (spec §3.2).
  enum class InitStyle : uint8_t {
    None,   // T x;
    Copy,   // T x = expr;
    Direct, // T x{args...};
  };

  VarDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
          InitStyle Style, llvm::MutableArrayRef<Expr *> InitArgs,
          bool IsConstexpr,
          llvm::SMRange Range)
      : Decl(K_Var, Name, NameLoc, Range), Type(Type), InitArgs(InitArgs),
        Style(Style), IsConstexpr(IsConstexpr) {}

  TypeRepr *getTypeRepr() const { return Type; }
  /// The resolved type; for "auto", the deduced one. Set by semantic
  /// analysis, and null if the declaration is ill-formed.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  InitStyle getInitStyle() const { return Style; }
  /// One expression for Copy, any number for Direct, none for None.
  llvm::ArrayRef<Expr *> getInitArgs() const { return InitArgs; }
  llvm::MutableArrayRef<Expr *> getMutableInitArgs() { return InitArgs; }
  void setInitArg(unsigned I, Expr *E) { InitArgs[I] = E; }
  /// Replaces the initializer as a whole. Semantic analysis uses this to
  /// rewrite "T x{a, b};" for a class type into "T x = T{a, b};", so that
  /// later stages see a single way of initializing an object from a list.
  void setInit(InitStyle S, llvm::MutableArrayRef<Expr *> Args) {
    Style = S;
    InitArgs = Args;
  }
  bool isConstexpr() const { return IsConstexpr; }
  static bool classof(const Decl *D) { return D->getKind() == K_Var; }

private:
  TypeRepr *Type;
  QualType Ty;
  llvm::MutableArrayRef<Expr *> InitArgs;
  InitStyle Style;
  bool IsConstexpr;
};

/// One entry of a constructor's member initializer list: "x{a}" in
/// "Point(int32_t a) : x{a}, y{0} { }".
struct MemberInit {
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
  /// The values as written.
  llvm::MutableArrayRef<Expr *> Args;
  /// The member being initialized. Set by semantic analysis.
  const FieldDecl *Field = nullptr;
  /// One expression of the member's type that produces its initial value,
  /// built from Args by semantic analysis.
  Expr *Init = nullptr;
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

  //===--- Member functions -----------------------------------------------===//

  /// The class this function is a member of, or null for a free function.
  /// The parser sets it for a function written inside a class; semantic
  /// analysis sets it for "T C::f() { }" once it has found C.
  const RecordDecl *getParent() const { return Parent; }
  void setParent(const RecordDecl *R) { Parent = R; }
  bool isMethod() const { return Parent != nullptr; }
  /// Meaningful for member functions only.
  AccessSpecifier getAccess() const { return Access; }
  void setAccess(AccessSpecifier A) { Access = A; }
  /// Whether the function was declared "... f() const": 'this' points to a
  /// const object and the function may be called on one.
  bool isConst() const { return IsConst; }
  void setConst(bool C) { IsConst = C; }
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
  llvm::MutableArrayRef<MemberInit> getMemberInits() const { return Inits; }
  void setMemberInits(llvm::MutableArrayRef<MemberInit> I) { Inits = I; }
  /// Position among the constructors of the class, in declaration order.
  unsigned getConstructorIndex() const { return CtorIndex; }
  void setConstructorIndex(unsigned I) { CtorIndex = I; }
  /// The declaration inside the class. For "C::f() { }" written outside
  /// the class this is the declaration it defines; otherwise the function
  /// itself. Calls always refer to the canonical declaration.
  const FunctionDecl *getCanonical() const { return Canonical ? Canonical : this; }
  void setCanonical(const FunctionDecl *F) { Canonical = F; }
  /// "= default": the function does what the compiler would generate. For
  /// a copy or move operation that is "do it member by member", which is
  /// expanded where the operation is used; there is no function to call.
  bool isDefaulted() const { return IsDefaulted; }
  void setDefaulted() { IsDefaulted = true; }
  /// For an operator function, the operator's spelling: "+" for
  /// "operator+", "[]" for "operator[]". Empty for every other function.
  /// An operator function is an ordinary function with a special name.
  llvm::StringRef getOperatorSpelling() const;
  bool isOperator() const { return !getOperatorSpelling().empty(); }
  /// Whether the compiler declared it: the copy and move operations of a
  /// class that declares none of its own (spec §5.4).
  bool isImplicit() const { return IsImplicit; }
  void setImplicit() { IsImplicit = true; }

  static bool classof(const Decl *D) { return D->getKind() == K_Function; }

private:
  TypeRepr *ReturnType;
  QualType ReturnTy;
  llvm::ArrayRef<ParamDecl *> Params;
  CompoundStmt *Body;
  const RecordDecl *Parent = nullptr;
  const FunctionDecl *Canonical = nullptr;
  llvm::MutableArrayRef<MemberInit> Inits;
  unsigned CtorIndex = 0;
  FunctionKind FnKind = FunctionKind::Function;
  bool IsDefaulted = false;
  bool IsImplicit = false;
  llvm::StringRef Qualifier;
  llvm::SMLoc QualifierLoc;
  bool IsExternC;
  bool IsVariadic;
  bool IsConst = false;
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
  /// Position among the fields of the class, in declaration order. This is
  /// also the field's position in the object's layout.
  unsigned getIndex() const { return Index; }
  static bool classof(const Decl *D) { return D->getKind() == K_Field; }

private:
  TypeRepr *Type;
  QualType Ty;
  Expr *DefaultInit;
  unsigned Index;
  AccessSpecifier Access;
};

/// A class or struct definition.
class RecordDecl : public Decl {
public:
  RecordDecl(llvm::StringRef Name, llvm::SMLoc NameLoc, bool IsClass,
             llvm::ArrayRef<FieldDecl *> Fields,
             llvm::ArrayRef<FunctionDecl *> Methods,
             llvm::ArrayRef<FunctionDecl *> Constructors,
             FunctionDecl *Destructor, llvm::SMRange Range)
      : Decl(K_Record, Name, NameLoc, Range), Fields(Fields), Methods(Methods),
        Constructors(Constructors), Destructor(Destructor), IsClass(IsClass) {}

  /// Whether it was introduced with 'class' rather than 'struct'. The only
  /// difference is the default access, as in C++.
  bool isClass() const { return IsClass; }
  llvm::ArrayRef<FieldDecl *> getFields() const { return Fields; }
  const FieldDecl *findField(llvm::StringRef Name) const {
    for (const FieldDecl *F : Fields)
      if (F->getName() == Name)
        return F;
    return nullptr;
  }
  /// The member functions declared inside the class, in order.
  llvm::ArrayRef<FunctionDecl *> getMethods() const { return Methods; }
  FunctionDecl *findMethod(llvm::StringRef Name) const {
    for (FunctionDecl *M : Methods)
      if (M->getName() == Name)
        return M;
    return nullptr;
  }

  /// The constructors declared inside the class, in order. A class with
  /// none is an aggregate: it is initialized member by member (spec §5.5).
  llvm::ArrayRef<FunctionDecl *> getConstructors() const { return Constructors; }
  /// The constructor that takes no arguments, or null.
  FunctionDecl *getDefaultConstructor() const {
    for (FunctionDecl *C : Constructors)
      if (C->getParams().empty())
        return C;
    return nullptr;
  }
  /// The destructor the class declares, or null.
  FunctionDecl *getDestructor() const { return Destructor; }

  /// Whether something has to run when an object of this class dies: its
  /// own destructor, or the destructor of a member.
  bool needsDestruction() const;

  //===--- Copy and move --------------------------------------------------===//
  //
  // Each of the four is the one the class declares, or the one the
  // compiler declares for a class that declares none of the five special
  // members (these four and the destructor), or null if the class cannot
  // do that operation. Set by semantic analysis.

  /// T(const T&)
  FunctionDecl *getCopyConstructor() const { return CopyCtor; }
  /// T(T&&)
  FunctionDecl *getMoveConstructor() const { return MoveCtor; }
  /// operator=(const T&)
  FunctionDecl *getCopyAssignment() const { return CopyAssign; }
  /// operator=(T&&)
  FunctionDecl *getMoveAssignment() const { return MoveAssign; }
  void setCopyConstructor(FunctionDecl *F) { CopyCtor = F; }
  void setMoveConstructor(FunctionDecl *F) { MoveCtor = F; }
  void setCopyAssignment(FunctionDecl *F) { CopyAssign = F; }
  void setMoveAssignment(FunctionDecl *F) { MoveAssign = F; }
  /// Whether the class declares any of the five special members itself.
  bool hasUserSpecialMember() const;
  /// Whether copying, moving and assigning an object is the same as
  /// copying its bytes: neither the class nor any member, at any depth,
  /// declares a special member.
  bool hasTrivialCopy() const;

  /// The type this definition introduces. Set by semantic analysis.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  /// False if a field could not be resolved; such a class is not laid out.
  bool isValid() const { return Valid; }
  void setInvalid() { Valid = false; }
  static bool classof(const Decl *D) { return D->getKind() == K_Record; }

private:
  llvm::ArrayRef<FieldDecl *> Fields;
  llvm::ArrayRef<FunctionDecl *> Methods;
  llvm::ArrayRef<FunctionDecl *> Constructors;
  FunctionDecl *Destructor;
  FunctionDecl *CopyCtor = nullptr;
  FunctionDecl *MoveCtor = nullptr;
  FunctionDecl *CopyAssign = nullptr;
  FunctionDecl *MoveAssign = nullptr;
  QualType Ty;
  bool IsClass;
  bool Valid = true;
};

/// The root of the tree: everything declared in one source file.
class TranslationUnit {
public:
  explicit TranslationUnit(llvm::ArrayRef<Decl *> Decls) : Decls(Decls) {}
  llvm::ArrayRef<Decl *> getDecls() const { return Decls; }

private:
  llvm::ArrayRef<Decl *> Decls;
};

} // namespace kern

#endif
