#ifndef KERN_AST_TYPE_H
#define KERN_AST_TYPE_H

#include "ast/TypeRepr.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include <cstdint>
#include <string>

namespace llvm {
class raw_ostream;
}

namespace kern {

class Decl;
class EnumDecl;
class ModuleDecl;
class RecordDecl;
class Type;

/// A type together with its top-level const qualifier.
///
/// "const int32_t" and "int32_t" share one Type object and differ only in
/// this bit, the same split clang makes. Two QualTypes are the same type
/// exactly when they compare equal, because Type objects are unique (see
/// ASTContext).
class QualType {
public:
  QualType() = default;
  QualType(const Type *Ty, bool IsConst = false) : Ty(Ty), Const(IsConst) {}

  /// A null QualType marks an expression whose type could not be computed
  /// because an error was already reported inside it.
  bool isNull() const { return Ty == nullptr; }
  explicit operator bool() const { return Ty != nullptr; }

  const Type *getType() const { return Ty; }
  const Type *operator->() const { return Ty; }
  bool isConst() const { return Const; }

  /// T for "T&", and the type itself for anything else.
  QualType getNonReferenceType() const;

  QualType withConst() const { return QualType(Ty, true); }
  QualType withoutConst() const { return QualType(Ty, false); }

  friend bool operator==(QualType A, QualType B) {
    return A.Ty == B.Ty && A.Const == B.Const;
  }
  friend bool operator!=(QualType A, QualType B) { return !(A == B); }

private:
  const Type *Ty = nullptr;
  bool Const = false;
};

/// A type as the language sees it, as opposed to TypeRepr, which is a type as
/// the programmer wrote it.
///
/// Every distinct type exists exactly once: ASTContext hands out the same
/// object for the same type, so comparing two types is comparing two
/// pointers.
class Type {
public:
  enum Kind : uint8_t {
    K_Builtin,
    K_Pointer,
    K_Reference,
    K_Record,
    K_Enum,
    K_Function,
    K_Array
  };

  Kind getKind() const { return TheKind; }

  bool isBuiltin(BuiltinTypeKind BK) const;
  bool isVoid() const { return isBuiltin(BuiltinTypeKind::Void); }
  bool isBool() const { return isBuiltin(BuiltinTypeKind::Bool); }
  bool isChar() const { return isBuiltin(BuiltinTypeKind::Char); }
  bool isNullPtr() const { return isBuiltin(BuiltinTypeKind::NullPtr); }
  /// int8_t ... uint64_t, size_t, ptrdiff_t. Not bool and not char: Kern
  /// keeps both out of arithmetic (spec §4.1).
  bool isInteger() const;
  bool isSignedInteger() const;
  bool isFloating() const;
  bool isArithmetic() const { return isInteger() || isFloating(); }
  bool isPointer() const { return TheKind == K_Pointer; }
  /// A class or struct. Unlike every other type so far, a value of record
  /// type does not fit in a register and is always handled through memory.
  bool isRecord() const { return TheKind == K_Record; }

  /// An "enum class". Its values are stored as integers, but it is not an
  /// integer type: nothing converts to or from it without a cast.
  bool isEnum() const { return TheKind == K_Enum; }
  /// "R(Args...)": what a function takes and returns. No object has this
  /// type; a pointer to a function does (spec §3.1).
  bool isFunction() const { return TheKind == K_Function; }
  /// A pointer to a function.
  bool isFunctionPointer() const;
  /// "T[N]": N objects of type T one after the other. Only the storage of
  /// std::array has this type (FieldDecl::isArray), and no expression
  /// does: naming that member gives its first element (spec §4.5).
  bool isArray() const { return TheKind == K_Array; }

  /// Width in bits of an integer, bool or char type, or of the integers
  /// an enum is stored as.
  unsigned getIntegerWidth() const;

