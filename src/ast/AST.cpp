// Names of operators and built-in types, and the type printer.

#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/RecordLayout.h"
#include "ast/Subobjects.h"
#include "ast/TypeRepr.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/raw_ostream.h"
#include <algorithm>

namespace kern {

std::string getFloatDigits(const llvm::APFloat &F) {
  if (F.isNaN()) {
    llvm::APInt Bits = F.bitcastToAPInt();
    return "nan:0x" + llvm::toString(Bits, 16, /*Signed=*/false);
  }
  if (F.isInfinity())
    return F.isNegative() ? "-inf" : "inf";
  llvm::SmallString<32> Digits;
  F.toString(Digits, /*FormatPrecision=*/0, /*FormatMaxPadding=*/0);
  return Digits.str().str();
}

llvm::APFloat parseFloatDigits(const llvm::fltSemantics &S,
                               llvm::StringRef Digits) {
  if (Digits.consume_front("nan:0x"))
    return llvm::APFloat(S, llvm::APInt(llvm::APFloat::getSizeInBits(S),
                                        Digits, 16));
  if (Digits == "inf" || Digits == "-inf")
    return llvm::APFloat::getInf(S, Digits[0] == '-');
  llvm::APFloat Value(S);
  llvm::consumeError(
      Value.convertFromString(Digits, llvm::APFloat::rmNearestTiesToEven)
          .takeError());
  return Value;
}

const char *getBuiltinName(BuiltinFn Fn) {
  switch (Fn) {
  case BuiltinFn::Allocate: return "std::allocate";
  case BuiltinFn::Deallocate: return "std::deallocate";
  case BuiltinFn::ConstructAt: return "std::construct_at";
  case BuiltinFn::DestroyAt: return "std::destroy_at";
  case BuiltinFn::IsWithinLifetime: return "std::is_within_lifetime";
  case BuiltinFn::SourceLocation: return "__builtin_source_location";
  case BuiltinFn::BitCast: return "std::bit_cast";
  case BuiltinFn::PopCount: return "__builtin_popcountg";
  case BuiltinFn::CountLeadingZeros: return "__builtin_clzg";
  case BuiltinFn::CountTrailingZeros: return "__builtin_ctzg";
  case BuiltinFn::ByteSwap: return "__builtin_bswapg";
  case BuiltinFn::MulHigh: return "__builtin_mul_high";
  case BuiltinFn::Sqrt:
    return "__builtin_sqrt";
  case BuiltinFn::Floor:
    return "__builtin_floor";
  case BuiltinFn::Ceil:
    return "__builtin_ceil";
  case BuiltinFn::Trunc:
    return "__builtin_trunc";
  case BuiltinFn::Round:
    return "__builtin_round";
  case BuiltinFn::FAbs:
    return "__builtin_fabs";
  case BuiltinFn::ArgumentText:
    return "__builtin_argument_text";
  case BuiltinFn::TargetOS:
    return "__builtin_target_os";
  case BuiltinFn::TargetArch:
    return "__builtin_target_arch";
  case BuiltinFn::ToUnderlying:
    return "__builtin_to_underlying";
  case BuiltinFn::CpuTicks:
    return "__builtin_cpu_ticks";
  case BuiltinFn::CpuTicksOrdered:
    return "__builtin_cpu_ticks_ordered";
  case BuiltinFn::CpuTicksFrequency:
    return "__builtin_cpu_ticks_frequency";
  case BuiltinFn::AtomicLoad:
    return "__builtin_atomic_load";
  case BuiltinFn::AtomicStore:
    return "__builtin_atomic_store";
  case BuiltinFn::AtomicExchange:
    return "__builtin_atomic_exchange";
  case BuiltinFn::AtomicFetchAdd:
    return "__builtin_atomic_fetch_add";
  case BuiltinFn::AtomicFetchSub:
    return "__builtin_atomic_fetch_sub";
  case BuiltinFn::AtomicFetchAnd:
    return "__builtin_atomic_fetch_and";
  case BuiltinFn::AtomicFetchOr:
    return "__builtin_atomic_fetch_or";
  case BuiltinFn::AtomicFetchXor:
    return "__builtin_atomic_fetch_xor";
  case BuiltinFn::AtomicCompareExchange:
    return "__builtin_atomic_compare_exchange";
  case BuiltinFn::AtomicFence:
    return "__builtin_atomic_fence";
  case BuiltinFn::TargetVectorBytes:
    return "__builtin_target_vector_bytes";
  case BuiltinFn::Lanes:
    return "__builtin_lanes";
  }
  llvm_unreachable("unknown builtin");
}

const char *getName(LaneOp O) {
  static const char *const Names[NumLaneOps] = {
      "splat", "copy",   "neg",     "not",     "sqrt", "floor", "ceil",
      "trunc", "round",  "fabs",    "add",     "sub",  "mul",   "div",
      "and",   "or",     "xor",     "mulhigh", "shl",  "shr",   "eq",
      "lt",    "le",     "select",  "convert", "permute", "dotadd", "sum",
      "min",   "max",    "allof",   "anyof",   "bits"};
  return Names[unsigned(O)];
}

std::optional<BuiltinFn> findCompilerFn(llvm::StringRef Name) {
  if (Name.starts_with("__builtin_"))
    for (unsigned I = 0; I <= unsigned(BuiltinFn::Lanes); ++I)
      if (Name == getBuiltinName(BuiltinFn(I)))
        return BuiltinFn(I);
  return std::nullopt;
}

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

const TypeRepr *findPlaceholder(const TypeRepr *T) {
  while (T) {
    if (const auto *R = llvm::dyn_cast<ReferenceTypeRepr>(T))
      T = R->getReferent();
    else if (const auto *P = llvm::dyn_cast<PointerTypeRepr>(T))
      T = P->getPointee();
    else
      break;
  }
  if (const auto *B = llvm::dyn_cast_if_present<BuiltinTypeRepr>(T))
    return B->getBuiltinKind() == BuiltinTypeKind::Auto ? T : nullptr;
  const auto *D = llvm::dyn_cast_if_present<DecltypeTypeRepr>(T);
  return D && D->isAuto() ? T : nullptr;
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
    if (N->getOuter()) {
      printTypeRepr(N->getOuter(), OS);
      OS << "::";
    }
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
  if (const auto *X = llvm::dyn_cast<PackExpansionTypeRepr>(T)) {
    printTypeRepr(X->getPattern(), OS);
    OS << "...";
    return;
  }
  if (const auto *X = llvm::dyn_cast<PackIndexTypeRepr>(T)) {
    // The index as it is written.
    llvm::SMRange R = X->getIndex()->getRange();
    OS << (T->isConst() ? "const " : "") << X->getName() << "...["
       << llvm::StringRef(R.Start.getPointer(),
                          R.End.getPointer() - R.Start.getPointer())
       << ']';
    return;
  }
  if (const auto *D = llvm::dyn_cast<DecltypeTypeRepr>(T)) {
    if (D->isAuto()) {
      OS << "decltype(auto)";
      return;
    }
    // The operand as it is written.
    llvm::SMRange R = D->getOperand()->getRange();
    OS << (T->isConst() ? "const " : "") << "decltype("
       << llvm::StringRef(R.Start.getPointer(),
                          R.End.getPointer() - R.Start.getPointer())
       << ')';
    return;
  }
  if (llvm::isa<ValueTypeRepr>(T)) {
    // As it is written.
    const char *Start = T->getRange().Start.getPointer();
    OS << llvm::StringRef(Start, T->getRange().End.getPointer() - Start);
    return;
  }
  if (const auto *R = llvm::dyn_cast<ReferenceTypeRepr>(T)) {
    printTypeRepr(R->getReferent(), OS);
    OS << (R->isRValue() ? "&&" : "&");
    return;
  }
  auto PrintFunction = [&](const FunctionTypeRepr *F, llvm::StringRef Inner) {
    printTypeRepr(F->getReturnType(), OS);
    if (!Inner.empty())
      OS << '(' << Inner << ')';
    OS << '(';
    for (size_t I = 0; I != F->getParams().size(); ++I) {
      if (I)
        OS << ", ";
      printTypeRepr(F->getParams()[I], OS);
    }
    if (F->isVariadic())
      OS << (F->getParams().empty() ? "..." : ", ...");
    OS << ')';
  };
  if (const auto *F = llvm::dyn_cast<FunctionTypeRepr>(T)) {
    PrintFunction(F, "");
    return;
  }
  const auto *P = llvm::cast<PointerTypeRepr>(T);
  if (const auto *F = llvm::dyn_cast<FunctionTypeRepr>(P->getPointee())) {
    PrintFunction(F, P->isConst() ? "* const" : "*");
    return;
  }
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
  case CastKind::Dynamic:
    return "dynamic_cast";
  case CastKind::CStyle:
    return "C-style";
  }
  llvm_unreachable("unknown cast kind");
}

} // namespace kern

