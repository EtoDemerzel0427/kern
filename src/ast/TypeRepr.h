#ifndef KERN_AST_TYPEREPR_H
#define KERN_AST_TYPEREPR_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace llvm {
class raw_ostream;
}

namespace kern {

class Expr;

enum class BuiltinTypeKind : uint8_t {
  Void,
  Bool,
  Char,
  Int8,
  Int16,
  Int32,
  Int64,
  UInt8,
  UInt16,
  UInt32,
  UInt64,
  Size,
  PtrDiff,
  Float,
  Double,
  Auto,    // only written in source; never the type of anything
  NullPtr, // the type of nullptr, "nullptr_t"
};

const char *getBuiltinTypeName(BuiltinTypeKind Kind);

/// A type as it was written in the source: "const char*", "int32_t".
///
/// This is syntax only. What the type means (its size, whether two of them
/// are the same type) is decided by semantic analysis, which will map each
/// TypeRepr to a canonical type of its own.
class TypeRepr {
public:
  enum Kind : uint8_t {
    K_Builtin,
    K_Named,
    K_Pointer,
    K_Reference,
    K_Value,
    K_PackExpansion,
    K_PackIndex,
    K_Function,
    K_Decltype
  };

  Kind getKind() const { return TheKind; }
  bool isConst() const { return IsConst; }
  llvm::SMRange getRange() const { return Range; }
  /// "C auto", "C<A> decltype(auto)": the condition "C<auto, A>" on the
  /// type worked out for the placeholder, in which the name "auto" stands
  /// for that type (Sema::checkPlaceholder). Null without one.
  Expr *getPlaceholderConstraint() const { return Constraint; }
  void setPlaceholderConstraint(Expr *E) { Constraint = E; }

protected:
  TypeRepr(Kind K, bool IsConst, llvm::SMRange Range)
      : TheKind(K), IsConst(IsConst), Range(Range) {}

private:
  Kind TheKind;
  bool IsConst;
  llvm::SMRange Range;
  Expr *Constraint = nullptr;
};

class BuiltinTypeRepr : public TypeRepr {
public:
  BuiltinTypeRepr(BuiltinTypeKind BK, bool IsConst, llvm::SMRange Range)
      : TypeRepr(K_Builtin, IsConst, Range), BK(BK) {}

  BuiltinTypeKind getBuiltinKind() const { return BK; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Builtin; }

private:
  BuiltinTypeKind BK;
};

/// A type referred to by name: a class or struct. Which declaration the name
/// means is found by semantic analysis.
class NamedTypeRepr : public TypeRepr {
public:
  NamedTypeRepr(llvm::StringRef Name, bool IsConst, llvm::SMRange Range,
                llvm::StringRef Qualifier = {},
                llvm::ArrayRef<TypeRepr *> TemplateArgs = {},
                bool HasTemplateArgs = false, const TypeRepr *Outer = nullptr)
      : TypeRepr(K_Named, IsConst, Range), Name(Name), Qualifier(Qualifier),
        TemplateArgs(TemplateArgs), Outer(Outer),
        HasTemplateArgs(HasTemplateArgs) {}

  /// For "Token::Kind", a type declared inside a class: the class,
  /// "Token". The name is then looked up among its members. Null for a
  /// name that stands on its own.
  const TypeRepr *getOuter() const { return Outer; }

  llvm::StringRef getName() const { return Name; }
  /// For "net::http::Response": the module, "net::http". Empty for a name
  /// written on its own.
  llvm::StringRef getQualifier() const { return Qualifier; }
  /// For "vector<int32_t>": the types between the angle brackets.
  bool hasTemplateArgs() const { return HasTemplateArgs; }
  llvm::ArrayRef<TypeRepr *> getTemplateArgs() const { return TemplateArgs; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Named; }

private:
  llvm::StringRef Name;
  llvm::StringRef Qualifier;
  llvm::ArrayRef<TypeRepr *> TemplateArgs;
  const TypeRepr *Outer;
  bool HasTemplateArgs;
};

/// Not a type: a value between the angle brackets of a template, the 4
/// of "buffer<int32_t, 4>". It stands where a type could stand, so the
/// arguments of a template are one list.
class ValueTypeRepr : public TypeRepr {
public:
  ValueTypeRepr(Expr *Value, llvm::SMRange Range)
      : TypeRepr(K_Value, /*IsConst=*/false, Range), Value(Value) {}

  Expr *getValue() const { return Value; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Value; }

private:
  Expr *Value;
};

/// "Ts..." between the angle brackets of a template: one argument for
/// each element of the parameter packs the pattern names (spec §8.5).
class PackExpansionTypeRepr : public TypeRepr {
public:
  PackExpansionTypeRepr(TypeRepr *Pattern, llvm::ArrayRef<llvm::StringRef> Packs,
                        llvm::SMRange Range)
      : TypeRepr(K_PackExpansion, /*IsConst=*/false, Range), Pattern(Pattern),
        Packs(Packs) {}

