#include "ast/Type.h"

#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;

bool Type::isBuiltin(BuiltinTypeKind BK) const {
  const auto *B = dyn_cast<BuiltinType>(this);
  return B && B->getBuiltinKind() == BK;
}

bool Type::isInteger() const {
  const auto *B = dyn_cast<BuiltinType>(this);
  return B && B->getBuiltinKind() >= BuiltinTypeKind::Int8 &&
         B->getBuiltinKind() <= BuiltinTypeKind::PtrDiff;
}

bool Type::isSignedInteger() const {
  const auto *B = dyn_cast<BuiltinType>(this);
  if (!B)
    return false;
  switch (B->getBuiltinKind()) {
  case BuiltinTypeKind::Int8:
  case BuiltinTypeKind::Int16:
  case BuiltinTypeKind::Int32:
  case BuiltinTypeKind::Int64:
  case BuiltinTypeKind::PtrDiff:
    return true;
  default:
    return false;
  }
}

bool Type::isFloating() const {
  return isBuiltin(BuiltinTypeKind::Float) ||
         isBuiltin(BuiltinTypeKind::Double);
}

unsigned Type::getIntegerWidth() const {
  if (const auto *E = dyn_cast<EnumType>(this))
    return E->getDecl()->getUnderlyingType()->getIntegerWidth();
  switch (cast<BuiltinType>(this)->getBuiltinKind()) {
  case BuiltinTypeKind::Bool:
  case BuiltinTypeKind::Char:
  case BuiltinTypeKind::Int8:
  case BuiltinTypeKind::UInt8:
    return 8;
  case BuiltinTypeKind::Int16:
  case BuiltinTypeKind::UInt16:
    return 16;
  case BuiltinTypeKind::Int32:
  case BuiltinTypeKind::UInt32:
    return 32;
  case BuiltinTypeKind::Int64:
  case BuiltinTypeKind::UInt64:
  // Only 64-bit targets are supported for now.
  case BuiltinTypeKind::Size:
  case BuiltinTypeKind::PtrDiff:
    return 64;
  default:
    llvm_unreachable("not an integer-like type");
  }
}

QualType Type::getPointee() const { return cast<PointerType>(this)->getPointee(); }

QualType Type::getElementType() const {
  return cast<ArrayType>(this)->getElementType();
}

uint64_t Type::getArraySize() const { return cast<ArrayType>(this)->getSize(); }

QualType kern::getBaseElementType(QualType T) {
  while (T && T->isArray())
    T = T->getElementType();
  return T;
}

bool Type::isRValueReference() const {
  const auto *R = dyn_cast<ReferenceType>(this);
  return R && R->isRValue();
}

QualType Type::getReferent() const {
  return cast<ReferenceType>(this)->getReferent();
}

QualType QualType::getNonReferenceType() const {
  return Ty && Ty->isReference() ? Ty->getReferent() : *this;
}

const RecordDecl *Type::getRecordDecl() const {
  return cast<RecordType>(this)->getDecl();
}

const EnumDecl *Type::getEnumDecl() const {
  return cast<EnumType>(this)->getDecl();
}

QualType kern::getRepresentation(QualType T) {
  if (T.isNull() || !T->isEnum())
    return T;
  QualType U = T->getEnumDecl()->getUnderlyingType();
  return T.isConst() ? U.withConst() : U;
}

/// "R(A, B)" with Inner, "*" or "* const" for a pointer, between R and
/// the parameters.
static void printFunctionType(const FunctionType *F, llvm::StringRef Inner,
                              llvm::raw_ostream &OS) {
  printType(F->getReturnType(), OS);
  if (!Inner.empty())
    OS << '(' << Inner << ')';
  OS << '(';
  for (size_t I = 0; I != F->getParams().size(); ++I) {
    if (I)
      OS << ", ";
    printType(F->getParams()[I], OS);
  }
  if (F->isVariadic())
    OS << (F->getParams().empty() ? "..." : ", ...");
  OS << ')';
}

bool Type::isFunctionPointer() const {
  return isPointer() && getPointee()->isFunction();
}

void kern::printType(QualType T, llvm::raw_ostream &OS) {
  if (T.isNull()) {
    OS << "<error>";
    return;
  }
  if (const auto *F = dyn_cast<FunctionType>(T.getType())) {
    printFunctionType(F, "", OS);
    return;
  }
  // Pointers and references to a function go between its return type
  // and its parameters, innermost first: "R(*)(A)", "R(**)(A)",
  // "R(*&)(A)".
  {
    std::string Inner;
    QualType Cur = T;
    while (Cur->isPointer() || Cur->isReference()) {
      if (const auto *R = dyn_cast<ReferenceType>(Cur.getType())) {
        Inner.insert(0, R->isRValue() ? "&&" : "&");
        Cur = R->getReferent();
      } else {
        Inner.insert(0, Cur.isConst() ? "* const" : "*");
        Cur = Cur->getPointee();
      }
    }
    if (const auto *F = dyn_cast<FunctionType>(Cur.getType())) {
      printFunctionType(F, Inner, OS);
      return;
    }
  }
  if (const auto *R = dyn_cast<ReferenceType>(T.getType())) {
    printType(R->getReferent(), OS);
    OS << (R->isRValue() ? "&&" : "&");
    return;
  }
  if (const auto *P = dyn_cast<PointerType>(T.getType())) {
    printType(P->getPointee(), OS);
    OS << '*';
    if (T.isConst())
      OS << " const";
    return;
  }
  if (const auto *A = dyn_cast<ArrayType>(T.getType())) {
    printType(A->getElementType(), OS);
    OS << '[' << A->getSize() << ']';
    return;
  }
  if (T.isConst())
    OS << "const ";
  if (const auto *R = dyn_cast<RecordType>(T.getType())) {
    OS << R->getDecl()->getQualifiedName();
    return;
  }
  if (const auto *E = dyn_cast<EnumType>(T.getType())) {
    OS << E->getDecl()->getQualifiedName();
    return;
  }
  OS << getBuiltinTypeName(cast<BuiltinType>(T.getType())->getBuiltinKind());
}