bool kern::RecordDecl::needsDestruction() const {
  // "~T() = default;" does what no destructor at all does. An object
  // with virtual functions may be of a derived class whose destructor
  // does more, which only a call through the table finds out.
  if ((in().Destructor && !in().Destructor->isDefaulted()) || isPolymorphic())
    return true;
  if (isUnion())
    return false;
  for (const FieldDecl *F : in().Fields)
    if (const RecordDecl *M = classOf(F); M && M->needsDestruction())
      return true;
  return false;
}

kern::TypeLayout kern::getScalarLayout(QualType T) {
  switch (llvm::cast<BuiltinType>(T.getType())->getBuiltinKind()) {
  case BuiltinTypeKind::Float:
    return {4, 4};
  case BuiltinTypeKind::Double:
  case BuiltinTypeKind::NullPtr:
    return {8, 8};
  case BuiltinTypeKind::Void:
  case BuiltinTypeKind::Auto:
    llvm_unreachable("not an object type");
  default: {
    uint64_t Bytes = T->getIntegerWidth() / 8;
    return {Bytes, Bytes};
  }
  }
}

bool kern::isEmptyClass(QualType T) {
  if (T.isNull() || !T->isRecord() || T->getRecordDecl()->isUnion() ||
      T->getRecordDecl()->isDynamic())
    return false;
  return llvm::all_of(T->getRecordDecl()->getFields(),
                      [](const FieldDecl *F) { return F->takesNoRoom(); });
}

bool kern::FunctionDecl::hasPendingReturnType() const {
  return ReturnDeduced && ReturnTy && hasPlaceholder(ReturnTy);
}

bool kern::hasPlaceholder(QualType T) {
  T = T.getNonReferenceType();
  while (T->isPointer())
    T = T->getPointee();
  return T->isBuiltin(BuiltinTypeKind::Auto);
}

bool kern::FieldDecl::takesNoRoom() const {
  // "T elems_[0]": std::array<T, 0>.
  if (Ty && Ty->isArray() && Ty->getArraySize() == 0)
    return true;
  // A virtual base is elsewhere (isVirtualBase).
  return IsVirtualBase || (NoUniqueAddress && isEmptyClass(Ty));
}

