// Names of operators and built-in types, and the type printer.

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/TypeRepr.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

namespace kern {

const char *getBuiltinTypeName(BuiltinTypeKind Kind) {
  switch (Kind) {
  case BuiltinTypeKind::Void:
    return "void";
  case BuiltinTypeKind::Bool:
    return "bool";
  case BuiltinTypeKind::Char:
    return "char";
  case BuiltinTypeKind::Int8:
    return "int8_t";
  case BuiltinTypeKind::Int16:
    return "int16_t";
  case BuiltinTypeKind::Int32:
    return "int32_t";
  case BuiltinTypeKind::Int64:
    return "int64_t";
  case BuiltinTypeKind::UInt8:
    return "uint8_t";
  case BuiltinTypeKind::UInt16:
    return "uint16_t";
  case BuiltinTypeKind::UInt32:
    return "uint32_t";
  case BuiltinTypeKind::UInt64:
    return "uint64_t";
  case BuiltinTypeKind::Size:
    return "size_t";
  case BuiltinTypeKind::PtrDiff:
    return "ptrdiff_t";
  case BuiltinTypeKind::Float:
    return "float";
  case BuiltinTypeKind::Double:
    return "double";
  case BuiltinTypeKind::Auto:
    return "auto";
  case BuiltinTypeKind::NullPtr:
    return "nullptr_t";
  }
  llvm_unreachable("unknown builtin type kind");
}

void printTypeRepr(const TypeRepr *T, llvm::raw_ostream &OS) {
  if (const auto *B = llvm::dyn_cast<BuiltinTypeRepr>(T)) {
    if (B->isConst())
      OS << "const ";
    OS << getBuiltinTypeName(B->getBuiltinKind());
    return;
  }
  if (const auto *N = llvm::dyn_cast<NamedTypeRepr>(T)) {
    if (N->isConst())
      OS << "const ";
    if (!N->getQualifier().empty())
      OS << N->getQualifier() << "::";
    OS << N->getName();
    if (N->hasTemplateArgs()) {
      OS << '<';
      for (size_t I = 0; I != N->getTemplateArgs().size(); ++I) {
        if (I)
          OS << ", ";
        printTypeRepr(N->getTemplateArgs()[I], OS);
      }
      OS << '>';
    }
    return;
  }
  if (const auto *R = llvm::dyn_cast<ReferenceTypeRepr>(T)) {
    printTypeRepr(R->getReferent(), OS);
    OS << (R->isRValue() ? "&&" : "&");
    return;
  }
  const auto *P = llvm::cast<PointerTypeRepr>(T);
  printTypeRepr(P->getPointee(), OS);
  OS << '*';
  if (P->isConst())
    OS << " const";
}

const char *getSpelling(UnaryOp Op) {
  switch (Op) {
  case UnaryOp::Plus:
    return "+";
  case UnaryOp::Minus:
    return "-";
  case UnaryOp::LogicalNot:
    return "!";
  case UnaryOp::BitNot:
    return "~";
  case UnaryOp::Deref:
    return "*";
  case UnaryOp::AddrOf:
    return "&";
  case UnaryOp::PreInc:
  case UnaryOp::PostInc:
    return "++";
  case UnaryOp::PreDec:
  case UnaryOp::PostDec:
    return "--";
  }
  llvm_unreachable("unknown unary operator");
}

const char *getSpelling(BinaryOp Op) {
  switch (Op) {
  case BinaryOp::Mul:
    return "*";
  case BinaryOp::Div:
    return "/";
  case BinaryOp::Rem:
    return "%";
  case BinaryOp::Add:
    return "+";
  case BinaryOp::Sub:
    return "-";
  case BinaryOp::Shl:
    return "<<";
  case BinaryOp::Shr:
    return ">>";
  case BinaryOp::Spaceship:
    return "<=>";
  case BinaryOp::Less:
    return "<";
  case BinaryOp::Greater:
    return ">";
  case BinaryOp::LessEqual:
    return "<=";
  case BinaryOp::GreaterEqual:
    return ">=";
  case BinaryOp::Equal:
    return "==";
  case BinaryOp::NotEqual:
    return "!=";
  case BinaryOp::BitAnd:
    return "&";
  case BinaryOp::BitXor:
    return "^";
  case BinaryOp::BitOr:
    return "|";
  case BinaryOp::LogicalAnd:
    return "&&";
  case BinaryOp::LogicalOr:
    return "||";
  case BinaryOp::Assign:
    return "=";
  case BinaryOp::MulAssign:
    return "*=";
  case BinaryOp::DivAssign:
    return "/=";
  case BinaryOp::RemAssign:
    return "%=";
  case BinaryOp::AddAssign:
    return "+=";
  case BinaryOp::SubAssign:
    return "-=";
  case BinaryOp::ShlAssign:
    return "<<=";
  case BinaryOp::ShrAssign:
    return ">>=";
  case BinaryOp::AndAssign:
    return "&=";
  case BinaryOp::XorAssign:
    return "^=";
  case BinaryOp::OrAssign:
    return "|=";
  }
  llvm_unreachable("unknown binary operator");
}

const char *getCastKindName(CastKind Kind) {
  switch (Kind) {
  case CastKind::Functional:
    return "functional";
  case CastKind::Static:
    return "static_cast";
  case CastKind::Reinterpret:
    return "reinterpret_cast";
  case CastKind::Const:
    return "const_cast";
  }
  llvm_unreachable("unknown cast kind");
}

} // namespace kern

