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

void kern::printType(QualType T, llvm::raw_ostream &OS) {
  if (T.isNull()) {
    OS << "<error>";
    return;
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

QualType ASTContext::getPointerType(QualType Pointee) {
  // The key packs the pointee's Type pointer and its const bit into one word.
  uintptr_t Key = reinterpret_cast<uintptr_t>(Pointee.getType()) |
                  (Pointee.isConst() ? 1 : 0);
  const PointerType *&Slot = PointerTypes[Key];
  if (!Slot)
    Slot = new (Allocator.Allocate<PointerType>()) PointerType(Pointee);
  return QualType(Slot);
}
