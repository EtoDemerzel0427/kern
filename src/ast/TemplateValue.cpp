// Template arguments that are values other than integers: when two are the
// same, how they are written in symbol names and in messages (spec §8.1).
#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/SmallString.h"

using namespace kern;

namespace {

/// The type of member or element I of an object of type T; an array is
/// the storage of a std::array.
QualType getPartType(QualType T, size_t I) {
  if (T->isArray())
    return T->getElementType();
  return T->getRecordDecl()->getFields()[I]->getType();
}

const llvm::fltSemantics &getSemantics(QualType T) {
  return T->isBuiltin(BuiltinTypeKind::Float) ? llvm::APFloat::IEEEsingle()
                                              : llvm::APFloat::IEEEdouble();
}

llvm::APFloat getFloat(const ConstValue *V, QualType T) {
  return V->TheKind == ConstValue::Zero
             ? llvm::APFloat::getZero(getSemantics(T))
             : parseFloatDigits(getSemantics(T), V->Digits);
}

/// Writes equal values in the same way. Two floating-point numbers are the
/// same if their bits are, so 0.0 and -0.0 are two values, as in C++
/// ([temp.type]/2).
const ConstValue *normalize(ASTContext &Ctx, const ConstValue *V, QualType T) {
  auto Zero = [&] { return Ctx.create<ConstValue>(); };
  switch (V->TheKind) {
  case ConstValue::Int:
    return V->Int64 ? V : Zero();
  case ConstValue::Float: {
    llvm::APFloat F = getFloat(V, T);
    if (F.isPosZero())
      return Zero();
    auto *New = Ctx.create<ConstValue>(*V);
    New->Digits = Ctx.copyString(getFloatDigits(F));
    return New;
  }
  case ConstValue::Aggregate:
  case ConstValue::Union: {
    llvm::SmallVector<const ConstValue *, 8> Members;
    bool AllZero = V->TheKind == ConstValue::Aggregate;
    for (size_t I = 0; I != V->Members.size(); ++I) {
      size_t Which = V->TheKind == ConstValue::Union ? V->Int64 : I;
      Members.push_back(normalize(Ctx, V->Members[I], getPartType(T, Which)));
      AllZero &= Members.back()->TheKind == ConstValue::Zero;
    }
    if (AllZero)
      return Zero();
    auto *New = Ctx.create<ConstValue>(*V);
    New->Members = Ctx.copyArray<const ConstValue *>(Members);
    return New;
  }
  default:
    return V;
  }
}

std::string getSymbol(const ConstValue *V) {
  return V->TheKind == ConstValue::Function ? getSymbolName(V->Fn)
         : V->Var                           ? getSymbolName(V->Var)
                                            : getSymbolName(*V->Static);
}

/// z for zero, a number and _ for an integer, d and the bits for a
/// floating-point number, f and the symbol for a function; for the address
/// of a part of a variable a, the symbol and the steps to the part. The
/// members of an object are between c and E, those of a union between u,
/// which one it is, and E.
void mangle(const ConstValue *V, QualType T, std::string &Out) {
  auto Symbol = [&] {
    std::string Name = getSymbol(V);
    Out += std::to_string(Name.size()) + Name;
  };
  auto Steps = [&] {
    for (uint32_t Step : V->Path)
      Out += 'p' + std::to_string(Step);
    Out += V->Int64 ? "e_" : "_";
  };
  switch (V->TheKind) {
  case ConstValue::Zero:
    Out += 'z';
    return;
  case ConstValue::Int:
    Out += std::to_string(V->Int64) + '_';
    return;
  case ConstValue::Float: {
    llvm::SmallString<16> Bits;
    getFloat(V, T).bitcastToAPInt().toStringUnsigned(Bits, 16);
    Out += "d" + Bits.str().str() + "_";
    return;
  }
  case ConstValue::Function:
    Out += 'f';
    Symbol();
    return;
  case ConstValue::Address:
    Out += 'a';
    Symbol();
    Steps();
    return;
  case ConstValue::Object: {
    llvm::StringRef Name = V->Members[0]->Symbol;
    assert(!Name.empty() && "refused by Sema::checkValueArg");
    Out += 'a' + std::to_string(Name.size()) + Name.str();
    Steps();
    return;
  }
  case ConstValue::Aggregate:
  case ConstValue::Union: {
    bool IsUnion = V->TheKind == ConstValue::Union;
    Out += IsUnion ? 'u' + std::to_string(V->Int64) + '_' : "c";
    for (size_t I = 0; I != V->Members.size(); ++I)
      mangle(V->Members[I], getPartType(T, IsUnion ? V->Int64 : I), Out);
    Out += 'E';
    return;
  }
  case ConstValue::String:
    llvm_unreachable("no template argument (Sema::checkValueArg)");
  }
}

} // namespace

