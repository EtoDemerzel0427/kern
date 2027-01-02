// Constants in the memory of the constant interpreter: the values the rest
// of the compiler keeps (ConstValue) become objects, and what was computed
// becomes such a value again.
#ifndef KERN_KIR_CONSTMEMORY_H
#define KERN_KIR_CONSTMEMORY_H

#include "kir/InterpReport.h"
#include "kir/Memory.h"
#include "llvm/ADT/StringMap.h"

#include <map>

namespace kern::kir {

class ConstMemory {
public:
  ConstMemory(ASTContext &Ctx, InterpHost &Host, Memory &Mem,
              InterpReport &Report)
      : Ctx(Ctx), Host(Host), Mem(Mem), Report(Report) {}

  // Each gives the allocation of an object, the same one every time, or 0
  // after reporting why there is none.

  /// The bytes of a string literal, with a 0 behind them.
  uint32_t string(llvm::StringRef Bytes);
  /// A variable at namespace scope or of a class, or a local constexpr
  /// variable of the code around the expression (Op::LocalConst).
  uint32_t variable(const VarDecl *V);
  /// The temporary that constant reference V is bound to.
  uint32_t temporary(const VarDecl *V);
  /// The object of static local variable S: one for the variable of each
  /// function made from a template.
  uint32_t staticLocal(const StaticLocalRef &S);
  /// The read-only object made from Init, of type T: the value of local
  /// constant Var (Op::ConstObject), or without one an object without a
  /// name (ConstValue::Object). One object for each value: a function
  /// made from a template has a value of its own for each set of
  /// arguments.
  uint32_t object(const ConstValue *Init, QualType T, const VarDecl *Var);
  /// Op::Unknown.
  uint32_t unknown(const UnknownRef &U);
  /// Storage that stands for the VTT of class X. Only its addresses are
  /// needed: the tables follow from the classes (Allocation::Dynamic).
  uint32_t vtt(const RecordDecl *X);

  /// The constant that the object at P is, or the value V of type T. Null
  /// after reporting why it cannot be one.
  const ConstValue *save(const Place &P) { return save(P, nullptr); }
  const ConstValue *save(const Datum &V, QualType T);

private:
  /// The part of the result that is being saved, as a way up to the whole.
  struct Trail {
    const Trail *Up;
    const Place &P;
  };
  static std::string spell(const Trail *T);

  /// Gives the object at P, which has just begun, the value V. False if V
  /// is not one of its type.
  bool load(const ConstValue *V, const Place &P);
  bool loadValue(const ConstValue *V, const Place &P);
  bool loadParts(const ConstValue *V, const Place &P);
  bool loadAddress(const ConstValue *V, uint32_t Alloc, Datum &Out);
  /// Fills allocation Id, a constant.
  bool loadAll(uint32_t Id, const ConstValue *V);

  const ConstValue *save(const Place &P, const Trail *Up);
  const ConstValue *saveParts(const Place &P, const Trail *Here);
  const ConstValue *saveAddress(const Pointer &P);
  /// The value of an object without one: why.
  const ConstValue *failToSave(const Place &P, const Trail *Here);
  /// An address of an object that does not live as long as the program.
  const ConstValue *failToSaveAddress(const Pointer &P);
  ConstValue *make(ConstValue::Kind K) const;
  ConstValue *makeAddress(ConstValue::Kind K, const Pointer &P) const;

  ASTContext &Ctx;
  InterpHost &Host;
  Memory &Mem;
  InterpReport &Report;

  llvm::StringMap<uint32_t> Strings;
  llvm::DenseMap<const VarDecl *, uint32_t> Variables, Temporaries;
  std::map<std::pair<const VarDecl *, const FunctionDecl *>, uint32_t> Statics;
  /// By value.
  llvm::DenseMap<const ConstValue *, uint32_t> Objects;
  std::map<std::pair<const Decl *, int>, uint32_t> Unknowns;
  llvm::DenseMap<const RecordDecl *, uint32_t> VTTs;
};

/// std::bit_cast: the bytes of the object at From, a FromT, become that at
/// To, a T.
bool bitCast(const Place &To, QualType T, const Place &From, QualType FromT,
             InterpReport &Report);
/// Whether std::bit_cast can take an object of type From apart and make one
/// of type To; reports if not.
bool canBitCast(QualType To, QualType From, InterpReport &Report);

} // namespace kern::kir

#endif