  /// "T&". Only declarations have reference type: a variable, a parameter,
  /// a function result. An expression never does. Naming a variable of type
  /// "T&" is an lvalue of type T, the same as naming a plain T variable.
  bool isReference() const { return TheKind == K_Reference; }
  bool isRValueReference() const;

  /// For a pointer type, what it points to.
  QualType getPointee() const;
  /// For a reference type, what it refers to.
  QualType getReferent() const;
  /// For a record type, the class definition.
  const RecordDecl *getRecordDecl() const;
  /// For an enum type, its definition.
  const EnumDecl *getEnumDecl() const;
  /// For an array type, the type of its elements and how many there are.
  QualType getElementType() const;
  uint64_t getArraySize() const;

protected:
  explicit Type(Kind K) : TheKind(K) {}

private:
  Kind TheKind;
};

class BuiltinType : public Type {
public:
  explicit BuiltinType(BuiltinTypeKind BK) : Type(K_Builtin), BK(BK) {}
  BuiltinTypeKind getBuiltinKind() const { return BK; }
  static bool classof(const Type *T) { return T->getKind() == K_Builtin; }

private:
  BuiltinTypeKind BK;
};

class PointerType : public Type {
public:
  explicit PointerType(QualType Pointee) : Type(K_Pointer), Pointee(Pointee) {}
  QualType getPointee() const { return Pointee; }
  static bool classof(const Type *T) { return T->getKind() == K_Pointer; }

private:
  QualType Pointee;
};

class ReferenceType : public Type {
public:
  ReferenceType(QualType Referent, bool IsRValue)
      : Type(K_Reference), Referent(Referent), IsRValue(IsRValue) {}
  QualType getReferent() const { return Referent; }
  /// "T&&": a reference that binds to a value about to go away, which
  /// tells the function receiving it that it may take the value's contents.
  bool isRValue() const { return IsRValue; }
  static bool classof(const Type *T) { return T->getKind() == K_Reference; }

private:
  QualType Referent;
  bool IsRValue;
};

/// "T[N]".
class ArrayType : public Type {
public:
  ArrayType(QualType Element, uint64_t Size)
      : Type(K_Array), Element(Element), Size(Size) {}
  QualType getElementType() const { return Element; }
  uint64_t getSize() const { return Size; }
  static bool classof(const Type *T) { return T->getKind() == K_Array; }

private:
  QualType Element;
  uint64_t Size;
};

/// The type of a class or struct. There is one per definition, created
/// together with it.
class RecordType : public Type {
public:
  explicit RecordType(const RecordDecl *D) : Type(K_Record), D(D) {}
  const RecordDecl *getDecl() const { return D; }
  static bool classof(const Type *T) { return T->getKind() == K_Record; }

private:
  const RecordDecl *D;
};

/// The type of an "enum class". One per definition, like a class.
class EnumType : public Type {
public:
  explicit EnumType(const EnumDecl *D) : Type(K_Enum), D(D) {}
  const EnumDecl *getDecl() const { return D; }
  static bool classof(const Type *T) { return T->getKind() == K_Enum; }

private:
  const EnumDecl *D;
};

/// "R(Args...)", and "R(Args..., ...)" for a C function that takes more.
/// Parameter types are without top-level const, as in C++: "void(const
/// int32_t)" is "void(int32_t)".
class FunctionType : public Type {
public:
  FunctionType(QualType Return, llvm::ArrayRef<QualType> Params,
               bool IsVariadic)
      : Type(K_Function), Return(Return), Params(Params),
        IsVariadic(IsVariadic) {}
  QualType getReturnType() const { return Return; }
  llvm::ArrayRef<QualType> getParams() const { return Params; }
  bool isVariadic() const { return IsVariadic; }
  static bool classof(const Type *T) { return T->getKind() == K_Function; }

private:
  QualType Return;
  llvm::ArrayRef<QualType> Params;
  bool IsVariadic;
};

/// T without the arrays around it: the type of each object in it.
QualType getBaseElementType(QualType T);

/// The type whose values are what a value of T is made of: the
/// underlying integer type for an enum, T itself for everything else.
/// The stages after semantic analysis only ever see this one.
QualType getRepresentation(QualType T);

struct ConstValue;
struct TemplateValue;

/// What a template parameter stands for in one instantiation: a type for
/// "typename T", a value for a parameter such as "size_t N".
struct TemplateArg {
  /// The type, or the type of the value.
  QualType Ty;
  /// The value of an integer, bool, char or enum, zero-extended to 64 bits.
  uint64_t Value = 0;
  /// Any other value: a floating-point number, a pointer, an object. There
  /// is one for equal values, so comparing the pointers compares them.
  const TemplateValue *Other = nullptr;
  bool IsValue = false;