std::string kern::toString(QualType T) {
  std::string S;
  llvm::raw_string_ostream OS(S);
  printType(T, OS);
  return S;
}

std::string kern::toString(const TemplateArg &A) {
  if (!A.IsValue)
    return toString(A.Ty);
  if (A.Ty->isBool())
    return A.Value ? "true" : "false";
  if (A.Other)
    return toString(A.Other->Value, A.Ty);
  QualType Stored = getRepresentation(A.Ty);
  std::string Number =
      Stored->isSignedInteger()
          ? std::to_string(
                llvm::SignExtend64(A.Value, Stored->getIntegerWidth()))
          : std::to_string(A.Value);
  if (!A.Ty->isEnum())
    return Number;
  // The name that has this value, or the value converted: "Color(7)".
  const EnumDecl *E = A.Ty->getEnumDecl();
  for (const EnumeratorDecl *Name : E->getEnumerators())
    if (Name->getValue() == A.Value)
      return E->getQualifiedName() + "::" + Name->getName().str();
  return E->getQualifiedName() + "(" + Number + ")";
}

//===----------------------------------------------------------------------===//
// ASTContext: type uniquing
//===----------------------------------------------------------------------===//

ASTContext::ASTContext() {
  for (unsigned I = 0; I != NumBuiltinTypes; ++I)
    Builtins[I] = new (Allocator.Allocate<BuiltinType>())
        BuiltinType(static_cast<BuiltinTypeKind>(I));
}

QualType ASTContext::getBuiltinType(BuiltinTypeKind BK) const {
  return QualType(Builtins[static_cast<unsigned>(BK)]);
}

QualType ASTContext::getReferenceType(QualType Referent, bool IsRValue) {
  uintptr_t Key = reinterpret_cast<uintptr_t>(Referent.getType()) |
                  (Referent.isConst() ? 1 : 0) | (IsRValue ? 2 : 0);
  const ReferenceType *&Slot = ReferenceTypes[Key];
  if (!Slot)
    Slot = new (Allocator.Allocate<ReferenceType>())
        ReferenceType(Referent, IsRValue);
  return QualType(Slot);
}

QualType ASTContext::createRecordType(const RecordDecl *D) {
  return QualType(new (Allocator.Allocate<RecordType>()) RecordType(D));
}

QualType ASTContext::createEnumType(const EnumDecl *D) {
  return QualType(new (Allocator.Allocate<EnumType>()) EnumType(D));
}

QualType ASTContext::getFunctionType(QualType Return,
                                     llvm::ArrayRef<QualType> Params,
                                     bool IsVariadic) {
  auto Word = [](QualType T) {
    return reinterpret_cast<uintptr_t>(T.getType()) | (T.isConst() ? 1 : 0);
  };
  std::vector<uintptr_t> Key{Word(Return), IsVariadic ? 1u : 0u};
  for (QualType P : Params)
    Key.push_back(Word(P.withoutConst()));
  const FunctionType *&Slot = FunctionTypes[Key];
  if (!Slot) {
    QualType *Copy = Allocator.Allocate<QualType>(Params.size());
    for (size_t I = 0; I != Params.size(); ++I)
      Copy[I] = Params[I].withoutConst();
    Slot = new (Allocator.Allocate<FunctionType>()) FunctionType(
        Return, llvm::ArrayRef<QualType>(Copy, Params.size()), IsVariadic);
  }
  return QualType(Slot);
}

QualType ASTContext::getArrayType(QualType Element, uint64_t Size) {
  uintptr_t Key = reinterpret_cast<uintptr_t>(Element.getType()) |
                  (Element.isConst() ? 1 : 0);
  const ArrayType *&Slot = ArrayTypes[{Key, Size}];
  if (!Slot)
    Slot = new (Allocator.Allocate<ArrayType>()) ArrayType(Element, Size);
  // An array of const elements is const, as in C++ ([basic.type.qualifier]).
  return QualType(Slot, Element.isConst());
}

QualType ASTContext::getPointerType(QualType Pointee) {
  // The key packs the pointee's Type pointer and its const bit into one word.
  uintptr_t Key = reinterpret_cast<uintptr_t>(Pointee.getType()) |
                  (Pointee.isConst() ? 1 : 0);
  const PointerType *&Slot = PointerTypes[Key];
  if (!Slot)
    Slot = new (Allocator.Allocate<PointerType>()) PointerType(Pointee);
  return QualType(Slot);
}