bool kern::RecordDecl::needsDestruction() const {
  if (Destructor)
    return true;
  for (const FieldDecl *F : Fields)
    if (F->getType() && F->getType()->isRecord() &&
        F->getType()->getRecordDecl()->needsDestruction())
      return true;
  return false;
}

bool kern::RecordDecl::hasUserSpecialMember() const {
  auto IsUser = [](const FunctionDecl *F) { return F && !F->isImplicit(); };
  return Destructor || IsUser(CopyCtor) || IsUser(MoveCtor) ||
         IsUser(CopyAssign) || IsUser(MoveAssign);
}

bool kern::RecordDecl::hasTrivialCopy() const {
  if (hasUserSpecialMember())
    return false;
  for (const FieldDecl *F : Fields)
    if (F->getType() && F->getType()->isRecord() &&
        !F->getType()->getRecordDecl()->hasTrivialCopy())
      return false;
  return true;
}

llvm::StringRef kern::FunctionDecl::getOperatorSpelling() const {
  // "operator" is a keyword, so no ordinary function has a name that
  // continues with punctuation after it.
  llvm::StringRef Rest = getName();
  if (FnKind != FunctionKind::Function || !Rest.consume_front("operator") ||
      Rest.empty() || llvm::isAlnum(Rest[0]) || Rest[0] == '_')
    return {};
  return Rest;
}

const kern::FunctionDecl *kern::getOperatorDecl(const Expr *E) {
  if (const auto *U = llvm::dyn_cast<UnaryExpr>(E))
    return U->getOperator();
  if (const auto *B = llvm::dyn_cast<BinaryExpr>(E))
    return B->getOperator();
  if (const auto *S = llvm::dyn_cast<SubscriptExpr>(E))
    return S->getOperator();
  return nullptr;
}

std::string kern::ModuleDecl::getName() const {
  std::string Name;
  for (llvm::StringRef Rest = Namespace; !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    Name += (Name.empty() ? "" : ".") + Part.str();
    Rest = Tail;
  }
  return Name;
}

const kern::ModuleDecl *kern::FunctionDecl::getOwningModule() const {
  return Parent ? Parent->getModule() : getModule();
}

bool kern::FunctionDecl::isMain() const {
  return !Parent && getName() == "main" &&
         (!getModule() || getModule()->isRoot());
}

std::string kern::RecordDecl::getQualifiedName() const {
  std::string Name = getName().str();
  if (getModule() && !getModule()->isRoot())
    Name = (getModule()->getNamespace() + "::" + Name).str();
  // "vector<int32_t>": an instantiation is named with its arguments.
  if (getTemplate()) {
    Name += '<';
    for (size_t I = 0; I != getTemplateArgs().size(); ++I)
      Name += (I ? ", " : "") + toString(getTemplateArgs()[I]);
    Name += '>';
  }
  return Name;
}

bool kern::TemplateDecl::isClassTemplate() const {
  return llvm::isa<RecordDecl>(Pattern);
}