  TemplateArg() = default;
  TemplateArg(QualType T) : Ty(T) {}
  static TemplateArg value(QualType T, uint64_t V) {
    TemplateArg A(T);
    A.Value = V;
    A.IsValue = true;
    return A;
  }
  static TemplateArg value(QualType T, const TemplateValue *V) {
    TemplateArg A = value(T, uint64_t(0));
    A.Other = V;
    return A;
  }
  /// Nothing yet: not written, not worked out, or ill-formed.
  bool isNull() const { return Ty.isNull(); }

  friend bool operator==(const TemplateArg &A, const TemplateArg &B) {
    return A.Ty == B.Ty && A.Value == B.Value && A.Other == B.Other &&
           A.IsValue == B.IsValue;
  }
};

/// How many bytes an object of a type takes, padding at the end
/// included, and what its address must be a multiple of.
struct TypeLayout {
  uint64_t Size = 0;
  uint64_t Align = 1;
};

/// The layout of an object type. That of a class is the one clang gives
/// it (RecordLayout, spec §5.7). Only 64-bit targets are supported.
TypeLayout getLayout(QualType T);
/// Whether the layout of T can be computed: no member, at any depth,
/// failed to get a type.
bool hasLayout(QualType T);
/// The room R takes as a base: without its virtual bases and without the
/// tail padding that may hold members of the class derived from it.
TypeLayout getBaseLayout(const RecordDecl *R);
TypeLayout getScalarLayout(QualType T);

/// A class, not a union, that has no data: no members, or only members
/// that take no room (FieldDecl::takesNoRoom). An object of it is still
/// one byte, which nothing reads or writes.
bool isEmptyClass(QualType T);

/// "auto", "const auto*", "auto&": what the type is stays open until
/// something is matched against it (Sema::deducePlaceholder).
bool hasPlaceholder(QualType T);

/// Calls Visit for every class and enum that T is made of: T itself,
/// what it points or refers to, and the template arguments of each such
/// class, at any depth. Visit gets the module the type is named after and
/// its name, which for a class made from a template is the template's.
/// Stops and returns true as soon as Visit does.
///
/// These are the types whose modules have a say about T: a
/// specialization for T is written in one of them (spec §8.3), and so is
/// an operator function that takes a T (spec §5.6).
bool forEachUserTypeIn(
    QualType T,
    llvm::function_ref<bool(const ModuleDecl *Home, llvm::StringRef Name)>
        Visit);

/// The same walk with the declarations themselves: Visit gets each class
/// or enum T is made of that is not declared inside a class, and for one
/// that is, the outermost class around it instead. A class made from a
/// template comes with its own declaration, then those of its template
/// arguments.
bool forEachTypeDeclIn(QualType T,
                       llvm::function_ref<bool(const Decl *D)> Visit);

/// Prints the type the way it is written in source: "const char*".
void printType(QualType T, llvm::raw_ostream &OS);
std::string toString(QualType T);
/// A type the way it is written; a value as it could be written: "4",
/// "true", "Color::Red", "&count", "Point{1, 2}".
std::string toString(const TemplateArg &A);
/// The value of a constant of type T.
std::string toString(const ConstValue *V, QualType T);

} // namespace kern

#endif