  /// A type, or a value (ValueTypeRepr) for a pack of values.
  TypeRepr *getPattern() const { return Pattern; }
  /// The names in the pattern that were parameter packs where it was
  /// parsed, those inside an expansion of its own left out.
  llvm::ArrayRef<llvm::StringRef> getPacks() const { return Packs; }

  static bool classof(const TypeRepr *T) {
    return T->getKind() == K_PackExpansion;
  }

private:
  TypeRepr *Pattern;
  llvm::ArrayRef<llvm::StringRef> Packs;
};

/// "Ts...[I]": element number I of a pack of types.
class PackIndexTypeRepr : public TypeRepr {
public:
  PackIndexTypeRepr(llvm::StringRef Name, bool IsConst, Expr *Index,
                    llvm::SMRange Range)
      : TypeRepr(K_PackIndex, IsConst, Range), Name(Name), Index(Index) {}

  llvm::StringRef getName() const { return Name; }
  /// A constant expression.
  Expr *getIndex() const { return Index; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_PackIndex; }

private:
  llvm::StringRef Name;
  Expr *Index;
};

/// "T*". isConst() says whether the pointer itself is const ("T* const").
class PointerTypeRepr : public TypeRepr {
public:
  PointerTypeRepr(TypeRepr *Pointee, bool IsConst, llvm::SMRange Range)
      : TypeRepr(K_Pointer, IsConst, Range), Pointee(Pointee) {}

  TypeRepr *getPointee() const { return Pointee; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Pointer; }

private:
  TypeRepr *Pointee;
};

/// "T&". A reference is never const itself, so isConst() is always false.
class ReferenceTypeRepr : public TypeRepr {
public:
  ReferenceTypeRepr(TypeRepr *Referent, bool IsRValue, llvm::SMRange Range)
      : TypeRepr(K_Reference, /*IsConst=*/false, Range), Referent(Referent),
        IsRValue(IsRValue) {}

  TypeRepr *getReferent() const { return Referent; }
  /// "T&&" rather than "T&".
  bool isRValue() const { return IsRValue; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Reference; }

private:
  TypeRepr *Referent;
  bool IsRValue;
};

/// "R(A, B)", a function type: in "using Callback = void(*)(int32_t);" and
/// as a template argument, "std::function<int32_t(int32_t)>" (spec §3.1).
/// A parameter may be a pack expansion, "R(Args...)".
class FunctionTypeRepr : public TypeRepr {
public:
  FunctionTypeRepr(TypeRepr *Return, llvm::ArrayRef<TypeRepr *> Params,
                   llvm::ArrayRef<llvm::StringRef> Names, bool IsVariadic,
                   llvm::SMRange Range)
      : TypeRepr(K_Function, /*IsConst=*/false, Range), Return(Return),
        Params(Params), Names(Names), IsVariadic(IsVariadic) {}

  TypeRepr *getReturnType() const { return Return; }
  llvm::ArrayRef<TypeRepr *> getParams() const { return Params; }
  llvm::ArrayRef<llvm::StringRef> getParamNames() const { return Names; }
  /// The name written with parameter I, which only a 'decltype' in the
  /// ones after it can use. Empty if there is none, or a pack is in front
  /// of it.
  llvm::StringRef getParamName(size_t I) const {
    return I < Names.size() ? Names[I] : llvm::StringRef();
  }
  /// "...", for a C function that takes more arguments.
  bool isVariadic() const { return IsVariadic; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Function; }

private:
  TypeRepr *Return;
  llvm::ArrayRef<TypeRepr *> Params;
  llvm::ArrayRef<llvm::StringRef> Names;
  bool IsVariadic;
};

/// "decltype(e)": the type of an expression, which is not evaluated. As
/// in C++, a name of a variable or of a member written on its own gives
/// the type it was declared with; anything else, "decltype((x))"
/// included, gives "T&" for an lvalue, "T&&" for an xvalue and "T" for
/// a prvalue.
class DecltypeTypeRepr : public TypeRepr {
public:
  DecltypeTypeRepr(Expr *Operand, bool IsConst, llvm::SMRange Range)
      : TypeRepr(K_Decltype, IsConst, Range), Operand(Operand) {}

  /// Null for "decltype(auto)".
  Expr *getOperand() const { return Operand; }
  /// "decltype(auto)": the type of the initializer or of what is
  /// returned, by the rules of decltype.
  bool isAuto() const { return !Operand; }

  static bool classof(const TypeRepr *T) { return T->getKind() == K_Decltype; }

private:
  Expr *Operand;
};

/// The "auto" or "decltype(auto)" in "const auto*&", or null if every part
/// of the type is written.
const TypeRepr *findPlaceholder(const TypeRepr *T);

/// Prints the type the way a C++ programmer would write it.
void printTypeRepr(const TypeRepr *T, llvm::raw_ostream &OS);

} // namespace kern

#endif