void kern::RecordDecl::dropSpecialMember(FunctionDecl *F) {
  // The lists are the class's own; the one that holds F gets shorter.
  auto Remove = [F](llvm::ArrayRef<FunctionDecl *> &List) {
    auto *Begin = const_cast<FunctionDecl **>(List.begin());
    auto *End = std::remove(Begin, Begin + List.size(), F);
    List = llvm::ArrayRef<FunctionDecl *>(Begin, End);
  };
  Remove(in().Methods);
  Remove(in().Constructors);
  if (in().Destructor == F)
    in().Destructor = nullptr;
  if (in().CopyCtor == F)
    in().CopyCtor = nullptr;
  if (in().MoveCtor == F)
    in().MoveCtor = nullptr;
  if (in().CopyAssign == F)
    in().CopyAssign = nullptr;
  if (in().MoveAssign == F)
    in().MoveAssign = nullptr;
}

const kern::RecordDecl *kern::RecordDecl::classOf(const FieldDecl *F) {
  QualType T = F ? getBaseElementType(F->getType()) : QualType();
  return T && T->isRecord() ? T->getRecordDecl() : nullptr;
}

bool kern::RecordDecl::derivesFrom(const RecordDecl *B) const {
  if (this == B)
    return true;
  for (const FieldDecl *F : getBaseFields())
    if (const RecordDecl *Base = classOf(F); Base && Base->derivesFrom(B))
      return true;
  return false;
}

bool kern::RecordDecl::findBasePath(
    const RecordDecl *B, llvm::SmallVectorImpl<const FieldDecl *> &Path) const {
  if (this == B)
    return true;
  for (const FieldDecl *F : getBaseFields()) {
    const RecordDecl *Base = classOf(F);
    if (!Base)
      continue;
    Path.push_back(F);
    if (Base->findBasePath(B, Path))
      return true;
    Path.pop_back();
  }
  return false;
}

bool kern::FunctionDecl::isSpecialMember() const {
  const RecordDecl *R = getParent();
  return R &&
         (this == R->getDestructor() || this == R->getCopyConstructor() ||
          this == R->getMoveConstructor() || this == R->getCopyAssignment() ||
          this == R->getMoveAssignment());
}

bool kern::FunctionDecl::isSynthesized() const {
  if (!isConstructor() || !getParent())
    return false;
  return InheritedFrom ||
         (isDefaulted() && (getParent()->hasVirtualBases() ||
                            (isImplicit() && getParams().empty())));
}

bool kern::RecordDecl::isAmbiguousBase(const RecordDecl *B) const {
  SubobjectGraph G(this);
  llvm::SmallVector<int, 2> Nodes;
  G.nodesOf(B, Nodes);
  return Nodes.size() > 1;
}

bool kern::RecordDecl::isVirtualPath(const RecordDecl *B) const {
  if (this == B)
    return false;
  for (const FieldDecl *F : getBaseFields())
    if (const RecordDecl *Base = classOf(F); Base && Base->derivesFrom(B) &&
                                             (F->isVirtualBase() ||
                                              Base->isVirtualPath(B)))
      return true;
  return false;
}

const kern::RecordDecl *kern::RecordDecl::getPrimaryBase() const {
  if (isLayoutFinal())
    return getRecordLayout(this).getPrimaryBase();
  return findPrimaryBase(this, nullptr);
}

bool kern::RecordDecl::isPrimaryBaseVirtual() const {
  if (isLayoutFinal())
    return getRecordLayout(this).PrimaryVirtualBase != nullptr;
  bool Virtual = false;
  findPrimaryBase(this, &Virtual);
  return Virtual;
}

void kern::RecordDecl::getVirtualBases(
    llvm::SmallVectorImpl<const RecordDecl *> &Out) const {
  for (const FieldDecl *F : getBaseFields()) {
    const RecordDecl *B = classOf(F);
    if (!B)
      continue;
    B->getVirtualBases(Out);
    if (F->isVirtualBase() && !llvm::is_contained(Out, B))
      Out.push_back(B);
  }
  // A virtual base reached twice is kept where it was first.
  llvm::SmallVector<const RecordDecl *, 4> Unique;
  for (const RecordDecl *V : Out)
    if (!llvm::is_contained(Unique, V))
      Unique.push_back(V);
  Out.assign(Unique.begin(), Unique.end());
}

bool kern::RecordDecl::hasVirtualBases() const {
  for (const FieldDecl *F : getBaseFields())
    if (F->isVirtualBase() ||
        (classOf(F) && classOf(F)->hasVirtualBases()))
      return true;
  return false;
}

void kern::RecordDecl::getVBaseTableOrder(
    llvm::SmallVectorImpl<const RecordDecl *> &Out) const {
  if (const RecordDecl *P = getPrimaryBase())
    P->getVBaseTableOrder(Out);
  llvm::SmallVector<const RecordDecl *, 4> All;
  getVirtualBases(All);
  for (const RecordDecl *V : All)
    if (!llvm::is_contained(Out, V))
      Out.push_back(V);
}

bool kern::RecordDecl::hasUserSpecialMember() const {
  auto IsUser = [](const FunctionDecl *F) { return F && !F->isImplicit(); };
  return IsUser(in().Destructor) || IsUser(in().CopyCtor) ||
         IsUser(in().MoveCtor) || IsUser(in().CopyAssign) ||
         IsUser(in().MoveAssign) || in().DeletedSpecial;
}