const TemplateValue *ASTContext::getTemplateValue(QualType T,
                                                  const ConstValue *V) {
  V = normalize(*this, V, T);
  std::string Mangled;
  mangle(V, T, Mangled);
  const TemplateValue *&Known =
      TemplateValues[{reinterpret_cast<uintptr_t>(T.getType()), Mangled}];
  if (!Known) {
    auto *Value = create<ConstValue>(*V);
    if (T->isRecord())
      Value->Symbol = copyString("_KT" + getTypeSymbol(T) + Mangled);
    V = Value;
    auto *Object = create<ConstValue>();
    Object->TheKind = ConstValue::Object;
    Object->Members = copyArray<const ConstValue *>({V});
    Object->ObjectType = T;
    Known =
        create<TemplateValue>(TemplateValue{V, Object, copyString(Mangled)});
  }
  return Known;
}

/// "a.b[2]": the part of an object of type T that Path leads to.
static std::string describePart(std::string Name, QualType T,
                                llvm::ArrayRef<uint32_t> Path) {
  for (uint32_t Step : Path) {
    if (T->isArray()) {
      Name += "[" + std::to_string(Step) + "]";
    } else {
      const FieldDecl *F = T->getRecordDecl()->getFields()[Step];
      // The storage of a std::array, and a base, have no name to show.
      if (!F->isArray() && !F->isBase())
        Name += "." + F->getName().str();
    }
    T = getPartType(T, Step);
  }
  return Name;
}

std::string kern::toString(const ConstValue *V, QualType T) {
  T = T.withoutConst();
  if (T->isInteger() || T->isBool() || T->isChar() || T->isEnum())
    return toString(TemplateArg::value(
        T, V->TheKind == ConstValue::Int ? V->Int64 : uint64_t(0)));
  if (T->isFloating()) {
    // The fewest digits that are this number: "0.1".
    llvm::APFloat F = getFloat(V, T);
    llvm::SmallString<24> Text;
    for (unsigned Digits = 1; Digits <= 17; ++Digits) {
      Text.clear();
      F.toString(Text, Digits, /*FormatMaxPadding=*/6);
      if (!F.isFinite() ||
          parseFloatDigits(F.getSemantics(), Text).bitwiseIsEqual(F))
        break;
    }
    // "2" would read as an integer.
    if (F.isFinite() && Text.str().find_first_of(".E") == llvm::StringRef::npos)
      Text += ".0";
    return Text.str().str();
  }
  switch (V->TheKind) {
  case ConstValue::Function:
    return V->Fn->getParent() ? V->Fn->getParent()->getQualifiedName() +
                                    "::" + V->Fn->getName().str()
                              : V->Fn->getName().str();
  case ConstValue::Address: {
    const VarDecl *Var = V->Var ? V->Var : V->Static->Var;
    QualType VarTy = V->Var ? Var->getType() : V->Static->Ty;
    return "&" + describePart(Var->getName().str(), VarTy.getNonReferenceType(),
                              V->Path);
  }
  case ConstValue::Object:
    return "&" + describePart(toString(V->Members[0], V->ObjectType),
                              V->ObjectType, V->Path);
  case ConstValue::Zero:
    return T->isRecord() ? toString(T) + "{}" : "nullptr";
  case ConstValue::Union: {
    if (V->Members.empty())
      return toString(T) + "{}";
    const FieldDecl *F = T->getRecordDecl()->getFields()[V->Int64];
    return toString(T) + "{." + F->getName().str() + " = " +
           toString(V->Members[0], F->getType()) + "}";
  }
  case ConstValue::Aggregate: {
    std::string Text = T->isArray() ? "" : toString(T) + "{";
    for (size_t I = 0; I != V->Members.size(); ++I)
      Text += (I ? ", " : "") + toString(V->Members[I], getPartType(T, I));
    return T->isArray() ? Text : Text + "}";
  }
  default:
    return "?";
  }
}