bool kern::RecordDecl::isTriviallyCopyable() const {
  if (needsDestruction() || isDynamic())
    return false;
  // The implicit operations count as defaulted. One that is missing does
  // not stand in the way, as long as the class can be copied or moved
  // at all.
  bool Any = false;
  for (const FunctionDecl *F :
       {in().CopyCtor, in().MoveCtor, in().CopyAssign, in().MoveAssign}) {
    if (F && !F->isDefaulted())
      return false;
    Any |= F != nullptr;
  }
  if (!Any)
    return false;
  for (const FieldDecl *F : in().Fields)
    if (const RecordDecl *M = classOf(F); M && !M->isTriviallyCopyable())
      return false;
  return true;
}

bool kern::RecordDecl::hasTrivialCopy() const {
  // Copying the bytes would copy the pointer to the table of virtual
  // functions too: a Shape assigned through a reference to a Circle
  // would stop being a Circle.
  if (hasUserSpecialMember() || isDynamic())
    return false;
  for (const FieldDecl *F : in().Fields)
    if (const RecordDecl *M = classOf(F); M && !M->hasTrivialCopy())
      return false;
  return true;
}

llvm::StringRef kern::FunctionDecl::getOperatorSpelling() const {
  // "operator" is a keyword, so no ordinary function has a name that
  // continues with punctuation after it.
  llvm::StringRef Rest = getName();
  if (FnKind != FunctionKind::Function || IsConversion ||
      !Rest.consume_front("operator") ||
      Rest.empty() || llvm::isAlnum(Rest[0]) || Rest[0] == '_')
    return {};
  return Rest;
}

bool kern::ModuleDecl::exports(llvm::StringRef Name) const {
  if (auto It = Usings.find(Name); It != Usings.end())
    for (const UsingDecl *U : It->second)
      if (U->isExported())
        return true;
  auto AnyOf = [&](const auto &Map) {
    auto It = Map.find(Name);
    return It != Map.end() && llvm::any_of(It->second, [](const Decl *D) {
             return D->isExported();
           });
  };
  if (AnyOf(Functions) || AnyOf(FunctionTemplates))
    return true;
  const Decl *D = Names.lookup(Name);
  return D && declares(D) && D->isExported();
}

std::optional<kern::BuiltinFn> kern::findBuiltinFn(llvm::StringRef Name) {
  return llvm::StringSwitch<std::optional<BuiltinFn>>(Name)
      .Case("allocate", BuiltinFn::Allocate)
      .Case("deallocate", BuiltinFn::Deallocate)
      .Case("construct_at", BuiltinFn::ConstructAt)
      .Case("destroy_at", BuiltinFn::DestroyAt)
      .Case("bit_cast", BuiltinFn::BitCast)
      .Case("is_within_lifetime", BuiltinFn::IsWithinLifetime)
      .Default(std::nullopt);
}

std::optional<kern::TypeTrait> kern::findTypeTrait(llvm::StringRef Name) {
  return llvm::StringSwitch<std::optional<TypeTrait>>(Name)
      .Case("is_trivially_copyable_v", TypeTrait::IsTriviallyCopyable)
      .Case("is_trivially_destructible_v", TypeTrait::IsTriviallyDestructible)
      .Cases({"is_same_v", "same_as"}, TypeTrait::IsSame)
      .Case("convertible_to", TypeTrait::IsConvertible)
      .Case("is_polymorphic_v", TypeTrait::IsPolymorphic)
      .Case("is_abstract_v", TypeTrait::IsAbstract)
      .Case("is_empty_v", TypeTrait::IsEmpty)
      .Case("is_enum_v", TypeTrait::IsEnum)
      .Case("is_class_v", TypeTrait::IsClass)
      .Case("is_union_v", TypeTrait::IsUnion)
      .Case("is_base_of_v", TypeTrait::IsBaseOf)
      .Default(std::nullopt);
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

bool kern::FunctionDecl::isDebugAssert() const {
  return getName() == "debug_assert" && !getParent() && getModule() &&
         getModule()->getNamespace() == "std";
}

const kern::ModuleDecl *kern::FunctionDecl::getOwningModule() const {
  return Parent ? Parent->getNamingModule() : getModule();
}

bool kern::forEachTypeDeclIn(QualType T,
                             llvm::function_ref<bool(const Decl *)> Visit) {
  while (!T.isNull() && (T->isPointer() || T->isReference() || T->isArray()))
    T = T->isPointer()   ? T->getPointee()
        : T->isArray()   ? T->getElementType()
                         : T->getReferent();
  if (T.isNull())
    return false;
  if (const auto *F = llvm::dyn_cast<FunctionType>(T.getType())) {
    if (forEachTypeDeclIn(F->getReturnType(), Visit))
      return true;
    for (QualType P : F->getParams())
      if (forEachTypeDeclIn(P, Visit))
        return true;
    return false;
  }
  if (T->isEnum()) {
    if (const RecordDecl *Parent = T->getEnumDecl()->getParentClass())
      return forEachTypeDeclIn(Parent->getType(), Visit);
    return Visit(T->getEnumDecl());
  }
  if (!T->isRecord())
    return false;
  const RecordDecl *Class = T->getRecordDecl();
  if (const RecordDecl *Parent = Class->getParentClass()) {
    if (forEachTypeDeclIn(Parent->getType(), Visit))
      return true;
    // "Shapes::Box<Point>" is also made from a template, for a Point.
    if (!Class->getTemplate())
      return false;
  }
  if (Visit(Class))
    return true;
  for (const TemplateArg &Arg : Class->getTemplateArgs())
    if (forEachTypeDeclIn(Arg.Ty, Visit))
      return true;
  return false;
}

bool kern::forEachUserTypeIn(
    QualType T,
    llvm::function_ref<bool(const ModuleDecl *, llvm::StringRef)> Visit) {
  // One declared inside a class is named through the class; a class made
  // from a template, after the template.
  return forEachTypeDeclIn(T, [&](const Decl *D) {
    if (const auto *E = llvm::dyn_cast<EnumDecl>(D))
      return Visit(E->getModule(), E->getName());
    const auto *Class = llvm::cast<RecordDecl>(D);
    if (Class->getParentClass())
      return false;
    return Visit(Class->getNamingModule(), Class->getTemplate()
                                               ? Class->getTemplate()->getName()
                                               : Class->getName());
  });
}

llvm::SmallVector<kern::FunctionDecl *, 16>
kern::RecordDecl::getMemberFunctions(bool WithCompilerCopies) const {
  llvm::SmallVector<FunctionDecl *, 16> Out(in().Constructors.begin(),
                                            in().Constructors.end());
  if (in().Destructor)
    Out.push_back(in().Destructor);
  Out.append(in().Methods.begin(), in().Methods.end());
  Out.append(in().Friends.begin(), in().Friends.end());
  // A member of one class is written in one file, so the places compare.
  auto Written = [](const FunctionDecl *F) {
    return !F->isImplicit() && F->getNameLoc().isValid();
  };
  auto Implicit = std::stable_partition(Out.begin(), Out.end(), Written);
  std::stable_sort(Out.begin(), Implicit,
                   [](const FunctionDecl *A, const FunctionDecl *B) {
                     return A->getNameLoc().getPointer() <
                            B->getNameLoc().getPointer();
                   });
  if (WithCompilerCopies)
    for (FunctionDecl *C : {in().CopyCtor, in().MoveCtor})
      if (C && C->isImplicit() && !llvm::is_contained(Out, C))
        Out.push_back(C);
  return Out;
}

const kern::ModuleDecl *kern::RecordDecl::getNamingModule() const {
  // Also for a class made from a partial specialization of another
  // module: it is the template's class all the same.
  if (ParentClass)
    return ParentClass->getNamingModule();
  return getTemplate() ? getTemplate()->getModule() : getModule();
}

bool kern::FunctionDecl::isInstantiated() const {
  // The members of a specialization are written out like the class.
  return getTemplate() || (Parent && Parent->isInstantiated());
}

bool kern::FunctionDecl::isInClosure() const {
  return Parent && Parent->isClosure();
}

bool kern::FunctionDecl::isInLocalType() const {
  return isInClosure() || (Parent && Parent->getLocal());
}

bool kern::RecordDecl::isLocalTemplated() const {
  return getLocal()->Enclosing->isMadeByUsers();
}

bool kern::FunctionDecl::isMadeByUsers() const {
  for (const FunctionDecl *F = this; F;) {
    if (F->isInstantiated())
      return true;
    if (!F->isInLocalType())
      return F->getInheritedFrom();
    if (const LocalClassInfo *L = F->getParent()->getLocal()) {
      F = L->Enclosing;
      continue;
    }
    // A lambda in the value of a constant: every module that copies the
    // constant may need it (spec §6.1).
    const ClosureInfo *C = F->getParent()->getClosure();
    if (!C->Enclosing)
      return C->Variable != nullptr;
    F = C->Enclosing;
  }
  return false;
}

bool kern::FunctionDecl::isMain() const {
  return !Parent && getName() == "main" &&
         (!getModule() || getModule()->isRoot());
}

const kern::FieldDecl *kern::FieldDecl::getOutermost() const {
  const FieldDecl *F = this;
  while (F->Parent && F->Parent->getUnionMember())
    F = F->Parent->getUnionMember();
  return F;
}

const kern::PackDecl *
kern::RecordDecl::findFieldPack(llvm::StringRef Name) const {
  for (const PackDecl *P : in().FieldPacks)
    if (P->getName() == Name)
      return P;
  return nullptr;
}

kern::TemplateDecl *
kern::RecordDecl::findMemberTemplate(llvm::StringRef Name) const {
  for (TemplateDecl *T : in().MemberTemplates)
    if (T->getName() == Name)
      return T;
  return nullptr;
}

kern::VarDecl *kern::RecordDecl::findStaticVar(llvm::StringRef Name) const {
  for (VarDecl *V : in().StaticVars)
    if (V->getName() == Name)
      return V;
  return nullptr;
}

kern::RecordDecl *kern::RecordDecl::findNested(llvm::StringRef Name) const {
  // A specialization is found through its template.
  for (RecordDecl *R : in().Nested)
    if (R->getName() == Name && !R->isSpecialization())
      return R;
  return nullptr;
}

kern::TemplateDecl *
kern::RecordDecl::findNestedTemplate(llvm::StringRef Name) const {
  for (TemplateDecl *T : in().NestedTemplates)
    if (T->getName() == Name && !T->isPartialSpecialization())
      return T;
  return nullptr;
}

const kern::RecordDecl *kern::RecordDecl::getOutermostClass() const {
  const RecordDecl *R = this;
  while (R->getParentClass())
    R = R->getParentClass();
  return R;
}

kern::AccessSpecifier kern::TemplateDecl::getAccess() const {
  if (const auto *R = llvm::dyn_cast<RecordDecl>(Pattern))
    return R->getAccess();
  if (const auto *A = llvm::dyn_cast<AliasDecl>(Pattern))
    return A->getAccess();
  return llvm::cast<FunctionDecl>(Pattern)->getAccess();
}

const kern::RecordDecl *kern::RecordDecl::getInstantiation() const {
  for (const RecordDecl *R = this; R; R = R->getParentClass())
    if (R->getTemplate() && !R->isSpecialization())
      return R;
  return nullptr;
}

kern::AliasDecl *kern::RecordDecl::findAlias(llvm::StringRef Name) const {
  for (AliasDecl *A : in().Aliases)
    if (A->getName() == Name)
      return A;
  return nullptr;
}

kern::EnumDecl *kern::RecordDecl::findEnum(llvm::StringRef Name) const {
  for (EnumDecl *E : in().Enums)
    if (E->getName() == Name)
      return E;
  return nullptr;
}

std::string kern::EnumDecl::getQualifiedName() const {
  if (ParentClass)
    return ParentClass->getQualifiedName() + "::" + getName().str();
  if (const ModuleDecl *M = getModule(); M && !M->isRoot())
    return (M->getNamespace() + "::" + getName()).str();
  return getName().str();
}

std::string kern::RecordDecl::getQualifiedName() const {
  std::string Name = isAnonymous() ? "(anonymous union)" : getName().str();
  // "list<int32_t>::node"
  if (ParentClass)
    Name = ParentClass->getQualifiedName() + "::" + Name;
  else if (const ModuleDecl *M = getNamingModule(); M && !M->isRoot())
    Name = (M->getNamespace() + "::" + Name).str();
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

bool kern::TemplateDecl::isPartialSpecialization() const {
  const auto *R = llvm::dyn_cast<RecordDecl>(Pattern);
  return R && R->isSpecialization();
}

bool kern::TemplateDecl::isAliasTemplate() const {
  return llvm::isa<AliasDecl>(Pattern);
}

//===----------------------------------------------------------------------===//
// Instantiating a template
//===----------------------------------------------------------------------===//

namespace {

using namespace kern;

/// What the parser recorded about a declaration, without anything semantic
/// analysis found out.
void copyParsedParts(Decl *To, const Decl *From) {
  To->setNumLocals(From->getNumLocals());
}

/// Equality: an "operator==" is made of F, a defaulted "operator<=>".
FunctionDecl *cloneFunction(const FunctionDecl *F, const RecordDecl *Parent,
                            ASTContext &Ctx, const PackSizes &Sizes,
                            bool Equality = false) {
  llvm::SmallVector<ParamDecl *, 8> Params;
  for (const ParamDecl *P : F->getParams()) {
    // "Ts... args": one parameter for each element, all called args.
    for (unsigned I = 0, N = P->isPack() ? Sizes.of(P->getPacks()) : 1;
         I != N; ++I) {
      Params.push_back(Ctx.create<ParamDecl>(P->getTypeRepr(), P->getName(),
                                             P->getNameLoc(), P->getRange()));
      if (P->getDefaultArg()) {
        Params.back()->setDefaultArg(P->getDefaultArg());
        copyParsedParts(Params.back(), P);
      }
      if (P->isPack())
        Params.back()->setPackIndex(I, P->getPacks());
    }
  }
  TypeRepr *Ret = F->getReturnTypeRepr();
  if (Equality)
    Ret = Ctx.create<BuiltinTypeRepr>(BuiltinTypeKind::Bool, /*IsConst=*/false,
                                      Ret->getRange());
  auto *New = Ctx.create<FunctionDecl>(
      Ret, Equality ? "operator==" : F->getName(), F->getNameLoc(),
      Ctx.copyArray<ParamDecl *>(Params), F->getBody(), F->isExternC(),
      F->isVariadic(), F->getRange());
  copyParsedParts(New, F);
  New->setParent(Parent);
  New->setAccess(F->getAccess());
  New->setConst(F->isConst());
  New->setRefQualifier(F->getRefQualifier());
  New->setFunctionKind(F->getFunctionKind());
  New->setMemberInits(F->getMemberInits());
  New->setConstructorIndex(F->getConstructorIndex());
  New->setAttributes(F->getAttributes());
  New->setConstexpr(F->isConstexpr());
  if (F->isConsteval())
    New->setConsteval();
  if (F->isDefaulted())
    New->setDefaulted();
  if (Equality || F->isImpliedComparison())
    New->setImpliedComparison();
  if (F->isDeleted())
    New->setDeleted();
  if (F->isVirtualWritten())
    New->setVirtualWritten();
  if (F->isOverrideWritten())
    New->setOverrideWritten();
  if (F->isFinal())
    New->setFinal();
  if (F->isPure())
    New->setPure();
  New->setRequiresClause(F->getRequiresClause());
  llvm::SmallVector<const ParamDecl *, 2> Packs;
  for (const ParamDecl *P : F->getParams())
    if (P->isPack())
      Packs.push_back(P);
  New->setPackPatterns(Ctx.copyArray<const ParamDecl *>(Packs));
  if (F->isConverting())
    New->setConverting();
  if (F->isConversion())
    New->setConversion();
  if (F->isStatic())
    New->setStatic();
  if (F->isExplicitObject())
    New->setExplicitObject();
  if (F->isFriend())
    New->setFriend();
  if (F->namesInstance())
    New->setInstanceArgs(F->getInstanceArgs());
  return New;
}

} // namespace

kern::FunctionDecl *kern::makeImpliedEquality(const FunctionDecl *Order,
                                              ASTContext &Ctx) {
  return cloneFunction(Order, nullptr, Ctx, PackSizes(), /*Equality=*/true);
}

kern::EnumDecl *kern::cloneEnum(const EnumDecl *Pattern, ASTContext &Ctx) {
  llvm::SmallVector<EnumeratorDecl *, 8> Names;
  for (const EnumeratorDecl *N : Pattern->getEnumerators())
    Names.push_back(Ctx.create<EnumeratorDecl>(N->getName(), N->getNameLoc(),
                                               N->getInit(), N->getRange()));
  auto *New = Ctx.create<EnumDecl>(
      Pattern->getName(), Pattern->getNameLoc(), Pattern->getUnderlyingRepr(),
      Ctx.copyArray<EnumeratorDecl *>(Names), Pattern->getRange());
  New->setAccess(Pattern->getAccess());
  New->setAttributes(Pattern->getAttributes());
  for (size_t I = 0; I != Names.size(); ++I) {
    Names[I]->setParent(New);
    Names[I]->setAttributes(Pattern->getEnumerators()[I]->getAttributes());
  }
  return New;
}

kern::Decl *kern::cloneSignature(const Decl *Pattern, ASTContext &Ctx,
                                 const PackSizes &Sizes) {
  if (const auto *F = llvm::dyn_cast<FunctionDecl>(Pattern))
    return cloneFunction(F, nullptr, Ctx, Sizes);

  const auto *R = llvm::cast<RecordDecl>(Pattern);
  auto *New = Ctx.create<RecordDecl>(
      R->getName(), R->getNameLoc(), R->getTagKind(),
      llvm::ArrayRef<FieldDecl *>(), llvm::ArrayRef<FunctionDecl *>(),
      llvm::ArrayRef<FunctionDecl *>(), nullptr, R->getRange());
  cloneMembers(New, R, Ctx, Sizes, /*Pending=*/nullptr);
  return New;
}

void kern::cloneMembers(RecordDecl *New, const RecordDecl *R, ASTContext &Ctx,
                        const PackSizes &Sizes, const PendingClasses *Pending) {
  llvm::SmallVector<FieldDecl *, 8> Fields;
  llvm::SmallVector<PackDecl *, 1> FieldPacks;
  for (const FieldDecl *F : R->getFields()) {
    // "Ts... elems;" becomes a member for each element of the pack.
    unsigned Count = F->isPack() ? Sizes.of(F->getPacks()) : 1;
    size_t First = Fields.size();
    for (unsigned K = 0; K != Count; ++K) {
      Fields.push_back(Ctx.create<FieldDecl>(
          F->getTypeRepr(), F->getName(), F->getNameLoc(), F->getAccess(),
          F->getDefaultInit(), Fields.size(), F->getRange()));
      Fields.back()->setNoUniqueAddress(F->isNoUniqueAddress());
      Fields.back()->setAttributes(F->getAttributes());
      Fields.back()->setMutable(F->isMutable());
      if (F->isBase())
        Fields.back()->setBase();
      if (F->isVirtualBase())
        Fields.back()->setVirtualBase();
      Fields.back()->setBound(F->getBound());
      if (F->isPack()) {
        Fields.back()->setPack(F->getPacks());
        Fields.back()->setPackIndex(K);
      }
    }
    if (F->isPack()) {
      llvm::SmallVector<Decl *, 4> Elements(Fields.begin() + First,
                                            Fields.end());
      FieldPacks.push_back(Ctx.create<PackDecl>(
          F->getName(), F->getNameLoc(), Ctx.copyArray<Decl *>(Elements)));
    }
  }
  llvm::SmallVector<FunctionDecl *, 8> Methods, Constructors;
  for (const FunctionDecl *M : R->getMethods())
    Methods.push_back(cloneFunction(M, New, Ctx, Sizes));
  for (const FunctionDecl *C : R->getConstructors())
    Constructors.push_back(cloneFunction(C, New, Ctx, Sizes));
  FunctionDecl *Destructor =
      R->getDestructor() ? cloneFunction(R->getDestructor(), New, Ctx, 0)
                         : nullptr;
  New->setTagKind(R->getTagKind());
  New->setMembers(Ctx.copyArray<FieldDecl *>(Fields),
                  Ctx.copyArray<FunctionDecl *>(Methods),
                  Ctx.copyArray<FunctionDecl *>(Constructors), Destructor);
  copyParsedParts(New, R);
  New->setAttributes(R->getAttributes());
  if (R->isFinal())
    New->setFinal();
  New->setFieldPacks(Ctx.copyArray<PackDecl *>(FieldPacks));
  // Each class made from a template has enums of its own: Box<int32_t>::Kind
  // and Box<bool>::Kind are two types, and their values can depend on
  // the template arguments.
  llvm::SmallVector<EnumDecl *, 2> Enums;
  for (const EnumDecl *E : R->getEnums()) {
    Enums.push_back(cloneEnum(E, Ctx));
    Enums.back()->setParentClass(New);
  }
  New->setEnums(Ctx.copyArray<EnumDecl *>(Enums));
  // So does each have aliases of its own: "using value_type = T;" is a
  // different type in each.
  llvm::SmallVector<AliasDecl *, 2> Aliases;
  for (const AliasDecl *A : R->getAliases()) {
    auto *Copy = Ctx.create<AliasDecl>(A->getName(), A->getNameLoc(),
                                       A->getTarget(), A->getRange());
    Copy->setAccess(A->getAccess());
    Copy->setAttributes(A->getAttributes());
    Copy->setParentClass(New);
    Aliases.push_back(Copy);
  }
  New->setAliases(Ctx.copyArray<AliasDecl *>(Aliases));
  // And classes of its own: list<int32_t>::node holds an int32_t.
  llvm::SmallVector<RecordDecl *, 2> Nested;
  for (const RecordDecl *N : R->getNested()) {
    // An anonymous union is part of the class ([temp.inst]/3).
    bool Later = Pending && !N->getUnionMember();
    auto *Copy = Ctx.create<RecordDecl>(
        N->getName(), N->getNameLoc(), N->getTagKind(),
        llvm::ArrayRef<FieldDecl *>(), llvm::ArrayRef<FunctionDecl *>(),
        llvm::ArrayRef<FunctionDecl *>(), nullptr, N->getRange());
    if (Later) {
      Copy->setAttributes(N->getAttributes());
      Copy->setWrittenAs(N);
      if (N->isVariableTemplate())
        Copy->setVariableTemplate();
    } else {
      cloneMembers(Copy, N, Ctx, Sizes, Pending);
    }
    Copy->setAccess(N->getAccess());
    Copy->setParentClass(New);
    // "template<> struct Box<char> { ... };" in a class template.
    if (N->isSpecialization())
      Copy->setSpecialization(N->getSpecQualifier(), N->getSpecArgs());
    if (!N->isDefined())
      Copy->setDeclarationOnly();
    Nested.push_back(Copy);
    // The member an anonymous union is the type of. There are no packs of
    // them, but there can be packs in front.
    if (const FieldDecl *Of = N->getUnionMember())
      for (FieldDecl *F : Fields)
        if (F->getNameLoc() == Of->getNameLoc() && F->getName().empty() &&
            !F->isBase())
          Copy->setUnionMember(F);
    if (Later)
      Copy->setPending(Pending);
  }
  New->setNested(Ctx.copyArray<RecordDecl *>(Nested));
  // "using Ts::operator()...;" becomes one for each element of the pack.
  llvm::SmallVector<UsingMember *, 2> Usings;
  for (const UsingMember *U : R->getUsings())
    for (unsigned K = 0, N = U->Packs.empty() ? 1 : Sizes.of(U->Packs);
         K != N; ++K) {
      auto *Copy = Ctx.create<UsingMember>(*U);
      Copy->Class = nullptr;
      if (!U->Packs.empty())
        Copy->PackIndex = int(K);
      Usings.push_back(Copy);
    }
  New->setUsings(Ctx.copyArray<UsingMember *>(Usings));
  // And constants of its own: "static constexpr size_t extent = N;".
  llvm::SmallVector<VarDecl *, 2> Statics;
  for (const VarDecl *V : R->getStaticVars()) {
    auto *Copy = Ctx.create<VarDecl>(
        V->getTypeRepr(), V->getName(), V->getNameLoc(), V->getInitStyle(),
        V->getInitArgs(), V->isConstexpr(), 0, V->getRange());
    Copy->setGlobal();
    if (V->isConstinit())
      Copy->setConstinit();
    Copy->setAccess(V->getAccess());
    Copy->setAttributes(V->getAttributes());
    Copy->setParentClass(New);
    Statics.push_back(Copy);
  }
  New->setStaticVars(Ctx.copyArray<VarDecl *>(Statics));
  if (R->isVariableTemplate())
    New->setVariableTemplate();
  // The condition of a static_assert as written is shared.
  New->setStaticAsserts(R->getStaticAsserts());
  // And friends of its own: "friend bool operator==(const Box&, const
  // Box&)" is a function for each class made from the template.
  llvm::SmallVector<FunctionDecl *, 2> Friends;
  for (const FunctionDecl *F : R->getFriends())
    Friends.push_back(cloneFunction(F, New, Ctx, Sizes));
  New->setFriends(Ctx.copyArray<FunctionDecl *>(Friends));
  New->setFriendTypes(R->getFriendTypes());
  New->setFriendTemplateNames(R->getFriendTemplateNames());
  // A member template of a class made from a template is a template of
  // its own: its instances are kept apart from those of the same member
  // of another class made from the template, and it sees the arguments
  // of its class. What is written is shared.
  auto CopyTemplates = [&](llvm::ArrayRef<TemplateDecl *> List) {
    llvm::SmallVector<TemplateDecl *, 2> Copies;
    for (const TemplateDecl *T : List) {
      auto *Copy = Ctx.create<TemplateDecl>(T->getName(), T->getNameLoc(),
                                            T->getParams(), T->getPattern(),
                                            T->getRange());
      Copy->setRequiresClause(T->getRequiresClause());
      if (T->clauseNamesParams())
        Copy->setClauseNamesParams();
      Copy->setOuterClass(New);
      Copies.push_back(Copy);
    }
    return Ctx.copyArray<TemplateDecl *>(Copies);
  };
  New->setMemberTemplates(CopyTemplates(R->getMemberTemplates()));
  New->setNestedTemplates(CopyTemplates(R->getNestedTemplates()));
  New->setFriendFunctionTemplates(
      CopyTemplates(R->getFriendFunctionTemplates()));
  llvm::SmallVector<RecordDecl::FriendMember, 1> FriendMembers;
  for (const RecordDecl::FriendMember &F : R->getFriendMembers()) {
    if (auto *T = llvm::dyn_cast<TemplateDecl>(F.Member))
      FriendMembers.push_back({F.Class, CopyTemplates(T)[0]});
    else
      FriendMembers.push_back(
          {F.Class,
           cloneFunction(llvm::cast<FunctionDecl>(F.Member), New, Ctx, Sizes)});
  }
  New->setFriendMembers(Ctx.copyArray<RecordDecl::FriendMember>(FriendMembers));
  New->setConstructorTemplates(CopyTemplates(R->getConstructorTemplates()));
}

void kern::RecordDecl::makeNow() const {
  if (!Pending->Maker)
    llvm::report_fatal_error("internal compiler error: something asks what is "
                             "inside '" +
                             getName() +
                             "', which semantic analysis never did");
  Pending->Maker->makeClass(const_cast<RecordDecl *>(this));
}

bool kern::hasMutableMember(QualType T) {
  T = getBaseElementType(T);
  if (!T || !T->isRecord())
    return false;
  for (const FieldDecl *F : T->getRecordDecl()->getFields())
    if (F->isMutable() || (F->getType() && hasMutableMember(F->getType())))
      return true;
  return false;
}
