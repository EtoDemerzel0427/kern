// The constant interpreter: runs KIR while compiling (spec §10).
//
// Memory is a tree of typed objects, not bytes. An object is a scalar (an
// integer, bool, char, enum, floating-point number or pointer), a class
// with one object per member, or an array. A pointer names an allocation
// (a local variable, memory from std::allocate, a constant, a string
// literal) and the member and element indices from its outermost object
// down. This is what lets the interpreter tell apart what C++ requires a
// constant evaluation to reject: reading past the end of an array, reading
// a value that was never written, using an object after its lifetime,
// reading a member of a union that is not the active one.
#include "kir/Interp.h"
#include "ast/ASTContext.h"
#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "ast/RecordLayout.h"
#include "ast/Subobjects.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/ProgramStack.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/Support/raw_ostream.h"
#include <cmath>
#include <deque>
#include <functional>
#include <map>
#include <optional>

using namespace kern;
using namespace kern::kir;
using llvm::APFloat;
using llvm::APInt;

InterpHost::~InterpHost() = default;

namespace {

/// Where an object is.
struct Pointer {
  /// The allocation; 0 for null and for a pointer to a function.
  uint32_t Alloc = 0;
  /// From the outermost object of the allocation: the index of a member
  /// in a class, of an element in an array. An element index can be the
  /// size of its array, one past the end, which cannot be dereferenced.
  llvm::SmallVector<uint32_t, 4> Path;
  /// One past an object that is not an element of an array.
  bool PastEnd = false;
  const FunctionDecl *Fn = nullptr;

  bool isNull() const { return Alloc == 0 && !Fn; }
  bool operator==(const Pointer &O) const {
    return Alloc == O.Alloc && Path == O.Path && PastEnd == O.PastEnd &&
           Fn == O.Fn;
  }
};

/// A value an instruction computes. There is one for each instruction of
/// each call being run and one in each object in memory, so it is no
/// bigger than what it holds.
class RValue {
public:
  enum Kind : uint8_t { None, Int, Float, Ptr };

  RValue() {}
  RValue(const RValue &O) { make(O); }
  RValue(RValue &&O) { make(std::move(O)); }
  RValue &operator=(const RValue &O) {
    if (this != &O) {
      reset();
      make(O);
    }
    return *this;
  }
  RValue &operator=(RValue &&O) {
    if (this != &O) {
      reset();
      make(std::move(O));
    }
    return *this;
  }
  ~RValue() { reset(); }

  static RValue integer(APInt V) {
    RValue R;
    new (&R.I) APInt(std::move(V));
    R.K = Int;
    return R;
  }
  static RValue floating(APFloat V) {
    RValue R;
    new (&R.F) APFloat(std::move(V));
    R.K = Float;
    return R;
  }
  static RValue pointer(Pointer V) {
    RValue R;
    new (&R.P) Pointer(std::move(V));
    R.K = Ptr;
    return R;
  }

  Kind kind() const { return K; }
  bool isTrue() const { return K == Int && !I.isZero(); }

  /// The value of that kind; zero or null for one of another kind.
  const APInt &asInt() const {
    static const APInt Zero;
    return K == Int ? I : Zero;
  }
  const APFloat &asFloat() const {
    static const APFloat Zero(0.0);
    return K == Float ? F : Zero;
  }
  const Pointer &asPtr() const {
    static const Pointer Null;
    return K == Ptr ? P : Null;
  }

private:
  /// Takes the value of O, when this holds none.
  template <typename T> void make(T &&O) {
    switch (O.K) {
    case None:
      break;
    case Int:
      new (&I) APInt(std::forward<T>(O).I);
      break;
    case Float:
      new (&F) APFloat(std::forward<T>(O).F);
      break;
    case Ptr:
      new (&P) Pointer(std::forward<T>(O).P);
      break;
    }
    K = O.K;
  }
  void reset() {
    switch (K) {
    case None:
      break;
    case Int:
      I.~APInt();
      break;
    case Float:
      F.~APFloat();
      break;
    case Ptr:
      P.~Pointer();
      break;
    }
    K = None;
  }

  Kind K = None;
  union {
    APInt I;
    APFloat F;
    Pointer P;
  };
};

/// An object in memory.
struct Cell {
  enum Kind : uint8_t { Scalar, Record, Array };
  Kind K = Scalar;
  /// Whether an object is there. Memory from Allocate holds none until a
  /// Begin; a Finish ends one and keeps the storage. A cell without an
  /// object has no members or elements: Begin makes them.
  enum State : uint8_t { Alive, NotCreated, Ended };
  State Life = Alive;
  /// A scalar: whether it holds a value.
  bool Init = false;
  /// The type of a scalar or class; for an array, of its elements.
  QualType Ty;
  RValue V;
  /// The members of a class, the elements of an array.
  std::vector<Cell> Elems;
  /// An array in an object that has an address here but no value
  /// (Allocation::isOpaque): how many elements it has. No element differs
  /// from another, so Elems has one that stands for all. An object of the
  /// program can be far too big to have a cell for everything in it.
  std::optional<uint64_t> Opaque;
  /// Made as a base of a bigger object: it has no room for its virtual
  /// bases, which the whole object holds after its own members.
  bool Base = false;
  /// A whole object of a class with virtual functions: for each node of
  /// its subobject graph (Subobjects.h), the object whose class decides
  /// virtual calls through that node now, as (node, class); null class
  /// for none yet. SetVPtr and SetVPtrVTT set it for every node of their
  /// class's graph, virtual bases included: while a base is constructed,
  /// it decides for its part, as the construction tables do.
  std::vector<std::pair<int, const RecordDecl *>> Owners;
  /// A union: the member that holds a value, or -1.
  int Active = -1;

  /// How many members or elements there are, and one of them.
  uint64_t size() const { return Opaque ? *Opaque : Elems.size(); }
  Cell &at(uint64_t Index) { return Elems[Opaque ? 0 : Index]; }
  const Cell &at(uint64_t Index) const { return Elems[Opaque ? 0 : Index]; }
};

struct Allocation {
  /// Temporary is a Local that holds a temporary object.
  enum Origin : uint8_t { Local, Temporary, Heap, Constant, String, Result };
  Origin Kind = Local;
  /// The object, apart from the rest: a dead allocation is kept for
  /// messages, and there can be very many, without one (kill). Code that
  /// still looks into one finds an object without a value.
  std::unique_ptr<Cell> Object;
  Cell &root() {
    if (!Object)
      Object = std::make_unique<Cell>();
    return *Object;
  }
  bool Alive = true;
  bool ReadOnly = false;
  /// A const variable, in whose storage no other object may be created
  /// (C++ [basic.life]/10). Not ReadOnly: its value is not a constant,
  /// and it is still written while it is made.
  bool Const = false;
  /// For messages: what it is ("'x'") and where it was made.
  std::string Name;
  llvm::SMLoc Loc;
  /// A variable whose value is not a constant: any use is an error.
  const VarDecl *NotConstant = nullptr;
  /// The object of a variable that lives as long as the program, which a
  /// constant can hold the address of (ConstValue::Address): one at
  /// namespace scope or of a class, or with Temporary the temporary a
  /// constant reference is bound to.
  const VarDecl *Var = nullptr;
  bool BoundTemporary = false;
  /// Or the object of a static local variable.
  const StaticLocalRef *Static = nullptr;
  /// Or a constant object without a name made from this value
  /// (Op::ConstObject, ConstValue::Object).
  const ConstValue *Unnamed = nullptr;
  QualType UnnamedType;
  /// Var's value is being worked out: the computation is the one that
  /// gives it. Its address can be taken, as in C++ ("constexpr Node n{&n};"),
  /// but there is nothing to read yet.
  bool Pending = false;
  /// A local constexpr variable of the code a constant expression is in
  /// (Op::LocalConst).
  bool LocalConstant = false;
  /// An object of the code around the computation (Op::Unknown): it can
  /// be named, not read or written; for a reference or 'this', which
  /// object it is is not known either (C++23 P2280).
  const UnknownRef *Unknown = nullptr;

  /// Whether the computation may use the object only as an object: name
  /// it, its members and bases, call member functions on it.
  bool isOpaque() const { return NotConstant || Unknown; }
  /// Whether which object it is is not known: it may be a part of a
  /// bigger one, of a class derived from its type.
  bool isUnknownIdentity() const {
    return Unknown && Unknown->TheKind != UnknownRef::Object;
  }
};

/// The KIR rules give every value the representation of its type: an
/// enum is its underlying integer, a bool is one bit.
QualType repr(QualType T) { return getRepresentation(T); }
bool isIntLike(QualType T) {
  T = repr(T);
  return T && (T->isInteger() || T->isBool() || T->isChar());
}
unsigned widthOf(QualType T) {
  T = repr(T);
  return T->isBool() ? 1 : T->getIntegerWidth();
}
bool isSigned(QualType T) { return repr(T)->isSignedInteger(); }
const llvm::fltSemantics &semanticsOf(QualType T) {
  return repr(T)->isBuiltin(BuiltinTypeKind::Float) ? APFloat::IEEEsingle()
                                                    : APFloat::IEEEdouble();
}
APInt intOf(uint64_t Bits, unsigned Width) {
  return APInt(64, Bits).zextOrTrunc(Width);
}

std::string describeType(QualType T) { return toString(T); }

class Interp {
public:
  Interp(ASTContext &Ctx, InterpHost &Host, const InterpLimits &Limits,
         InterpFailure &Failure)
      : Ctx(Ctx), Host(Host), Limits(Limits), Failure(Failure),
        StackStart(llvm::getStackPointer()) {
    Allocs.emplace_back(); // 0 is null
  }

  const ConstValue *run(const Function &F, const Function *Destroy);

private:
  struct Frame {
    const Function *F;
    std::vector<RValue> Regs;
    llvm::ArrayRef<RValue> Args;
    /// The Slot instructions that made an object. The register of each has
    /// the address of the last one. Each time control gets to the Slot
    /// again, a new object begins in a new allocation, so that an address
    /// kept from before is of an object whose lifetime is over.
    llvm::SmallVector<uint32_t, 8> Slots;
    /// What the object the result is made in is for the caller, if the
    /// function has a variable there (SlotResult): messages call it by the
    /// name of the variable until the function returns.
    struct ResultObject {
      uint32_t Alloc;
      std::string Name;
      llvm::SMLoc Loc;
      bool Const;
    };
    std::optional<ResultObject> ResultWas;
    /// The call that made this frame, in the frame below, and the function
    /// it called; null for the code the computation starts in.
    llvm::SMLoc CallLoc;
    const FunctionDecl *Callee = nullptr;
  };

  //===--- Failing ------------------------------------------------------===//

  bool fail(const llvm::Twine &Message) {
    if (Failed)
      return false;
    Failed = true;
    Failure.Message = Message.str();
    Failure.Loc = CurLoc;
    for (const auto &[Loc, Text] : PendingNotes)
      Failure.Notes.push_back({Loc, Text});
    NotesEnd = Failure.Notes.size();
    // The calls it happened in, innermost first: Stack[I] was called from
    // code of Stack[I - 1]. When the standard library stopped the
    // computation (libraryStop), the calls made inside the library say
    // nothing the user can act on: only those from other code are listed,
    // and the place it stopped is left out if it is in the library too.
    // (std::panic called from the user's code stops there.)
    std::vector<size_t> Shown;
    for (size_t I = Stack.size(); I-- > 1;)
      if (!LibraryStopping || !inStd(*Stack[I - 1]))
        Shown.push_back(I);
    if (LibraryStopping && inStd(*Stack.back()))
      Failure.Loc = llvm::SMLoc();
    size_t Calls = Shown.size();
    size_t Limit = Limits.BacktraceLimit;
    for (size_t Depth = 0; Depth != Calls; ++Depth) { // 0: the innermost
      const Frame &Fr = *Stack[Shown[Depth]];
      if (Limit && Calls > Limit && Depth >= Limit / 2 &&
          Depth < Calls - (Limit - Limit / 2)) {
        if (Depth == Limit / 2)
          Failure.Notes.push_back(
              {Fr.CallLoc, "(" + std::to_string(Calls - Limit) +
                               " calls not shown; "
                               "-fconstexpr-backtrace-limit=0 shows all)"});
        continue;
      }
      Failure.Notes.push_back(
          {Fr.CallLoc, "in the call '" + callText(Fr) + "'"});
    }
    return false;
  }
  /// It cannot go on because of an error that has been reported.
  bool failOfErrors() {
    if (!Failed)
      Failure.OfErrors = Failed = true;
    return false;
  }
  /// Whether Fr runs code written in the module std: a function of it, a
  /// member of one of its classes, or a function made from one of its
  /// templates.
  static bool inStd(const Frame &Fr) {
    const FunctionDecl *D = Fr.F ? Fr.F->getDecl() : nullptr;
    if (!D)
      return false;
    const ModuleDecl *M = D->getTemplate() ? D->getTemplate()->getModule()
                                           : D->getOwningModule();
    return M && M->getNamespace() == "std";
  }
  /// A note about the failure, before or right after fail(); it comes
  /// before the calls.
  void noteAt(llvm::SMLoc Loc, const llvm::Twine &Text) {
    if (!Failed) {
      PendingNotes.push_back({Loc, Text.str()});
      return;
    }
    Failure.Notes.insert(Failure.Notes.begin() + NotesEnd++,
                         {Loc, Text.str()});
  }

  //===--- Memory -------------------------------------------------------===//

  /// AsBase: made as a base of a bigger object (Cell::Base).
  /// Opaque: of an object that never has a value here (Cell::Opaque).
  Cell makeCell(QualType T, bool AsBase = false, bool Opaque = false);
  Cell makeOpaque(QualType T) {
    return makeCell(T, /*AsBase=*/false, /*Opaque=*/true);
  }

  //===--- std::bit_cast ------------------------------------------------===//

  /// A byte of an object taken apart: its value, if it has one (not
  /// padding, not part of a value never set).
  struct Byte {
    uint8_t V = 0;
    bool Known = false;
  };
  /// Why an object of type T cannot be taken apart into bytes or put
  /// together from them while compiling, or empty. Path names the member
  /// of T at fault ("p", "inner.p").
  std::string unBitCastable(QualType T, std::string &Path);
  /// Puts the bytes of the value in C, of type T, at Offset of Out.
  void bytesOf(const Cell &C, QualType T, uint64_t Offset,
               llvm::MutableArrayRef<Byte> Out);
  /// Gives C, of type T, the value of the bytes at Offset of In. False
  /// after a failure: a value would be made of bytes without one, or a
  /// bool of a byte other than 0 and 1. Path names C as a member of the
  /// object of type To being made ("" for that object), and the bytes are
  /// those of a From, for that.
  bool fromBytes(Cell &C, QualType T, uint64_t Offset,
                 llvm::ArrayRef<Byte> In, QualType To, QualType From,
                 const std::string &Path);
  bool bitCast(QualType To, QualType From, const Pointer &Dest,
               const Pointer &Src);
  Cell makeArray(QualType Elem, uint64_t Count, bool Opaque = false) {
    Cell A;
    A.K = Cell::Array;
    A.Ty = Elem;
    if (Opaque)
      A.Opaque = Count;
    A.Elems.assign(Opaque ? 1 : Count,
                   makeCell(Elem, /*AsBase=*/false, Opaque));
    return A;
  }
  void zeroCell(Cell &C);
  uint32_t allocate(Allocation::Origin Kind, Cell Root, llvm::StringRef Name,
                    llvm::SMLoc Loc);
  /// Member Index of union C is the one it holds now, without a value; the
  /// lifetime of the one before is over.
  void activateMember(Cell &C, unsigned Index) {
    const FieldDecl *M = C.Ty->getRecordDecl()->getFields()[Index];
    C.Active = Index;
    C.Elems[Index] = makeCell(M->getType());
  }
  /// Where the storage of A comes from, for a message about it.
  void noteOrigin(const Allocation &A) {
    if (A.Loc.isValid())
      noteAt(A.Loc, A.Kind == Allocation::Heap        ? "it was allocated here"
                    : A.Kind == Allocation::Temporary ? "it is created here"
                                                      : "it is declared here");
  }
  // Begin and Finish, out of step() so that its frame stays small: it is
  // on the stack once for each call being run.
  LLVM_ATTRIBUTE_NOINLINE bool begin(const Pointer &At, QualType T);
  LLVM_ATTRIBUTE_NOINLINE bool finish(Pointer At, QualType T);
  /// An object begins in the storage of the result (SlotResult).
  LLVM_ATTRIBUTE_NOINLINE bool beginResult(Frame &Fr, Value Slot);
  /// Whether 'this' of a call to member function Callee is an object.
  LLVM_ATTRIBUTE_NOINLINE bool checkThis(const FunctionDecl *Callee,
                                         llvm::ArrayRef<RValue> Args);
  /// The lifetime of the object in allocation Id is over.
  void kill(uint32_t Id) {
    Allocation &A = Allocs[Id];
    A.Alive = false;
    if (A.Object) { // nothing reads it again
      *A.Object = Cell();
      SpareCells.push_back(std::move(A.Object));
    }
  }
  /// The object P points to; null after reporting why there is none.
  /// Writing makes the member of a union on the way the active one.
  /// Creating: P is where an object is about to begin, so the object
  /// itself may be missing (the objects around it may not).
  Cell *navigate(const Pointer &P, bool Write, const llvm::Twine &What,
                 bool Creating = false, bool OnlyUse = false);
  /// The object P points to, when it is only used as an object
  /// (Allocation::isOpaque): named, a member function called on it.
  /// The first mutable member C holds, in it or in its members.
  static const FieldDecl *mutableIn(const Cell &C);
  /// Fails: the computation reads M of the constant A.
  Cell *readsMutable(const Allocation &A, const FieldDecl *M);
  Cell *use(const Pointer &P, const llvm::Twine &What) {
    return navigate(P, /*Write=*/false, What, /*Creating=*/false,
                    /*OnlyUse=*/true);
  }
  /// For a message about an unknown object: why its value is not known,
  /// to follow its name (", a parameter, which only exists ...").
  static std::string whyUnknown(const UnknownRef &U);
  /// Where the variable the opaque allocation A is of is declared.
  void noteDeclared(const Allocation &A);
  /// For a variable that is const but not constexpr: why its value is
  /// not known while compiling.
  void noteConstNotConstexpr(const Decl *D);
  /// Op::Unknown: the allocation of each, made once in a computation.
  std::map<std::pair<const Decl *, int>, uint32_t> Unknowns;
  /// P moved out through the bases it is in, to the object that is not a
  /// base of another; false after reporting why it cannot be.
  bool outermost(Pointer &P);
  /// Whether step Index from record cell C goes to a base of it: a base
  /// member, or a virtual base after the members of a whole object.
  static bool isBaseStep(const Cell &C, uint32_t Index) {
    if (C.K != Cell::Record)
      return false;
    llvm::ArrayRef<FieldDecl *> Fields = C.Ty->getRecordDecl()->getFields();
    return Index >= Fields.size() || Fields[Index]->isBase();
  }
  /// The step from a whole object of class X to its virtual base V.
  static uint32_t vbaseStep(const RecordDecl *X, const RecordDecl *V) {
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    X->getVirtualBases(Virtual);
    auto It = llvm::find(Virtual, V);
    assert(It != Virtual.end() && "not a virtual base of the class");
    return uint32_t(X->getFields().size() + (It - Virtual.begin()));
  }
  /// The cell P points to, without checks; null if there is none.
  Cell *cellAt(const Pointer &P);
  /// Virtual base V of the object at P, which is in the whole object
  /// around P; false after reporting why there is none.
  bool vbaseOf(Pointer P, const RecordDecl *V, Pointer &Out);
  /// The node of G, the graph of the whole object at Whole, that the
  /// object at P (in it, through bases) is; -1 if none.
  int nodeOf(const SubobjectGraph &G, const Pointer &Whole, const Pointer &P);
  /// The address of node N of G in the whole object at Whole.
  Pointer addressOf(const SubobjectGraph &G, const Pointer &Whole, int N);
  /// The object at P is of class R from now on, for virtual calls through
  /// it and the bases of R in it (SetVPtr, SetVPtrVTT).
  bool setDynamic(const Pointer &P, const RecordDecl *R);
  /// For Op::VTT: storage that stands for the VTT of class X. The
  /// interpreter needs only the addresses: the tables it holds follow
  /// from the classes (setDynamic).
  llvm::DenseMap<const RecordDecl *, uint32_t> VTTs;
  /// For a pointer to an element of an array: the array and the index.
  Cell *arrayOf(const Pointer &P, uint32_t &Index);
  /// Whether L and R, different paths, are the same address: the starts
  /// of two members of one union (or the first elements of arrays that
  /// are). Other paths that could meet depend on the layout and are not
  /// treated as one.
  bool sameAddress(const Pointer &L, const Pointer &R);
  /// Where P points in its allocation, in bytes, by the layout the program
  /// has. False if that is not known: P passes through a virtual base of
  /// a base, or an object that is not there.
  bool byteOffset(const Pointer &P, uint64_t &Out);
  /// Whether P points one past the end of an object or an array.
  bool isPastEnd(const Pointer &P) {
    uint32_t Index;
    if (const Cell *A = arrayOf(P, Index))
      return Index == A->size();
    return P.PastEnd;
  }
  /// AsBase: Out is a base of a bigger object (makeCell).
  bool fromConstValue(const ConstValue *V, QualType T, Cell &Out,
                      bool AsBase = false);
  /// The members of class R in V, into record cell Out.
  bool fromConstMembers(const ConstValue *V, const RecordDecl *R, Cell &Out);
  /// Path names the part of the result C is ("u.i", "[3].x"), for
  /// messages; Field is the member C is, if it is one.
  const ConstValue *toConstValue(const Cell &C, QualType T,
                                 const std::string &Path = "",
                                 const FieldDecl *Field = nullptr);
  const ConstValue *toConstValue(const RValue &V, QualType T);
  uint32_t stringAlloc(llvm::StringRef Bytes);
  bool globalAlloc(const VarDecl *V, uint32_t &Id);
  /// The temporary that constant reference V is bound to.
  bool temporaryAlloc(const VarDecl *V, uint32_t &Id);
  /// The object of static local variable S: one for the variable of each
  /// function made from a template.
  bool staticAlloc(const StaticLocalRef &S, uint32_t &Id);
  /// The read-only object made from Init, of type T: the value of local
  /// constant Var (Op::ConstObject), or without one an object without a
  /// name (ConstValue::Object). One object for each value: a function
  /// made from a template has a value of its own for each set of
  /// arguments.
  bool constObjectAlloc(const ConstValue *Init, QualType T,
                        const VarDecl *Var, uint32_t &Id);
  bool unnamedAlloc(const ConstValue *Init, QualType T, uint32_t &Id) {
    return constObjectAlloc(Init, T, nullptr, Id);
  }
  std::map<std::pair<const VarDecl *, const FunctionDecl *>, uint32_t> Statics;
  llvm::DenseMap<const VarDecl *, uint32_t> Temporaries;
  /// For Op::ConstObject, by value.
  llvm::DenseMap<const ConstValue *, uint32_t> ConstObjects;
  std::string describe(const Pointer &P);
  std::string describe(const RValue &V, QualType T);

  //===--- Running ------------------------------------------------------===//

  bool call(const FunctionDecl *Callee, const Function *F,
            llvm::ArrayRef<RValue> Args, RValue &Result);
  bool execute(Frame &Fr, RValue &Result);
  /// The call that made Fr, for a message: "f(3)".
  std::string callText(const Frame &Fr);
  bool step(Frame &Fr, Value V, Block &Next, bool &Returned, RValue &Result);
  /// Does I, which is instruction V or what stands in for it.
  bool perform(Frame &Fr, Value V, const Inst &I, RValue &Out, Block &Next,
               bool &Returned, RValue &Result);
  bool lanes(Frame &Fr, Value V, const Inst &I, RValue &Out);
  bool callInst(Frame &Fr, const Inst &I, const FunctionDecl *Callee,
                llvm::ArrayRef<uint32_t> Operands, RValue &Out);
  /// A call of std::panic, or of std::fail, through which the library
  /// stops the program: while compiling, what it would print is the error
  /// (spec §10). Returns false after reporting it; true if Callee is
  /// neither.
  bool libraryStop(const FunctionDecl *Callee, llvm::ArrayRef<RValue> Args);
  /// The characters at P: Length of them, or up to a '\0' if Length is
  /// unset.
  bool readText(Pointer P, std::optional<uint64_t> Length, std::string &Out);
  /// std::is_within_lifetime(P): whether an object there is within its
  /// lifetime, as Within. False after reporting a pointer that cannot be
  /// asked about: null, past the end, or to what the constant cannot use.
  bool withinLifetime(const Pointer &P, bool &Within);
  /// For a virtual call: the function that runs for the object at This,
  /// with This moved to the base whose function it is.
  bool dispatch(const FunctionDecl *&Callee, Pointer &This);
  /// The result of an overrider whose return type Over is a pointer or
  /// reference to a class derived from that of Base, the one called.
  bool adjustCovariant(QualType Over, QualType Base, RValue &Result);
  bool arith(Op O, const RValue &L, const RValue &R, QualType T,
             RValue &Out);
  bool compare(Op O, const RValue &L, const RValue &R, QualType T,
               RValue &Out);
  bool convert(const RValue &V, QualType From, QualType To, RValue &Out);
  bool offset(const Pointer &P, int64_t N, Pointer &Out);

  ASTContext &Ctx;
  InterpHost &Host;
  const InterpLimits &Limits;
  InterpFailure &Failure;
  /// A deque, which does not move them when it grows.
  std::deque<Allocation> Allocs;
  llvm::DenseMap<const VarDecl *, uint32_t> Globals;
  llvm::StringMap<uint32_t> Strings;
  std::vector<Frame *> Stack;
  /// The objects of dead allocations, empty, for the next ones.
  llvm::SmallVector<std::unique_ptr<Cell>, 0> SpareCells;
  /// The Regs of calls that are over, empty, for the next ones.
  llvm::SmallVector<std::vector<RValue>, 8> SpareRegs;
  /// What Host gave for each function called so far.
  llvm::DenseMap<const FunctionDecl *, const Function *> Bodies;
  /// What a call of each member function does to its object, for messages.
  llvm::DenseMap<const FunctionDecl *, std::string> Acts;
  /// The Slots of each function that hold zero from the start of a call.
  llvm::DenseMap<const Function *, llvm::SmallVector<uint32_t, 0>>
      ZeroedSlots;
  /// Each call being run takes some of the machine's stack. Past
  /// StackRoom bytes from StackStart, the next call runs on a new stack,
  /// so that how deep calls can go is up to -fconstexpr-depth alone. At
  /// the start it is not known how much of the stack is free; a new one
  /// has NewStack bytes.
  uintptr_t StackStart;
  size_t StackRoom = size_t(256) << 10;
  static constexpr unsigned NewStack = 8u << 20;
  std::vector<std::pair<llvm::SMLoc, std::string>> PendingNotes;
  size_t NotesEnd = 0;
  uint64_t Steps = 0;
  bool Failed = false;
  /// The standard library is stopping the computation: std::fail or
  /// std::panic was called.
  bool LibraryStopping = false;
  llvm::SMLoc CurLoc;
};

//===----------------------------------------------------------------------===//
// Memory
//===----------------------------------------------------------------------===//

/// Whether an object of type T has no value in it: a class without members,
/// or whose members and bases are all such. A union has the one that says
/// which member it holds.
static bool holdsNothing(QualType T) {
  if (T && T->isArray())
    return T->getArraySize() == 0 || holdsNothing(T->getElementType());
  return T && T->isRecord() && !T->getRecordDecl()->isUnion() &&
         llvm::all_of(T->getRecordDecl()->getFields(), [](const FieldDecl *F) {
           return holdsNothing(F->getType());
         });
}

Cell Interp::makeCell(QualType T, bool AsBase, bool Opaque) {
  if (T && T->isArray())
    return makeArray(T->getElementType(), T->getArraySize(), Opaque);
  Cell C;
  C.Ty = T;
  C.Base = AsBase;
  if (!T || !T->isRecord())
    return C;
  C.K = Cell::Record;
  const RecordDecl *R = T->getRecordDecl();
  for (const FieldDecl *F : R->getFields()) {
    // A virtual base is not where its member is: nothing goes there.
    if (F->isVirtualBase()) {
      Cell Unused;
      Unused.K = Cell::Record;
      Unused.Ty = F->getType();
      C.Elems.push_back(std::move(Unused));
      continue;
    }
    C.Elems.push_back(makeCell(F->getType(), F->isBase(), Opaque));
  }
  // A whole object holds every virtual base once, after its members.
  if (!AsBase && R->hasVirtualBases()) {
    llvm::SmallVector<const RecordDecl *, 4> Virtual;
    R->getVirtualBases(Virtual);
    for (const RecordDecl *V : Virtual)
      C.Elems.push_back(makeCell(V->getType(), /*AsBase=*/true, Opaque));
  }
  return C;
}

std::string Interp::unBitCastable(QualType T, std::string &Path) {
  QualType Rep = repr(T);
  if (Rep->isFloating() || isIntLike(Rep))
    return {};
  if (Rep->isArray())
    return unBitCastable(Rep->getElementType(), Path);
  if (!Rep->isRecord())
    return "is a pointer, and the address an object will have is not known "
           "while compiling";
  const RecordDecl *R = Rep->getRecordDecl();
  if (R->isUnion())
    return "is a union, whose bytes C++ does not let code that runs while "
           "compiling take apart or put together";
  for (const FieldDecl *F : R->getFields()) {
    std::string Inner;
    std::string Why = unBitCastable(F->getType(), Inner);
    if (Why.empty())
      continue;
    // A base is not named: its members are, as if they were T's.
    Path = F->isBase() ? Inner
                       : F->getName().str() + (Inner.empty() ? "" : ".") +
                             Inner;
    return Why;
  }
  return {};
}

void Interp::bytesOf(const Cell &C, QualType T, uint64_t Offset,
                     llvm::MutableArrayRef<Byte> Out) {
  if (C.K == Cell::Scalar) {
    if (!C.Init || C.Life != Cell::Alive)
      return;
    uint64_t Size = getLayout(T).Size;
    APInt Bits = C.V.kind() == RValue::Float ? C.V.asFloat().bitcastToAPInt()
                                             : C.V.asInt();
    Bits = Bits.zextOrTrunc(Size * 8);
    // The targets are little-endian: the lowest byte comes first.
    for (uint64_t B = 0; B != Size; ++B)
      Out[Offset + B] = {uint8_t(Bits.extractBitsAsZExtValue(8, B * 8)),
                         true};
    return;
  }
  if (C.K == Cell::Array) {
    uint64_t Step = getLayout(C.Ty).Size;
    for (size_t E = 0; E != C.Elems.size(); ++E)
      bytesOf(C.Elems[E], C.Ty, Offset + E * Step, Out);
    return;
  }
  if (C.Life != Cell::Alive)
    return;
  const RecordDecl *R = repr(T)->getRecordDecl();
  const RecordLayout &L = getRecordLayout(R);
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  for (size_t I = 0; I != Fields.size(); ++I) {
    const FieldDecl *F = Fields[I];
    if (F->takesNoRoom())
      continue;
    bytesOf(C.Elems[I], F->getType(), Offset + L.FieldOffsets[I], Out);
  }
}

bool Interp::fromBytes(Cell &C, QualType T, uint64_t Offset,
                       llvm::ArrayRef<Byte> In, QualType To, QualType From,
                       const std::string &Path) {
  if (C.K == Cell::Scalar) {
    std::string What = Path.empty() ? "a '" + describeType(T) + "'"
                                    : "member '" + Path + "' of a '" +
                                          describeType(To) + "'";
    if (!Path.empty() && repr(T)->isBool())
      What += ", a bool,";
    QualType Rep = repr(T);
    uint64_t Size = getLayout(T).Size;
    APInt Bits(Size * 8, 0);
    for (uint64_t B = 0; B != Size; ++B) {
      const Byte &Got = In[Offset + B];
      if (!Got.Known) {
        // A byte that holds no value may go to a byte, as C++ allows.
        if (Rep->isBuiltin(BuiltinTypeKind::UInt8)) {
          C.Init = false;
          return true;
        }
        return fail("makes " + What + " with 'std::bit_cast' from byte " +
                    llvm::Twine(Offset + B) + " of a '" +
                    describeType(From) + "', which holds no value: it is "
                    "padding, or a part of a member never given one. Only "
                    "a 'uint8_t' can be made from such a byte");
      }
      Bits.insertBits(Got.V, B * 8, 8);
    }
    if (Rep->isBool() && Bits.ugt(1))
      return fail("makes " + What + " with 'std::bit_cast' from "
                  "the byte " + llvm::toString(Bits, 10, false) +
                  ": a bool is 0 or 1");
    C.Init = true;
    if (Rep->isFloating())
      C.V = RValue::floating(APFloat(semanticsOf(T), Bits));
    else
      C.V = RValue::integer(Bits.trunc(widthOf(T)));
    return true;
  }
  if (C.K == Cell::Array) {
    uint64_t Step = getLayout(C.Ty).Size;
    for (size_t E = 0; E != C.Elems.size(); ++E)
      if (!fromBytes(C.Elems[E], C.Ty, Offset + E * Step, In, To, From,
                     Path + "[" + std::to_string(E) + "]"))
        return false;
    return true;
  }
  const RecordDecl *R = repr(T)->getRecordDecl();
  const RecordLayout &L = getRecordLayout(R);
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  for (size_t I = 0; I != Fields.size(); ++I) {
    const FieldDecl *F = Fields[I];
    if (F->takesNoRoom())
      continue;
    uint64_t At = Offset + L.FieldOffsets[I];
    std::string Inner =
        F->isBase() ? Path
                    : (Path.empty() ? "" : Path + ".") + F->getName().str();
    if (!fromBytes(C.Elems[I], F->getType(), At, In, To, From, Inner))
      return false;
  }
  return true;
}

bool Interp::bitCast(QualType To, QualType From, const Pointer &Dest,
                     const Pointer &Src) {
  for (QualType T : {From, To}) {
    std::string Path;
    std::string Why = unBitCastable(T, Path);
    if (Why.empty())
      continue;
    return fail("uses 'std::bit_cast' " + llvm::Twine(T == From ? "on" : "to "
                "make") + " a '" + describeType(T) + "', which code that "
                "runs while compiling cannot do: " +
                (Path.empty() ? std::string("it")
                              : "its member '" + Path + "'") +
                " " + Why);
  }
  const Cell *S = navigate(Src, /*Write=*/false, "reads");
  if (!S)
    return false;
  std::vector<Byte> Bytes(getLayout(From).Size);
  bytesOf(*S, From, 0, Bytes);
  Cell New = makeCell(To);
  if (!fromBytes(New, To, 0, Bytes, To, From, ""))
    return false;
  Cell *D = navigate(Dest, /*Write=*/true, "writes");
  if (!D)
    return false;
  New.Base = D->Base;
  *D = std::move(New);
  return true;
}

void Interp::zeroCell(Cell &C) {
  switch (C.K) {
  case Cell::Scalar: {
    C.Init = true;
    QualType T = repr(C.Ty);
    if (T->isFloating())
      C.V = RValue::floating(APFloat::getZero(semanticsOf(T)));
    else if (isIntLike(T))
      C.V = RValue::integer(APInt(widthOf(T), 0));
    else
      C.V = RValue::pointer({});
    return;
  }
  case Cell::Record:
    // A union's first member is the one zero-initialization makes.
    if (C.Ty->getRecordDecl()->isUnion() && !C.Elems.empty()) {
      C.Active = 0;
      zeroCell(C.Elems[0]);
      return;
    }
    [[fallthrough]];
  case Cell::Array:
    for (Cell &E : C.Elems)
      zeroCell(E);
    return;
  }
}

uint32_t Interp::allocate(Allocation::Origin Kind, Cell Root,
                          llvm::StringRef Name, llvm::SMLoc Loc) {
  Allocation A;
  A.Kind = Kind;
  if (SpareCells.empty()) {
    A.Object = std::make_unique<Cell>(std::move(Root));
  } else {
    A.Object = SpareCells.pop_back_val();
    *A.Object = std::move(Root);
  }
  A.Name = Name.str();
  A.Loc = Loc;
  Allocs.push_back(std::move(A));
  return Allocs.size() - 1;
}

std::string Interp::whyUnknown(const UnknownRef &U) {
  bool Param = llvm::isa_and_present<ParamDecl>(U.D);
  switch (U.TheKind) {
  case UnknownRef::Object:
    return Param ? ", a parameter, which only exists when the function is "
                   "called"
                 : ", a variable of the program, which only exists when it "
                   "runs";
  case UnknownRef::Reference:
    return Param ? ", which is only known when the function is called"
                 : ", which is only known when the program runs";
  case UnknownRef::This:
    break;
  }
  return ", which is only known when the function is called";
}

void Interp::noteDeclared(const Allocation &A) {
  const Decl *D = A.NotConstant;
  if (A.Unknown)
    D = A.Unknown->D;
  if (!D)
    return;
  noteAt(D->getNameLoc(), "'" + D->getName() + "' is declared here");
  noteConstNotConstexpr(D);
}

/// Whether D is a variable declared const, not constexpr: its type as
/// written, which is all a local variable has here (its type is recorded
/// with the function's body).
static bool isConstNotConstexpr(const Decl *D) {
  const auto *V = llvm::dyn_cast_or_null<VarDecl>(D);
  if (!V || V->isConstexpr() || V->isConstinit())
    return false;
  if (QualType T = V->getType())
    return T.isConst() && !T->isReference();
  const TypeRepr *R = V->getTypeRepr();
  return R && R->isConst() && R->getKind() != TypeRepr::K_Reference;
}

void Interp::noteConstNotConstexpr(const Decl *D) {
  // C++ uses the value of a const integer variable with a constant
  // initializer; Kern only that of a constexpr one (spec §10).
  if (isConstNotConstexpr(D))
    noteAt(D->getNameLoc(), "'" + D->getName() + "' is const, not "
                            "constexpr: only a constexpr variable has its "
                            "value while compiling");
}

Cell *Interp::navigate(const Pointer &P, bool Write, const llvm::Twine &What,
                       bool Creating, bool OnlyUse) {
  if (P.Fn) {
    fail(llvm::Twine(What) + " a function as if it were an object");
    return nullptr;
  }
  if (P.Alloc == 0) {
    fail(llvm::Twine(What) + " through a null pointer");
    return nullptr;
  }
  Allocation &A = Allocs[P.Alloc];
  // Used only as an object: the objects in it are there, whatever value
  // they hold and whichever member of a union is the one.
  if (OnlyUse && A.isOpaque()) {
    Cell *C = &A.root();
    for (uint32_t Index : P.Path) {
      if (C->K == Cell::Scalar || Index >= C->size()) {
        fail(llvm::Twine(What) + " past the end of an array");
        return nullptr;
      }
      C = &C->at(Index);
    }
    if (P.PastEnd) {
      fail(llvm::Twine(What) + " past the end of an object");
      return nullptr;
    }
    return C;
  }
  if (A.Unknown) {
    fail(llvm::Twine(What) + " " + describe(P) + whyUnknown(*A.Unknown));
    noteDeclared(A);
    return nullptr;
  }
  if (A.NotConstant &&
      (A.BoundTemporary ||
       (A.Static && A.Static->Ty->isReference() && A.Static->Object &&
        A.Static->Var->isConstexpr()))) {
    // The temporary it keeps alive (Sema::referenceValue).
    fail(llvm::Twine(What) + " the temporary that '" +
         A.NotConstant->getName() +
         "' is bound to, which is not const: the reference is bound to a "
         "part of it, so only its address is a constant");
    noteAt(A.NotConstant->getNameLoc(),
           "'" + A.NotConstant->getName() + "' is declared here");
    return nullptr;
  }
  if (A.NotConstant) {
    bool Const = isConstNotConstexpr(A.NotConstant);
    fail(llvm::Twine("uses '") + A.NotConstant->getName() +
         "', whose value is not a constant" +
         (Const ? "" : ": the program can change it"));
    noteAt(A.NotConstant->getNameLoc(),
           "'" + A.NotConstant->getName() + "' is declared here");
    noteConstNotConstexpr(A.NotConstant);
    return nullptr;
  }
  if (A.Pending) {
    fail(llvm::Twine(What) + " " + A.Name + ", whose value depends on itself");
    noteOrigin(A);
    return nullptr;
  }
  if (!A.Alive) {
    if (A.Kind == Allocation::Heap)
      fail(llvm::Twine(What) + " memory after it was freed");
    else
      fail(llvm::Twine(What) + " " + A.Name +
           " after its lifetime ended");
    noteOrigin(A);
    return nullptr;
  }
  if (Write && A.ReadOnly) {
    fail("modifies " + A.Name + ", which is a constant");
    return nullptr;
  }
  // A mutable member of a constant from outside the computation: the
  // program can change it, so its value is not part of the constant
  // (C++ [expr.const]/4.8, /5.12). The copy the compiler keeps of a value
  // (constObjectAlloc) is read only to copy it into a variable.
  bool ReadsConstant = !Write && !Creating && A.ReadOnly &&
                       (A.Var || A.Static || A.LocalConstant) &&
                       What.isSingleStringRef() &&
                       What.getSingleStringRef() == "reads";
  auto Living = [&](const Cell &X, bool Whole) {
    if (X.Life == Cell::Alive)
      return true;
    std::string Object = Whole ? A.Name : "a part of " + A.Name;
    if (X.Life == Cell::Ended)
      fail(What + " " + Object + " after its lifetime ended");
    else
      fail(What + " " + Object + ", where no object has been created "
                                  "('std::construct_at' creates one)");
    noteOrigin(A);
    return false;
  };
  Cell *C = &A.root();
  for (size_t K = 0; K != P.Path.size(); ++K) {
    uint32_t Index = P.Path[K];
    if (!Living(*C, K == 0))
      return nullptr;
    if (C->K == Cell::Scalar || Index >= C->size()) {
      fail(llvm::Twine(What) + " past the end of an array");
      return nullptr;
    }
    if (C->K == Cell::Record && C->Ty->getRecordDecl()->isUnion() &&
        C->Active != int(Index)) {
      const RecordDecl *U = C->Ty->getRecordDecl();
      // Only creating an object in a member changes which one the union
      // holds (and "u.m = x", kir::Op::Activate); writing through an
      // address does not (C++ [class.union]).
      if (!Creating || K + 1 != P.Path.size()) {
        if (C->Active < 0)
          fail(llvm::Twine(What) + " member '" +
               U->getFields()[Index]->getName() + "' of a union that holds "
               "no member");
        else
          fail(llvm::Twine(What) + " member '" +
               U->getFields()[Index]->getName() +
               "' of a union whose active member is '" +
               U->getFields()[C->Active]->getName() + "'");
        return nullptr;
      }
      activateMember(*C, Index);
    }
    if (ReadsConstant && C->K == Cell::Record) {
      llvm::ArrayRef<FieldDecl *> Fields = C->Ty->getRecordDecl()->getFields();
      if (Index < Fields.size() && Fields[Index]->isMutable())
        return readsMutable(A, Fields[Index]);
    }
    C = &C->at(Index);
  }
  if (P.PastEnd) {
    fail(llvm::Twine(What) + " past the end of an object");
    return nullptr;
  }
  if (!Creating && !Living(*C, P.Path.empty()))
    return nullptr;
  // Read whole, as a copy of a union or of a class copied bit by bit is.
  if (ReadsConstant)
    if (const FieldDecl *M = mutableIn(*C))
      return readsMutable(A, M);
  return C;
}

const FieldDecl *Interp::mutableIn(const Cell &C) {
  if (C.K == Cell::Array)
    return C.Elems.empty() ? nullptr : mutableIn(C.Elems[0]);
  if (C.K != Cell::Record || C.Life != Cell::Alive)
    return nullptr;
  llvm::ArrayRef<FieldDecl *> Fields = C.Ty->getRecordDecl()->getFields();
  bool Union = C.Ty->getRecordDecl()->isUnion();
  for (size_t I = 0; I != C.Elems.size(); ++I) {
    // Of a union, only the member it holds is read.
    if (Union && int(I) != C.Active)
      continue;
    if (I < Fields.size() && Fields[I]->isMutable())
      return Fields[I];
    if (const FieldDecl *M = mutableIn(C.Elems[I]))
      return M;
  }
  return nullptr;
}

Cell *Interp::readsMutable(const Allocation &A, const FieldDecl *M) {
  fail("reads mutable member '" + M->getName() + "' of " + A.Name +
       "; the program can change it, so it is not a part of the constant");
  noteAt(A.Loc, A.Name + " is declared here");
  return nullptr;
}

bool Interp::outermost(Pointer &P) {
  while (!P.Path.empty()) {
    Pointer Up = P;
    Up.Path.pop_back();
    Cell *Outer = use(Up, "uses");
    if (!Outer)
      return false;
    if (!isBaseStep(*Outer, P.Path.back()))
      break;
    P = Up;
  }
  // What a reference or 'this' is bound to may be a base of an object of
  // a class derived from its type.
  if (P.Path.empty() && P.Alloc && !P.Fn &&
      Allocs[P.Alloc].isUnknownIdentity()) {
    fail("needs the class of the whole object " + Allocs[P.Alloc].Name +
         " is a part of, and which object that is is not known while "
         "compiling");
    noteDeclared(Allocs[P.Alloc]);
    return false;
  }
  return true;
}

Cell *Interp::cellAt(const Pointer &P) {
  if (P.Alloc == 0 || P.Fn || P.Alloc >= Allocs.size())
    return nullptr;
  Cell *C = &Allocs[P.Alloc].root();
  for (uint32_t Index : P.Path) {
    if (C->K == Cell::Scalar || Index >= C->size())
      return nullptr;
    C = &C->at(Index);
  }
  return C;
}

bool Interp::vbaseOf(Pointer P, const RecordDecl *V, Pointer &Out) {
  if (!outermost(P))
    return false;
  const Cell *Whole = cellAt(P);
  if (!Whole || Whole->K != Cell::Record)
    return fail("finds a virtual base of something that is not an object "
                "(a bug in the compiler)");
  P.Path.push_back(vbaseStep(Whole->Ty->getRecordDecl(), V));
  Out = std::move(P);
  return true;
}

int Interp::nodeOf(const SubobjectGraph &G, const Pointer &Whole,
                   const Pointer &P) {
  const Cell *C = cellAt(Whole);
  int N = 0;
  for (size_t K = Whole.Path.size(); K < P.Path.size() && C && N >= 0; ++K) {
    uint32_t Index = P.Path[K];
    if (C->K != Cell::Record || Index >= C->size())
      return -1;
    llvm::ArrayRef<FieldDecl *> Fields = C->Ty->getRecordDecl()->getFields();
    if (Index >= Fields.size()) {
      // A virtual base: only the whole object has these.
      llvm::SmallVector<const RecordDecl *, 4> Virtual;
      G.getClass()->getVirtualBases(Virtual);
      N = G.virtualBase(Virtual[Index - Fields.size()]);
    } else {
      N = G.baseOf(N, Fields[Index]);
    }
    C = &C->at(Index);
  }
  return N;
}

Pointer Interp::addressOf(const SubobjectGraph &G, const Pointer &Whole,
                          int N) {
  llvm::SmallVector<const FieldDecl *, 4> Way;
  G.pathTo(N, Way);
  Pointer P = Whole;
  for (const FieldDecl *F : Way) {
    if (F->isVirtualBase()) {
      P = Whole;
      P.Path.push_back(vbaseStep(G.getClass(), RecordDecl::classOf(F)));
    } else {
      P.Path.push_back(F->getIndex());
    }
  }
  return P;
}

bool Interp::setDynamic(const Pointer &P, const RecordDecl *R) {
  Pointer Whole = P;
  if (!outermost(Whole))
    return false;
  Cell *X = cellAt(Whole);
  if (!X || X->K != Cell::Record)
    return fail("sets the class of something that is not an object (a bug "
                "in the compiler)");
  SubobjectGraph G(X->Ty->getRecordDecl());
  int S = nodeOf(G, Whole, P);
  if (S < 0)
    return fail("sets the class of an object it cannot place (a bug in the "
                "compiler)");
  if (X->Owners.empty())
    X->Owners.assign(G.size(), {-1, nullptr});
  if (S == 0 && R == G.getClass()) {
    for (int K = 0; K != G.size(); ++K)
      X->Owners[K] = {0, R};
    return true;
  }
  SubobjectGraph Sub(R);
  for (int K = 0; K != Sub.size(); ++K)
    X->Owners[mapSubobject(G, S, Sub, K)] = {S, R};
  return true;
}

Cell *Interp::arrayOf(const Pointer &P, uint32_t &Index) {
  if (P.Path.empty() || P.Alloc == 0)
    return nullptr;
  Cell *C = &Allocs[P.Alloc].root();
  for (size_t I = 0; I + 1 < P.Path.size(); ++I) {
    if (C->K == Cell::Scalar || P.Path[I] >= C->size())
      return nullptr;
    C = &C->at(P.Path[I]);
  }
  if (C->K != Cell::Array)
    return nullptr;
  Index = P.Path.back();
  return C;
}

bool Interp::sameAddress(const Pointer &L, const Pointer &R) {
  if (L.isNull() || R.isNull() || L.Fn || R.Fn || L.Alloc != R.Alloc ||
      L.PastEnd || R.PastEnd)
    return false;
  size_t K = 0;
  while (K < L.Path.size() && K < R.Path.size() && L.Path[K] == R.Path[K])
    ++K;
  if (K == L.Path.size() || K == R.Path.size())
    return false;
  Pointer Prefix = L;
  Prefix.Path.resize(K);
  const Cell *U = cellAt(Prefix);
  if (!U || U->K != Cell::Record || !U->Ty->getRecordDecl()->isUnion())
    return false;
  // The rest: from the member into element 0 of arrays only.
  auto AtStart = [&](const Pointer &P) {
    const Cell *C = U;
    for (size_t I = K; I != P.Path.size(); ++I) {
      if (C->K == Cell::Scalar || P.Path[I] >= C->size() ||
          (I != K && (C->K != Cell::Array || P.Path[I] != 0)))
        return false;
      C = &C->at(P.Path[I]);
    }
    return true;
  };
  return AtStart(L) && AtStart(R);
}

bool Interp::byteOffset(const Pointer &P, uint64_t &Out) {
  if (P.isNull() || P.Fn)
    return false;
  const Cell *C = &Allocs[P.Alloc].root();
  uint64_t At = 0;
  for (size_t K = 0; K != P.Path.size(); ++K) {
    uint32_t Index = P.Path[K];
    if (C->Life != Cell::Alive)
      return false;
    if (C->K == Cell::Array) {
      At += Index * getLayout(C->Ty).Size;
      // One past the last element.
      if (Index == C->size() && K + 1 == P.Path.size() && !P.PastEnd) {
        Out = At;
        return true;
      }
    } else if (C->K == Cell::Record) {
      const RecordDecl *R = C->Ty->getRecordDecl();
      const RecordLayout &L = getRecordLayout(R);
      llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
      if (Index < Fields.size()) {
        if (Fields[Index]->isVirtualBase())
          return false;
        At += L.FieldOffsets[Index];
      } else {
        // A virtual base, after the members of the whole object.
        llvm::SmallVector<const RecordDecl *, 4> Virtual;
        R->getVirtualBases(Virtual);
        if (C->Base || Index - Fields.size() >= Virtual.size())
          return false;
        At += L.getVBaseOffset(Virtual[Index - Fields.size()]);
      }
    } else {
      return false;
    }
    if (Index >= C->size())
      return false;
    C = &C->at(Index);
  }
  if (P.PastEnd) {
    if (C->K == Cell::Array)
      return false;
    At += getLayout(C->Ty).Size;
  }
  Out = At;
  return true;
}

bool Interp::offset(const Pointer &P, int64_t N, Pointer &Out) {
  Out = P;
  if (N == 0)
    return true;
  if (P.isNull() || P.Fn)
    return fail("moves a null pointer");
  if (!Allocs[P.Alloc].Alive)
    return fail("moves a pointer to " + Allocs[P.Alloc].Name +
                " after its lifetime ended");
  uint32_t Index;
  if (const Cell *A = arrayOf(P, Index)) {
    int64_t To = int64_t(Index) + N;
    if (To < 0 || uint64_t(To) > A->size())
      return fail("moves a pointer to element " + std::to_string(Index) +
                  " of an array of " + std::to_string(A->size()) +
                  " by " + std::to_string(N) + ", out of the array");
    Out.Path.back() = uint32_t(To);
    return true;
  }
  // An object that is not in an array counts as an array of one.
  int64_t To = (P.PastEnd ? 1 : 0) + N;
  if (To < 0 || To > 1)
    return fail("moves a pointer to an object that is not in an array by " +
                std::to_string(N));
  Out.PastEnd = To == 1;
  return true;
}

uint32_t Interp::stringAlloc(llvm::StringRef Bytes) {
  auto [It, New] = Strings.try_emplace(Bytes, 0);
  if (!New)
    return It->second;
  Cell C;
  C.K = Cell::Array;
  C.Ty = Ctx.getCharType();
  for (char B : Bytes) {
    Cell E = makeCell(C.Ty);
    E.Init = true;
    E.V = RValue::integer(APInt(8, uint8_t(B)));
    C.Elems.push_back(std::move(E));
  }
  Cell Nul = makeCell(C.Ty);
  zeroCell(Nul);
  C.Elems.push_back(std::move(Nul));
  uint32_t Id = allocate(Allocation::String, std::move(C), "a string literal",
                         llvm::SMLoc());
  Allocs[Id].ReadOnly = true;
  It->second = Id;
  return Id;
}

bool Interp::fromConstValue(const ConstValue *V, QualType T, Cell &Out,
                            bool AsBase) {
  Out = makeCell(T, AsBase);
  if (!V)
    return false;
  if (Out.K == Cell::Record) {
    const RecordDecl *R = T->getRecordDecl();
    if (V->TheKind == ConstValue::Zero)
      zeroCell(Out);
    else if (!fromConstMembers(V, R, Out))
      return false;
    // A constant is a whole object that has been constructed: its class
    // decides every virtual call through it and its bases (setDynamic).
    if (!AsBase && (R->isPolymorphic() || R->hasVirtualBases()))
      Out.Owners.assign(SubobjectGraph(R).size(), {0, R});
    return true;
  }
  if (V->TheKind == ConstValue::Zero) {
    zeroCell(Out);
    return true;
  }
  QualType R = repr(T);
  Out.Init = true;
  switch (V->TheKind) {
  case ConstValue::Int:
    if (!isIntLike(R))
      return false;
    Out.V = RValue::integer(intOf(V->Int64, widthOf(R)));
    return true;
  case ConstValue::Float: {
    if (!R->isFloating())
      return false;
    Out.V = RValue::floating(parseFloatDigits(semanticsOf(R), V->Digits));
    return true;
  }
  case ConstValue::String: {
    if (!R->isPointer() && !R->isReference())
      return false;
    Pointer P;
    P.Alloc = stringAlloc(V->Digits);
    P.Path.push_back(uint32_t(V->Int64));
    Out.V = RValue::pointer(P);
    return true;
  }
  case ConstValue::Function: {
    if (!R->isPointer() || !V->Fn)
      return false;
    Pointer P;
    P.Fn = V->Fn;
    Out.V = RValue::pointer(P);
    return true;
  }
  case ConstValue::Address: {
    if ((!R->isPointer() && !R->isReference()) || (!V->Var && !V->Static))
      return false;
    Pointer P;
    if (!(V->Static      ? staticAlloc(*V->Static, P.Alloc)
          : V->Temporary ? temporaryAlloc(V->Var, P.Alloc)
                         : globalAlloc(V->Var, P.Alloc)))
      return false;
    P.Path.assign(V->Path.begin(), V->Path.end());
    P.PastEnd = V->Int64 != 0;
    Out.V = RValue::pointer(P);
    return true;
  }
  case ConstValue::Object: {
    if ((!R->isPointer() && !R->isReference()) || V->Members.size() != 1)
      return false;
    Pointer P;
    if (!unnamedAlloc(V->Members[0], V->ObjectType, P.Alloc))
      return false;
    P.Path.assign(V->Path.begin(), V->Path.end());
    P.PastEnd = V->Int64 != 0;
    Out.V = RValue::pointer(P);
    return true;
  }
  default:
    return false;
  }
}

bool Interp::fromConstMembers(const ConstValue *V, const RecordDecl *R,
                              Cell &Out) {
  // The members of the elements of an array.
  auto Elements = [&](const ConstValue *Elems, Cell &M) {
    if (Elems->TheKind == ConstValue::Zero) {
      zeroCell(M);
      return true;
    }
    if (Elems->TheKind != ConstValue::Aggregate ||
        Elems->Members.size() != M.Elems.size())
      return false;
    for (size_t K = 0; K != M.Elems.size(); ++K)
      if (!fromConstValue(Elems->Members[K], M.Ty, M.Elems[K]))
        return false;
    return true;
  };
  llvm::ArrayRef<FieldDecl *> Fields = R->getFields();
  if (V->TheKind == ConstValue::Union) {
    if (!R->isUnion())
      return false;
    if (V->Members.empty())
      return true;
    if (V->Int64 >= Fields.size())
      return false;
    unsigned Index = unsigned(V->Int64);
    activateMember(Out, Index);
    Cell &M = Out.Elems[Index];
    if (M.K == Cell::Array)
      return Elements(V->Members[0], M);
    return fromConstValue(V->Members[0], Fields[Index]->getType(), M);
  }
  if (V->TheKind != ConstValue::Aggregate || R->isUnion() ||
      V->Members.size() != Out.Elems.size())
    return false;
  for (size_t I = 0; I != Out.Elems.size(); ++I) {
    Cell &M = Out.Elems[I];
    if (I >= Fields.size()) { // a virtual base of a whole object
      if (!fromConstValue(V->Members[I], M.Ty, M, /*AsBase=*/true))
        return false;
      continue;
    }
    const FieldDecl *F = Fields[I];
    if (F->isVirtualBase()) // nothing is there (makeCell)
      continue;
    if (M.K == Cell::Array) {
      if (!Elements(V->Members[I], M))
        return false;
      continue;
    }
    if (!fromConstValue(V->Members[I], F->getType(), M, F->isBase()))
      return false;
  }
  return true;
}

bool Interp::globalAlloc(const VarDecl *V, uint32_t &Id) {
  if (auto It = Globals.find(V); It != Globals.end()) {
    Id = It->second;
    return true;
  }
  std::string Name = "'" + V->getName().str() + "'";
  QualType T;
  const ConstValue *Value = nullptr;
  if (V->isGlobal()) {
    T = V->getType();
    Value = V->isConstexpr() ? V->getValue() : nullptr;
  } else {
    // Op::LocalConst: a local constexpr variable of the code around the
    // expression.
    Value = Host.getLocalConstant(V, T);
  }
  // Made before its value is filled in, so that an address of the object
  // in the value is of this allocation.
  Id = allocate(Allocation::Constant, Cell(), Name, V->getNameLoc());
  Globals[V] = Id;
  Allocs[Id].LocalConstant = !V->isGlobal();
  if (V->isGlobal()) {
    Allocs[Id].Var = V;
    if (!V->isConstexpr()) {
      // A constinit variable: an object, but the program can change it.
      Allocs[Id].NotConstant = V;
      Allocs[Id].root() = makeOpaque(T.withoutConst());
      return true;
    }
    if (!Value && V->isAsked(Property::Value) && T) {
      // This computation gives its value.
      Allocs[Id].Pending = true;
      return true;
    }
  }
  Cell C;
  if (!T || !fromConstValue(Value, T.withoutConst(), C)) {
    failOfErrors();
    return false;
  }
  Allocs[Id].root() = std::move(C);
  Allocs[Id].ReadOnly = true;
  return true;
}

bool Interp::staticAlloc(const StaticLocalRef &S, uint32_t &Id) {
  auto [It, New] = Statics.try_emplace({S.Var, S.Owner}, 0);
  if (!New) {
    Id = It->second;
    return true;
  }
  Id = allocate(Allocation::Constant, Cell(),
                "'" + S.Var->getName().str() + "'", S.Var->getNameLoc());
  It->second = Id;
  // Kept for its address in a constant (ConstValue::Address).
  Allocs[Id].Static = Ctx.create<StaticLocalRef>(S);
  // A reference holds an address, unless it holds the temporary it is
  // bound to (StaticLocalRef::Object).
  QualType T = S.Object ? S.Object.withoutConst() : S.Ty;
  Cell C;
  // Only a constant has a value here: the program can change any other,
  // and a temporary that is not const (staticAlloc).
  if (!S.Var->isConstexpr() || !S.Init || !T ||
      (S.Ty->isReference() && S.Object && !S.Object.isConst()) ||
      !fromConstValue(S.Init, T, C)) {
    Allocs[Id].NotConstant = S.Var;
    Allocs[Id].root() = makeOpaque(T);
    return true;
  }
  Allocs[Id].root() = std::move(C);
  Allocs[Id].ReadOnly = true;
  return true;
}

bool Interp::temporaryAlloc(const VarDecl *V, uint32_t &Id) {
  if (auto It = Temporaries.find(V); It != Temporaries.end()) {
    Id = It->second;
    return true;
  }
  Id = allocate(Allocation::Constant, Cell(),
                "the temporary bound to '" + V->getName().str() + "'",
                V->getNameLoc());
  Temporaries[V] = Id;
  Allocs[Id].Var = V;
  Allocs[Id].BoundTemporary = true;
  Cell C;
  QualType T = V->getTemporaryType();
  // Not const, it is not a constant: only its address is (C++
  // [expr.const], "usable in constant expressions").
  if (T && !T.isConst()) {
    Allocs[Id].NotConstant = V;
    Allocs[Id].root() = makeOpaque(T);
    return true;
  }
  if (!T || !fromConstValue(V->getTemporaryValue(), T.withoutConst(), C))
    return failOfErrors();
  Allocs[Id].root() = std::move(C);
  Allocs[Id].ReadOnly = true;
  return true;
}

bool Interp::constObjectAlloc(const ConstValue *Init, QualType T,
                              const VarDecl *Var, uint32_t &Id) {
  auto [It, New] = ConstObjects.try_emplace(Init, 0);
  if (New) {
    // Without a variable: what a consteval function gave.
    std::string Name = Var ? "'" + Var->getName().str() + "'"
                           : std::string("a value computed while compiling");
    It->second = Id = allocate(Allocation::Constant, Cell(), Name,
                               Var ? Var->getNameLoc() : llvm::SMLoc());
    // The value may hold the address of another such object, which goes into
    // ConstObjects too: It is no longer good after this.
    Cell Value;
    if (!fromConstValue(Init, T, Value))
      return failOfErrors();
    Allocs[Id].root() = std::move(Value);
    Allocs[Id].ReadOnly = true;
    if (!Var) {
      Allocs[Id].Unnamed = Init;
      Allocs[Id].UnnamedType = T;
    }
    return true;
  }
  Id = It->second;
  return true;
}

const ConstValue *Interp::toConstValue(const RValue &V, QualType T) {
  auto Make = [&](ConstValue::Kind K) {
    auto *C = Ctx.create<ConstValue>();
    C->TheKind = K;
    return C;
  };
  QualType R = repr(T);
  if (isIntLike(R)) {
    ConstValue *C = Make(ConstValue::Int);
    C->Int64 = V.asInt().zextOrTrunc(64).getZExtValue();
    return C;
  }
  if (R->isFloating()) {
    ConstValue *C = Make(ConstValue::Float);
    C->Digits = Ctx.copyString(getFloatDigits(V.asFloat()));
    return C;
  }
  if (V.asPtr().isNull())
    return Make(ConstValue::Zero);
  if (V.asPtr().Fn) {
    ConstValue *C = Make(ConstValue::Function);
    C->Fn = V.asPtr().Fn;
    return C;
  }
  // A pointer into a string literal.
  Allocation &A = Allocs[V.asPtr().Alloc];
  if (A.Kind == Allocation::String && V.asPtr().Path.size() == 1) {
    std::string Bytes;
    for (size_t I = 0; I + 1 < A.root().Elems.size(); ++I)
      Bytes += char(A.root().Elems[I].V.asInt().getZExtValue());
    ConstValue *C = Make(ConstValue::String);
    C->Digits = Ctx.copyString(Bytes);
    C->Int64 = V.asPtr().Path[0];
    return C;
  }
  if (A.Unknown && A.Unknown->TheKind == UnknownRef::Object) {
    bool Param = llvm::isa<ParamDecl>(A.Unknown->D);
    fail("gives the address of " + describe(V.asPtr()) +
         (Param ? ", a parameter" : ", a local variable") +
         ": an address that is a constant has to be of an object that lives "
         "as long as the program" +
         (Param ? "" : "; 'static' makes it one"));
    noteDeclared(A);
    return nullptr;
  }
  if (A.Unknown) {
    fail("gives the address of " + describe(V.asPtr()) +
         whyUnknown(*A.Unknown));
    noteDeclared(A);
    return nullptr;
  }
  // A constant object without a name, such as a place in the source.
  if (A.Unnamed) {
    ConstValue *C = Make(ConstValue::Object);
    C->Members = Ctx.copyArray(llvm::ArrayRef<const ConstValue *>(A.Unnamed));
    C->ObjectType = A.UnnamedType;
    C->Path = Ctx.copyArray(llvm::ArrayRef<uint32_t>(V.asPtr().Path));
    C->Int64 = V.asPtr().PastEnd;
    return C;
  }
  // An object that lives as long as the program.
  if (A.Var || A.Static) {
    ConstValue *C = Make(ConstValue::Address);
    C->Var = A.Var;
    C->Temporary = A.BoundTemporary;
    C->Static = A.Static;
    C->Path = Ctx.copyArray(llvm::ArrayRef<uint32_t>(V.asPtr().Path));
    C->Int64 = V.asPtr().PastEnd;
    return C;
  }
  // The object the computation makes is the variable's.
  if (A.Kind == Allocation::Result)
    if (const VarDecl *Var = Host.getResultVariable()) {
      ConstValue *C = Make(ConstValue::Address);
      C->Var = Var;
      C->Path = Ctx.copyArray(llvm::ArrayRef<uint32_t>(V.asPtr().Path));
      C->Int64 = V.asPtr().PastEnd;
      return C;
    }
  // The objects of the computation itself are gone once it is over.
  if (A.Kind == Allocation::Local || A.Kind == Allocation::Temporary ||
      A.Kind == Allocation::Result) {
    fail("gives the address of " + describe(V.asPtr()) +
         ", which does not outlive the computation");
    if (A.Loc.isValid())
      noteAt(A.Loc, A.Kind == Allocation::Temporary ? "it is created here"
                                                    : "it is declared here");
    return nullptr;
  }
  if (A.Kind == Allocation::Heap) {
    fail("gives the address of memory from 'std::allocate', which is freed "
         "before the computation ends");
    if (A.Loc.isValid())
      noteAt(A.Loc, "it was allocated here");
    return nullptr;
  }
  if (A.LocalConstant) {
    fail("gives the address of " + A.Name +
         ", a local variable: an address that is a constant has to be of "
         "an object that lives as long as the program; 'static' makes it "
         "one");
    noteOrigin(A);
    return nullptr;
  }
  fail("gives a pointer to " + describe(V.asPtr()) +
       ", and a constant that holds such a pointer is not implemented yet");
  return nullptr;
}

const ConstValue *Interp::toConstValue(const Cell &C, QualType T,
                                      const std::string &Path,
                                      const FieldDecl *Field) {
  // The name of member I of a record, as part of a path.
  auto Step = [&](const FieldDecl *M) {
    std::string Name = M->isBase() ? describeType(M->getType())
                                   : M->getName().str();
    return Path.empty() ? Name : Path + "." + Name;
  };
  if (C.Life != Cell::Alive) {
    std::string What =
        Path.empty() ? std::string("the value") : "'" + Path + "' in the value";
    fail(C.Life == Cell::Ended
             ? "leaves " + What + " after its lifetime ended"
             : "leaves " + What + " without an object in it");
    if (Field)
      noteAt(Field->getNameLoc(),
             "'" + Field->getName() + "' is declared here");
    return nullptr;
  }
  if (C.K == Cell::Scalar) {
    if (!C.Init) {
      if (Path.empty())
        fail("leaves the value without a value");
      else
        fail("leaves '" + Path + "' in the value without a value");
      if (Field)
        noteAt(Field->getNameLoc(),
               "'" + Field->getName() + "' is declared here");
      return nullptr;
    }
    return toConstValue(C.V, T);
  }
  if (C.K == Cell::Record && C.Ty->getRecordDecl()->isUnion()) {
    auto *V = Ctx.create<ConstValue>();
    V->TheKind = ConstValue::Union;
    if (C.Active < 0)
      return V;
    const FieldDecl *M = C.Ty->getRecordDecl()->getFields()[C.Active];
    const ConstValue *Held =
        toConstValue(C.Elems[C.Active], M->getType(), Step(M), M);
    if (!Held)
      return nullptr;
    V->Int64 = uint64_t(C.Active);
    V->Members = Ctx.copyArray<const ConstValue *>({Held});
    return V;
  }
  llvm::SmallVector<const ConstValue *, 8> Members;
  llvm::SmallVector<const RecordDecl *, 4> Virtual;
  if (C.K == Cell::Record)
    C.Ty->getRecordDecl()->getVirtualBases(Virtual);
  for (size_t I = 0; I != C.Elems.size(); ++I) {
    const ConstValue *M;
    if (C.K == Cell::Array) {
      M = toConstValue(C.Elems[I], C.Ty,
                       Path + "[" + std::to_string(I) + "]", nullptr);
    } else if (llvm::ArrayRef<FieldDecl *> Fields =
                   C.Ty->getRecordDecl()->getFields();
               I >= Fields.size()) { // a virtual base of a whole object
      QualType VT = Virtual[I - Fields.size()]->getType();
      std::string Name = describeType(VT);
      M = toConstValue(C.Elems[I], VT, Path.empty() ? Name : Path + "." + Name);
    } else if (Fields[I]->isVirtualBase()) { // the whole object holds it
      M = Ctx.create<ConstValue>();
    } else {
      M = toConstValue(C.Elems[I], Fields[I]->getType(), Step(Fields[I]),
                       Fields[I]);
    }
    if (!M)
      return nullptr;
    Members.push_back(M);
  }
  auto *V = Ctx.create<ConstValue>();
  V->TheKind = ConstValue::Aggregate;
  V->Members = Ctx.copyArray<const ConstValue *>(Members);
  return V;
}

std::string Interp::describe(const Pointer &P) {
  if (P.Fn)
    return "'" + P.Fn->getName().str() + "'";
  if (P.Alloc == 0)
    return "nullptr";
  const Allocation &A = Allocs[P.Alloc];
  std::string S = A.Name;
  if (!P.Path.empty() || P.PastEnd)
    S = "a part of " + S;
  return S;
}

std::string Interp::describe(const RValue &V, QualType T) {
  QualType R = repr(T);
  switch (V.kind()) {
  case RValue::None:
    return "...";
  case RValue::Int:
    if (R && R->isBool())
      return V.asInt().isZero() ? "false" : "true";
    if (R && R->isChar() && V.asInt().getZExtValue() >= 32 &&
        V.asInt().getZExtValue() < 127)
      return "'" + std::string(1, char(V.asInt().getZExtValue())) + "'";
    return llvm::toString(V.asInt(), 10, R && isSigned(R));
  case RValue::Float: {
    llvm::SmallString<32> S;
    V.asFloat().toString(S);
    return S.str().str();
  }
  case RValue::Ptr: {
    if (V.asPtr().isNull())
      return "nullptr";
    // Into a string literal: the literal, as it is written, and how far
    // into it: 'fail_index(c"std::vector", 5, 3)'.
    Allocation &A = Allocs[V.asPtr().Alloc];
    if (!V.asPtr().Fn && A.Kind == Allocation::String &&
        V.asPtr().Path.size() == 1 && !V.asPtr().PastEnd) {
      std::string Text;
      llvm::raw_string_ostream OS(Text);
      OS << "c\"";
      size_t Shown = 0;
      for (const Cell &C : A.root().Elems) {
        uint64_t Ch =
            C.V.kind() == RValue::Int ? C.V.asInt().getZExtValue() : 0;
        if (Ch == 0)
          break;
        if (++Shown > 40) {
          OS << "...";
          break;
        }
        char Byte = static_cast<char>(Ch);
        OS.write_escaped(llvm::StringRef(&Byte, 1));
      }
      OS << '"';
      if (V.asPtr().Path[0] != 0)
        OS << " + " << V.asPtr().Path[0];
      return Text;
    }
    return "&" + describe(V.asPtr());
  }
  }
  return "...";
}

//===----------------------------------------------------------------------===//
// Arithmetic
//===----------------------------------------------------------------------===//

bool Interp::arith(Op O, const RValue &L, const RValue &R, QualType T,
                   RValue &Out) {
  if (L.kind() == RValue::Float) {
    APFloat V = L.asFloat();
    switch (O) {
    case Op::Add:
      V.add(R.asFloat(), APFloat::rmNearestTiesToEven);
      break;
    case Op::Sub:
      V.subtract(R.asFloat(), APFloat::rmNearestTiesToEven);
      break;
    case Op::Mul:
      V.multiply(R.asFloat(), APFloat::rmNearestTiesToEven);
      break;
    case Op::Div:
      V.divide(R.asFloat(), APFloat::rmNearestTiesToEven);
      break;
    case Op::Rem:
      V.mod(R.asFloat());
      break;
    default:
      return fail("does an operation on floating-point numbers that the "
                  "interpreter does not know");
    }
    Out = RValue::floating(V);
    return true;
  }
  const APInt &A = L.asInt(), &B = R.asInt();
  bool S = isSigned(T);
  switch (O) {
  case Op::Add:
    Out = RValue::integer(A + B);
    return true;
  case Op::Sub:
    Out = RValue::integer(A - B);
    return true;
  case Op::Mul:
    Out = RValue::integer(A * B);
    return true;
  case Op::Div:
  case Op::Rem:
    if (B.isZero())
      return fail(O == Op::Div ? "divides by zero" : "takes a remainder of a "
                                                     "division by zero");
    // INT_MIN / -1 wraps (spec §4.2).
    if (S && B.isAllOnes())
      Out = RValue::integer(O == Op::Div ? -A : APInt(A.getBitWidth(), 0));
    else if (O == Op::Div)
      Out = RValue::integer(S ? A.sdiv(B) : A.udiv(B));
    else
      Out = RValue::integer(S ? A.srem(B) : A.urem(B));
    return true;
  case Op::And:
    Out = RValue::integer(A & B);
    return true;
  case Op::Or:
    Out = RValue::integer(A | B);
    return true;
  case Op::Xor:
    Out = RValue::integer(A ^ B);
    return true;
  default:
    return fail("does an operation on integers that the interpreter does "
                "not know");
  }
}

bool Interp::compare(Op O, const RValue &L, const RValue &R, QualType T,
                     RValue &Out) {
  bool Result = false;
  if (L.kind() == RValue::Float) {
    APFloat::cmpResult C = L.asFloat().compare(R.asFloat());
    switch (O) {
    case Op::Lt: Result = C == APFloat::cmpLessThan; break;
    case Op::Gt: Result = C == APFloat::cmpGreaterThan; break;
    case Op::Le:
      Result = C == APFloat::cmpLessThan || C == APFloat::cmpEqual;
      break;
    case Op::Ge:
      Result = C == APFloat::cmpGreaterThan || C == APFloat::cmpEqual;
      break;
    case Op::Eq: Result = C == APFloat::cmpEqual; break;
    default: Result = C != APFloat::cmpEqual; break;
    }
  } else if (L.kind() == RValue::Ptr) {
    if (O == Op::Eq || O == Op::Ne) {
      // What a reference or 'this' is bound to may be any object, or a
      // part of one.
      auto Unknown = [&](const Pointer &P) {
        return P.Alloc && !P.Fn && Allocs[P.Alloc].isUnknownIdentity();
      };
      if (L.asPtr().Alloc != R.asPtr().Alloc &&
          (Unknown(L.asPtr()) || Unknown(R.asPtr()))) {
        fail("compares the address of " + describe(L.asPtr()) + " with " +
             (R.asPtr().isNull() ? std::string("nullptr")
                           : "the address of " + describe(R.asPtr())) +
             ", and whether they are the same object is not known while "
             "compiling");
        noteDeclared(
            Allocs[Unknown(L.asPtr()) ? L.asPtr().Alloc : R.asPtr().Alloc]);
        return false;
      }
      // One past the end of an object may or may not be where another
      // object starts: C++ leaves the answer open, so it is no constant.
      if (L.asPtr().Alloc != R.asPtr().Alloc && !L.asPtr().isNull() &&
          !R.asPtr().isNull() && !L.asPtr().Fn && !R.asPtr().Fn &&
          (isPastEnd(L.asPtr()) || isPastEnd(R.asPtr()))) {
        const Pointer &End = isPastEnd(L.asPtr()) ? L.asPtr() : R.asPtr();
        const std::string &Name = Allocs[End.Alloc].Name;
        return fail("compares the address one past the end of " +
                    (End.Path.empty() ? Name : "an array in " + Name) +
                    " with the address of another object, and C++ leaves "
                    "open whether they are equal");
      }
      // Two pointers into one object are equal when they are at the same
      // place in it, as in the program: one past the end of a member and
      // the next member, a class and its first member, the members of a
      // union.
      bool Same = L.asPtr() == R.asPtr() || sameAddress(L.asPtr(), R.asPtr());
      uint64_t LAt, RAt;
      if (!Same && L.asPtr().Alloc == R.asPtr().Alloc &&
          byteOffset(L.asPtr(), LAt) && byteOffset(R.asPtr(), RAt))
        Same = LAt == RAt;
      Result = Same == (O == Op::Eq);
    } else {
      // Ordered as C++ [expr.rel] says: elements of one array by index;
      // members of one object (not a union), and anything in them, by the
      // order the members are declared in, unless a member takes no
      // space; an object before one past its end. Anything else, bases
      // included, has no order C++ promises.
      auto Unordered = [&] {
        return fail("compares the order of pointers to different objects, "
                    "which is not known while compiling");
      };
      const Pointer &LP = L.asPtr(), &RP = R.asPtr();
      if (LP.isNull() || RP.isNull() || LP.Fn || RP.Fn ||
          LP.Alloc != RP.Alloc)
        return Unordered();
      size_t K = 0;
      while (K < LP.Path.size() && K < RP.Path.size() &&
             LP.Path[K] == RP.Path[K])
        ++K;
      uint64_t A = 0, B = 0;
      if (sameAddress(LP, RP)) {
        // Equal: neither is before the other.
      } else if (K == LP.Path.size() && K == RP.Path.size()) {
        A = LP.PastEnd;
        B = RP.PastEnd;
      } else if (K < LP.Path.size() && K < RP.Path.size()) {
        Pointer Prefix = LP;
        Prefix.Path.resize(K);
        Prefix.PastEnd = false;
        const Cell *C = cellAt(Prefix);
        if (!C || C->K == Cell::Scalar)
          return Unordered();
        A = LP.Path[K];
        B = RP.Path[K];
        if (C->K == Cell::Record) {
          const RecordDecl *Rec = C->Ty->getRecordDecl();
          llvm::ArrayRef<FieldDecl *> Fields = Rec->getFields();
          auto IsMember = [&](uint64_t I) {
            if (I >= Fields.size() || Fields[I]->isBase())
              return false;
            const FieldDecl *M = Fields[I];
            return !(M->isNoUniqueAddress() && isEmptyClass(M->getType()));
          };
          if (Rec->isUnion() || !IsMember(A) || !IsMember(B))
            return Unordered();
        }
      } else {
        return Unordered();
      }
      switch (O) {
      case Op::Lt: Result = A < B; break;
      case Op::Gt: Result = A > B; break;
      case Op::Le: Result = A <= B; break;
      default: Result = A >= B; break;
      }
    }
  } else {
    bool S = T && isIntLike(T) && isSigned(T);
    const APInt &A = L.asInt(), &B = R.asInt();
    switch (O) {
    case Op::Lt: Result = S ? A.slt(B) : A.ult(B); break;
    case Op::Gt: Result = S ? A.sgt(B) : A.ugt(B); break;
    case Op::Le: Result = S ? A.sle(B) : A.ule(B); break;
    case Op::Ge: Result = S ? A.sge(B) : A.uge(B); break;
    case Op::Eq: Result = A == B; break;
    default: Result = A != B; break;
    }
  }
  Out = RValue::integer(APInt(1, Result));
  return true;
}

bool Interp::convert(const RValue &V, QualType From, QualType To,
                     RValue &Out) {
  QualType F = repr(From), T = repr(To);
  bool FromPtr = F->isPointer() || F->isNullPtr();
  if (FromPtr && T->isPointer()) {
    Out = V.kind() == RValue::Ptr ? V : RValue::pointer({});
    return true;
  }
  if (FromPtr || T->isPointer())
    return fail("converts between a pointer and an integer, which is not "
                "known while compiling");
  if (T->isBool()) {
    Out = RValue::integer(APInt(1, F->isFloating() ? !V.asFloat().isZero()
                                                   : !V.asInt().isZero()));
    return true;
  }
  if (F->isFloating() && T->isFloating()) {
    APFloat R = V.asFloat();
    bool LosesInfo;
    R.convert(semanticsOf(T), APFloat::rmNearestTiesToEven, &LosesInfo);
    Out = RValue::floating(R);
    return true;
  }
  if (F->isFloating()) {
    // As at run time: out of range saturates, NaN is 0.
    unsigned W = widthOf(T);
    bool S = isSigned(T);
    llvm::APSInt R(W, !S);
    bool Exact;
    if (V.asFloat().isNaN()) {
      R = llvm::APSInt(APInt(W, 0), !S);
    } else if (V.asFloat().convertToInteger(R, APFloat::rmTowardZero, &Exact) ==
               APFloat::opInvalidOp) {
      R = V.asFloat().isNegative()
              ? llvm::APSInt(S ? APInt::getSignedMinValue(W) : APInt(W, 0),
                             !S)
              : llvm::APSInt(S ? APInt::getSignedMaxValue(W)
                               : APInt::getMaxValue(W),
                             !S);
    }
    Out = RValue::integer(R);
    return true;
  }
  if (T->isFloating()) {
    APFloat R(semanticsOf(T));
    R.convertFromAPInt(V.asInt(), isSigned(F) && !F->isBool(),
                       APFloat::rmNearestTiesToEven);
    Out = RValue::floating(R);
    return true;
  }
  unsigned W = widthOf(T);
  Out = RValue::integer(isSigned(F) ? V.asInt().sextOrTrunc(W)
                                    : V.asInt().zextOrTrunc(W));
  return true;
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

/// Whether F may run while compiling: written constexpr, or one the
/// compiler writes, or a lambda's (C++: implicitly constexpr).
static bool mayRun(const FunctionDecl *F) {
  return F->isConstexpr() || F->getCanonical()->isConstexpr() ||
         F->isImplicit() || F->isDefaulted() || F->isSynthesized() ||
         F->isInClosure() || F->isClosureConversion();
}

static std::string nameOf(const FunctionDecl *F) {
  std::string Name;
  if (const RecordDecl *R = F->getParent())
    Name = R->getName().str() + "::";
  if (F->isDestructor())
    Name += "~";
  return Name + F->getName().str();
}

bool Interp::dispatch(const FunctionDecl *&Callee, Pointer &This) {
  // The class that decides calls through This now: the whole object
  // around it records it for each of its parts (setDynamic).
  if (This.Alloc == 0 || This.Fn)
    return true;
  Pointer Whole = This;
  if (!outermost(Whole))
    return false;
  const Cell *X = cellAt(Whole);
  if (!X || X->K != Cell::Record || X->Owners.empty())
    return true;
  SubobjectGraph G(X->Ty->getRecordDecl());
  int Here = nodeOf(G, Whole, This);
  if (Here < 0)
    return true;
  auto [S, R] = X->Owners[Here];
  if (!R)
    return true;

  // Which base of the class R This is, and what the tables of a compiled
  // program run for it (the same function, findFinalOverrider).
  bool Same = S == 0 && R == G.getClass();
  SubobjectGraph Own(R);
  auto ToWhole = [&](int K) { return Same ? K : mapSubobject(G, S, Own, K); };
  int N = -1;
  for (int K = 0; K != Own.size(); ++K)
    if (ToWhole(K) == Here) {
      N = K;
      break;
    }
  if (N < 0)
    return true;
  if (!Callee->isDestructor() && Own[N].Class != Callee->getParent())
    N = Own.primaryDescendant(N, Callee->getParent());
  if (N < 0)
    return true;
  Overrider O = findFinalOverrider(Own, N, Callee);

  // 'this' for it is the object of the class that declares it, as a thunk
  // makes it in a compiled program.
  This = addressOf(G, Whole, ToWhole(O.Node));
  Callee = O.Fn;
  return true;
}

bool Interp::adjustCovariant(QualType Over, QualType Base, RValue &Result) {
  // "Derived* clone() override" called as "Base* clone()": the caller
  // gets the Base in the Derived, as a thunk gives it.
  if (!Over || !Base || Over == Base || Result.kind() != RValue::Ptr ||
      Result.asPtr().isNull())
    return true;
  QualType O = Over->isPointer() ? Over->getPointee() : Over->getReferent();
  QualType B = Base->isPointer() ? Base->getPointee() : Base->getReferent();
  llvm::SmallVector<const FieldDecl *, 4> Way;
  if (!O || !B || !O->isRecord() || !B->isRecord() ||
      !O->getRecordDecl()->findBasePath(B->getRecordDecl(), Way))
    return true;
  Pointer P = Result.asPtr();
  for (const FieldDecl *F : Way) {
    if (F->isVirtualBase()) {
      Pointer In;
      if (!vbaseOf(P, RecordDecl::classOf(F), In))
        return false;
      P = std::move(In);
      continue;
    }
    P.Path.push_back(F->getIndex());
  }
  Result = RValue::pointer(std::move(P));
  return true;
}

std::string Interp::callText(const Frame &Fr) {
  if (!Fr.Callee)
    return "";
  std::string Text = nameOf(Fr.Callee) + "(";
  // The parameters after the address of the result and 'this'.
  size_t First =
      Convention::of(Fr.Callee, Fr.F->isBaseVariant()).firstParam();
  llvm::ArrayRef<ParamDecl *> Params = Fr.Callee->getParams();
  // A std::source_location is the caller's place, which the note is at:
  // "vector::operator[](5)", as written.
  auto IsPlace = [](QualType T) {
    const RecordDecl *R = T->isRecord() ? T->getRecordDecl() : nullptr;
    const ModuleDecl *M = R ? R->getModule() : nullptr;
    return M && M->getNamespace() == "std" &&
           R->getName() == "source_location";
  };
  bool Comma = false;
  for (size_t I = 0; I != Params.size(); ++I) {
    QualType PT = Params[I]->getType();
    if (IsPlace(PT))
      continue;
    if (Comma)
      Text += ", ";
    Comma = true;
    if (First + I >= Fr.Args.size() || PT->isRecord() || PT->isReference())
      Text += First + I < Fr.Args.size() && PT->isReference()
                  ? describe(Fr.Args[First + I].asPtr())
                  : "...";
    else
      Text += describe(Fr.Args[First + I], PT);
  }
  return Text + ")";
}

bool Interp::call(const FunctionDecl *Callee, const Function *F,
                  llvm::ArrayRef<RValue> Args, RValue &Result) {
  if (Stack.size() > Limits.Depth)
    return fail("calls functions more than " + std::to_string(Limits.Depth) +
                " deep; -fconstexpr-depth=N raises the limit");
  uintptr_t SP = llvm::getStackPointer();
  if ((SP < StackStart ? StackStart - SP : SP - StackStart) > StackRoom) {
    llvm::SaveAndRestore<uintptr_t> Start(StackStart);
    llvm::SaveAndRestore<size_t> Room(StackRoom, NewStack - (1u << 20));
    bool Ok = false;
    llvm::runOnNewStack(NewStack, [&] {
      StackStart = llvm::getStackPointer();
      Ok = call(Callee, F, Args, Result);
    });
    return Ok;
  }
  Frame Fr;
  Fr.F = F;
  Fr.Args = Args;
  Fr.CallLoc = CurLoc;
  Fr.Callee = Callee;
  Stack.push_back(&Fr);
  bool Ok = execute(Fr, Result);
  Stack.pop_back();
  // The local variables of the function end with it.
  for (uint32_t Slot : Fr.Slots)
    kill(Fr.Regs[Slot].asPtr().Alloc);
  Fr.Regs.clear();
  SpareRegs.push_back(std::move(Fr.Regs));
  if (Fr.ResultWas) {
    Allocation &A = Allocs[Fr.ResultWas->Alloc];
    A.Name = std::move(Fr.ResultWas->Name);
    A.Loc = Fr.ResultWas->Loc;
    A.Const = Fr.ResultWas->Const;
  }
  return Ok;
}

bool Interp::begin(const Pointer &At, QualType T) {
  Cell *C = navigate(At, /*Write=*/true, "creates an object in",
                     /*Creating=*/true);
  if (!C)
    return false;
  // T is what KIR has for the type: of an enum, its integers.
  if (repr(C->Ty).withoutConst() != repr(T).withoutConst())
    return fail("creates " + describeType(T) + " in " + describe(At) +
                ", which is storage for " + describeType(C->Ty));
  // In the storage of a const variable, a new object is undefined (C++
  // [basic.life]/10): the program may keep using the value it had. Not
  // in a const member, which a new object of the class around replaces.
  const Allocation &A = Allocs[At.Alloc];
  if (At.Path.empty() && A.Const) {
    fail("creates an object in the storage of " + A.Name +
         ", which is const: the program may go on using its old value");
    noteOrigin(A);
    return false;
  }
  // Whatever was there ends without its destructor, as C++ allows.
  *C = makeCell(C->Ty, C->Base);
  return true;
}

bool Interp::beginResult(Frame &Fr, Value Slot) {
  const Inst &I = Fr.F->getInst(Slot);
  const Pointer &At = Fr.Args[0].asPtr(); // Convention::resultIndex
  Cell *C = navigate(At, /*Write=*/true, "creates an object in",
                     /*Creating=*/true);
  if (!C)
    return false;
  *C = makeCell(C->Ty, C->Base);
  // A part of a bigger object goes by the name of that.
  llvm::StringRef Name = Fr.F->getString(I.A);
  if (!At.Path.empty())
    return true;
  Allocation &A = Allocs[At.Alloc];
  if (!Fr.ResultWas)
    Fr.ResultWas = {At.Alloc, A.Name, A.Loc, A.Const};
  A.Name = Name.empty() ? Fr.ResultWas->Name : "'" + Name.str() + "'";
  A.Loc = Name.empty() ? Fr.ResultWas->Loc : CurLoc;
  A.Const = I.Flags & SlotConst;
  return true;
}

bool Interp::finish(Pointer At, QualType T) {
  if (T->isRecord() && T->getRecordDecl()->isPolymorphic() && !outermost(At))
    return false;
  Cell *C = navigate(At, /*Write=*/false, "destroys");
  if (!C)
    return false;
  Cell Over;
  Over.Ty = C->Ty;
  Over.Base = C->Base;
  Over.Life = Cell::Ended;
  *C = std::move(Over);
  return true;
}

bool Interp::checkThis(const FunctionDecl *Callee,
                       llvm::ArrayRef<RValue> Args) {
  // A member function needs its object (a constructor makes it).
  if (!Callee->isMethod() || Callee->isConstructor())
    return true;
  size_t This = Convention::of(Callee).thisIndex();
  if (This >= Args.size() || Args[This].kind() != RValue::Ptr)
    return true;
  if (Args[This].asPtr().isNull())
    return fail("calls '" + nameOf(Callee) + "' through a null pointer");
  std::string &Act = Acts[Callee];
  if (Act.empty())
    Act = Callee->isDestructor() ? "destroys"
                                 : "calls '" + nameOf(Callee) + "' on";
  return use(Args[This].asPtr(), Act) != nullptr;
}

bool Interp::readText(Pointer P, std::optional<uint64_t> Length,
                      std::string &Out) {
  // More than a message would hold: the rest is left out.
  constexpr size_t Most = 1000;
  for (uint64_t N = 0; !Length || N != *Length; ++N) {
    Cell *C = navigate(P, /*Write=*/false, "reads");
    if (!C)
      return false;
    if (C->K != Cell::Scalar || C->V.kind() != RValue::Int || !C->Init)
      return fail("reads " + describe(P) + ", which is not a character");
    char Ch = static_cast<char>(C->V.asInt().getZExtValue());
    if (!Length && Ch == 0)
      break;
    if (Out.size() == Most) {
      Out += "...";
      break;
    }
    Out += Ch;
    if (!offset(P, 1, P))
      return false;
  }
  return true;
}

bool Interp::withinLifetime(const Pointer &P, bool &Within) {
  Within = false;
  if (P.Fn)
    return fail("asks 'std::is_within_lifetime' about a function");
  if (P.Alloc == 0)
    return fail("asks 'std::is_within_lifetime' about a null pointer");
  Allocation &A = Allocs[P.Alloc];
  // What a constant cannot use at all is an error, as for any use.
  if (A.isOpaque() || A.Pending)
    return navigate(P, /*Write=*/false, "asks about") != nullptr;
  if (!A.Alive)
    return true;
  const Cell *C = &A.root();
  for (size_t K = 0; K != P.Path.size(); ++K) {
    uint32_t Index = P.Path[K];
    if (C->Life != Cell::Alive)
      return true;
    if (C->K == Cell::Scalar || Index >= C->size())
      return fail("asks 'std::is_within_lifetime' about the address past "
                  "the end of an array");
    // A member of a union is within its lifetime when it is the one the
    // union holds.
    if (C->K == Cell::Record && C->Ty->getRecordDecl()->isUnion() &&
        C->Active != int(Index))
      return true;
    C = &C->at(Index);
  }
  if (P.PastEnd)
    return fail("asks 'std::is_within_lifetime' about the address past the "
                "end of an object");
  Within = C->Life == Cell::Alive;
  return true;
}

bool Interp::libraryStop(const FunctionDecl *Callee,
                         llvm::ArrayRef<RValue> Args) {
  const ModuleDecl *M = Callee->getModule();
  if (!M || M->getNamespace() != "std" || Callee->getParent())
    return true;
  bool Assert = Callee->getName() == "fail_assert";
  bool Panic = Assert || Callee->getName() == "panic";
  if (!Panic && Callee->getName() != "fail")
    return true;
  if (Args.empty() || Args[0].kind() != RValue::Ptr)
    return true;
  std::optional<uint64_t> Length;
  if (!Panic) {
    if (Args.size() < 2 || Args[1].kind() != RValue::Int)
      return true;
    Length = Args[1].asInt().getZExtValue();
  }
  std::string Text;
  if (Args[0].asPtr().isNull())
    Text = "(null)";
  else if (!readText(Args[0].asPtr(), Length, Text))
    return false;
  // "panics: the queue is full", "stops the program: std::vector: index 5
  // is out of range, the size is 3".
  LibraryStopping = true;
  return fail((Assert  ? "fails the assertion: "
               : Panic ? "panics: "
                       : "stops the program: ") +
              llvm::StringRef(Text).rtrim("\n"));
}

bool Interp::callInst(Frame &Fr, const Inst &I, const FunctionDecl *Callee,
                      llvm::ArrayRef<uint32_t> Operands, RValue &Out) {
  llvm::SmallVector<RValue, 8> Args;
  for (uint32_t Op : Operands)
    Args.push_back(Fr.Regs[Op]);
  const FunctionDecl *Called = Callee;
  if (!checkThis(Callee, Args))
    return false;
  if (I.Opcode == Op::Call && I.Flags == CallVirtual) {
    // Virtual: the function of the class the object is.
    size_t This = Convention::of(Callee).thisIndex();
    if (This >= Args.size() || Args[This].kind() != RValue::Ptr)
      return fail("calls a virtual function without an object");
    if (Args[This].asPtr().isNull())
      return fail("calls '" + nameOf(Callee) + "' through a null pointer");
    // C++ [expr.const]: the class of an object the computation did not
    // make is not known, whatever its type says.
    if (!Args[This].asPtr().Fn && Allocs[Args[This].asPtr().Alloc].isOpaque()) {
      fail("calls virtual function '" + nameOf(Callee) + "' on " +
           describe(Args[This].asPtr()) +
           ", and which class that object is is not known while compiling");
      noteDeclared(Allocs[Args[This].asPtr().Alloc]);
      return false;
    }
    Pointer Object = Args[This].asPtr();
    if (!dispatch(Callee, Object))
      return false;
    Args[This] = RValue::pointer(std::move(Object));
  }
  if (!libraryStop(Callee, Args))
    return false;
  if (!mayRun(Callee)) {
    fail("calls '" + nameOf(Callee) + "', which is not constexpr");
    noteAt(Callee->getNameLoc(), "'" + nameOf(Callee) + "' is declared here");
    return false;
  }
  InterpHost::Missing Why = InterpHost::Missing::NoBody;
  const Function *F = Bodies.lookup(Callee);
  if (!F)
    F = Host.getFunction(Callee, Why);
  if (F) {
    Bodies[Callee] = F;
  } else {
    switch (Why) {
    case InterpHost::Missing::NoBody:
      fail("calls '" + nameOf(Callee) +
           "', which is declared but never defined");
      break;
    case InterpHost::Missing::Errors:
      // Its body has errors, or uses something that has: reported there.
      return failOfErrors();
    case InterpHost::Missing::BeingChecked:
      fail("calls '" + nameOf(Callee) + "' from inside its own body, "
           "which is not compiled until it has been checked");
      break;
    }
    noteAt(Callee->getNameLoc(), "'" + nameOf(Callee) + "' is declared here");
    return false;
  }
  if (I.Opcode == Op::Call && I.Flags == CallBaseVariant) {
    F = F->getBaseVariant();
    if (!F)
      return fail("calls the version for a base of '" + nameOf(Callee) +
                  "', which does not exist");
  }
  if (!call(Callee, F, Args, Out))
    return false;
  return adjustCovariant(Callee->getReturnType(), Called->getReturnType(),
                         Out);
}

//===----------------------------------------------------------------------===//
// Running a function
//===----------------------------------------------------------------------===//

bool Interp::execute(Frame &Fr, RValue &Result) {
  const Function &F = *Fr.F;
  if (!SpareRegs.empty())
    Fr.Regs = SpareRegs.pop_back_val();
  // Two more for the operands of one lane (lanes).
  Fr.Regs.resize(F.getNumInsts() + 2);
  // Storage that holds zero from the start of the call exists before
  // control gets to its Slot (a flag that says whether a temporary was
  // made is read where the temporary may not have been).
  auto [Zeroed, First] = ZeroedSlots.try_emplace(&F);
  if (First)
    for (uint32_t Id = 1; Id < F.getNumInsts(); ++Id)
      if (F.getInst({Id}).Opcode == Op::Slot &&
          (F.getInst({Id}).Flags & SlotZeroed))
        Zeroed->second.push_back(Id);
  for (uint32_t Id : Zeroed->second) {
    const Inst &I = F.getInst({Id});
    Cell C = makeCell(F.getType(I.Ty));
    zeroCell(C);
    uint32_t A = allocate(Allocation::Local, std::move(C),
                          "'" + F.getString(I.A).str() + "'", F.getLoc({Id}));
    Fr.Slots.push_back(Id);
    Pointer P;
    P.Alloc = A;
    Fr.Regs[Id] = RValue::pointer(P);
  }
  Block Cur{0}, Prev;
  while (true) {
    if (++Steps > Limits.Steps)
      return fail("takes more than " + std::to_string(Limits.Steps) +
                  " steps; -fconstexpr-steps=N raises the limit");
    const BlockData &BD = F.getBlock(Cur);
    size_t K = 0;
    // The phis of the block take their values all at once, from the edge
    // that was taken.
    llvm::SmallVector<std::pair<uint32_t, RValue>, 4> Phis;
    for (; K != BD.Insts.size(); ++K) {
      const Inst &I = F.getInst({BD.Insts[K]});
      if (I.Opcode != Op::Phi)
        break;
      llvm::ArrayRef<uint32_t> Edges = F.getOperands(I.A, 2 * I.B);
      bool Found = false;
      for (size_t E = 0; E != Edges.size(); E += 2)
        if (Edges[E + 1] == Prev.Id) {
          Phis.push_back({BD.Insts[K], Fr.Regs[Edges[E]]});
          Found = true;
          break;
        }
      if (!Found)
        return fail("reaches a phi from a block it does not name (a bug "
                    "in the compiler)");
    }
    for (auto &[Id, V] : Phis)
      Fr.Regs[Id] = std::move(V);
    Block Next;
    for (; K != BD.Insts.size(); ++K) {
      bool Returned = false;
      if (!step(Fr, {BD.Insts[K]}, Next, Returned, Result))
        return false;
      if (Returned)
        return true;
      if (Next)
        break;
    }
    if (!Next)
      return fail("runs off the end of a block (a bug in the compiler)");
    Prev = Cur;
    Cur = Next;
  }
}

bool Interp::step(Frame &Fr, Value V, Block &Next, bool &Returned,
                  RValue &Result) {
  CurLoc = Fr.F->getLoc(V);
  return perform(Fr, V, Fr.F->getInst(V), Fr.Regs[V.Id], Next, Returned,
                 Result);
}

// Each lane by itself, with the instruction for one number where there is
// one, so that the two cannot give different answers.
bool Interp::lanes(Frame &Fr, Value V, const Inst &I, RValue &Out) {
  const Function &F = *Fr.F;
  const LaneOperands L = F.getLanes(I);
  const QualType From = F.getType(L.From), To = F.getType(L.To);
  std::vector<RValue> &R = Fr.Regs;
  auto At = [&](size_t Operand, unsigned Lane, bool Write) -> Cell * {
    Pointer P;
    if (!offset(R[L.Values[Operand]].asPtr(), Lane, P))
      return nullptr;
    Cell *C = navigate(P, Write, Write ? "writes" : "reads");
    if (C && !Write && !C->Init) {
      fail("reads " + describe(P) + ", which has no value yet");
      return nullptr;
    }
    return C;
  };
  // All is read before anything is written.
  auto Read = [&](size_t Operand, unsigned N, std::vector<RValue> &Into) {
    for (unsigned K = 0; K != N; ++K) {
      Cell *C = At(Operand, K, /*Write=*/false);
      if (!C)
        return false;
      Into.push_back(C->V);
    }
    return true;
  };
  auto Write = [&](const std::vector<RValue> &Values) {
    for (unsigned K = 0; K != Values.size(); ++K) {
      Cell *C = At(0, K, /*Write=*/true);
      if (!C)
        return false;
      C->V = Values[K];
      C->Init = true;
    }
    return true;
  };
  // One instruction on X and Y, as if they were in registers.
  const uint32_t Spare = F.getNumInsts();
  auto Do = [&](Op O, const RValue &X, const RValue &Y, uint32_t Ty,
                uint32_t B, uint32_t C, RValue &Z) {
    R[Spare] = X;
    R[Spare + 1] = Y;
    Inst One{O, 0, Ty, Spare, B, C};
    Block Next;
    bool Returned = false;
    RValue Result;
    return perform(Fr, V, One, Z, Next, Returned, Result);
  };

  using enum LaneOp;
  const unsigned N = L.Lanes;
  std::vector<RValue> A, B, C, Z(L.How < Sum ? N : 0);
  auto Each = [&](Op O, bool Mask = false) {
    for (unsigned K = 0; K != N; ++K) {
      if (!Do(O, A[K], B.empty() ? RValue() : B[K], L.From, Spare + 1, 0,
              Z[K]))
        return false;
      if (Mask)
        Z[K] = RValue::integer(APInt(
            widthOf(To), Z[K].asInt().isZero() ? 0 : -1, /*isSigned=*/true));
    }
    return Write(Z);
  };
  // Of the instructions for one number, by LaneOp.
  static constexpr Op Same[] = {
      Op::Invalid, Op::Invalid, Op::Neg,     Op::Not, Op::Sqrt, Op::Floor,
      Op::Ceil,    Op::Trunc,   Op::Round,   Op::FAbs, Op::Add, Op::Sub,
      Op::Mul,     Op::Div,     Op::And,     Op::Or,  Op::Xor,  Op::MulHigh,
      Op::Shl,     Op::Shr,     Op::Eq,      Op::Lt,  Op::Le};
  switch (L.How) {
  case Splat:
    return Write(std::vector<RValue>(N, R[L.Values[1]]));
  case Copy:
    return Read(1, N, A) && Write(A);
  case Neg:
  case Not:
  case Sqrt:
  case Floor:
  case Ceil:
  case Trunc:
  case Round:
  case FAbs:
    return Read(1, N, A) && Each(Same[unsigned(L.How)]);
  case Add:
  case Sub:
  case Mul:
  case Div:
  case And:
  case Or:
  case Xor:
  case MulHigh:
    return Read(1, N, A) && Read(2, N, B) && Each(Same[unsigned(L.How)]);
  case Equal:
  case Less:
  case LessEqual:
    return Read(1, N, A) && Read(2, N, B) &&
           Each(Same[unsigned(L.How)], /*Mask=*/true);
  case Shl:
  case Shr: {
    if (!Read(1, N, A))
      return false;
    uint32_t CountTy = F.getInst({L.Values[2]}).Ty;
    for (unsigned K = 0; K != N; ++K)
      if (!Do(Same[unsigned(L.How)], A[K], R[L.Values[2]], L.From, Spare + 1,
              CountTy, Z[K]))
        return false;
    return Write(Z);
  }
  case Select:
    if (!Read(1, N, A) || !Read(2, N, B) || !Read(3, N, C))
      return false;
    for (unsigned K = 0; K != N; ++K)
      Z[K] = A[K].asInt().isNegative() ? B[K] : C[K];
    return Write(Z);
  case Convert:
    if (!Read(1, N, A))
      return false;
    for (unsigned K = 0; K != N; ++K)
      if (!Do(Op::Convert, A[K], RValue(), L.To, L.From, 0, Z[K]))
        return false;
    return Write(Z);
  case Permute:
    if (!Read(1, L.Indices[0], A))
      return false;
    for (unsigned K = 0; K != N; ++K)
      Z[K] = A[L.Indices[1 + K]];
    return Write(Z);
  case DotAdd: {
    if (!Read(0, N, C) || !Read(1, 4 * N, A) || !Read(2, 4 * N, B))
      return false;
    for (unsigned K = 0; K != 4 * N; ++K) {
      APInt X = isSigned(From) ? A[K].asInt().sext(32) : A[K].asInt().zext(32);
      APInt Y = L.Indices[0] ? B[K].asInt().sext(32) : B[K].asInt().zext(32);
      C[K / 4] = RValue::integer(C[K / 4].asInt() + X * Y);
    }
    return Write(C);
  }
  case Sum:
  case Min:
  case Max:
  case AllOf:
  case AnyOf: {
    if (!Read(0, N, A))
      return false;
    APInt X = A[0].asInt();
    for (const RValue &Y : llvm::drop_begin(A)) {
      bool Less = isSigned(From) ? Y.asInt().slt(X) : Y.asInt().ult(X);
      bool Greater = isSigned(From) ? Y.asInt().sgt(X) : Y.asInt().ugt(X);
      if (L.How == Sum)
        X += Y.asInt();
      else if (L.How == AllOf)
        X &= Y.asInt();
      else if (L.How == AnyOf)
        X |= Y.asInt();
      else if (L.How == Min ? Less : Greater)
        X = Y.asInt();
    }
    Out = RValue::integer(X);
    return true;
  }
  case Bits: {
    if (!Read(0, N, A))
      return false;
    APInt X(64, 0);
    for (unsigned K = 0; K != N; ++K)
      X.setBitVal(K, A[K].asInt().isNegative());
    Out = RValue::integer(X);
    return true;
  }
  }
  llvm_unreachable("unknown lane operation");
}

bool Interp::perform(Frame &Fr, Value V, const Inst &I, RValue &Out,
                     Block &Next, bool &Returned, RValue &Result) {
  const Function &F = *Fr.F;
  QualType T = F.getType(I.Ty);
  std::vector<RValue> &R = Fr.Regs;

  switch (I.Opcode) {
  case Op::Invalid:
    return fail("runs an invalid instruction (a bug in the compiler)");

  //===--- Values -------------------------------------------------------===//
  case Op::Param:
    if (I.A >= Fr.Args.size())
      return fail("reads a parameter it was not given (a bug in the "
                  "compiler)");
    Out = Fr.Args[I.A];
    return true;
  case Op::ConstInt:
    Out = RValue::integer(intOf(F.getInt(I.A), widthOf(T)));
    return true;
  case Op::ConstFloat: {
    Out = RValue::floating(parseFloatDigits(semanticsOf(T), F.getString(I.A)));
    return true;
  }
  case Op::ConstNull:
    Out = RValue::pointer({});
    return true;
  case Op::Consteval:
    // The interpreter is what runs code while compiling.
    Out = RValue::integer(intOf(1, widthOf(T)));
    return true;
  case Op::String: {
    Pointer P;
    P.Alloc = stringAlloc(F.getString(I.A));
    P.Path.push_back(0);
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Global:
  case Op::LocalConst: {
    Pointer P;
    if (!(I.Flags == GlobalTemporary ? temporaryAlloc(F.getGlobal(I.A), P.Alloc)
                                     : globalAlloc(F.getGlobal(I.A), P.Alloc)))
      return false;
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Unknown: {
    const UnknownRef &U = F.getUnknown(I.A);
    auto [It, New] = Unknowns.try_emplace({U.D, int(U.TheKind)}, 0);
    if (New) {
      std::string Name;
      if (U.TheKind == UnknownRef::This)
        Name = U.Ty->getRecordDecl()->getClosure() ? "the lambda's object"
                                                   : "'*this'";
      else if (U.TheKind == UnknownRef::Reference)
        Name = "the object '" + U.D->getName().str() + "' refers to";
      else
        Name = "'" + U.D->getName().str() + "'";
      It->second = allocate(Allocation::Constant, makeOpaque(U.Ty), Name,
                            U.D ? U.D->getNameLoc() : llvm::SMLoc());
      Allocs[It->second].Unknown = &U;
    }
    Pointer P;
    P.Alloc = It->second;
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Static: {
    Pointer P;
    if (!staticAlloc(F.getStatic(I.A), P.Alloc))
      return false;
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Function: {
    Pointer P;
    P.Fn = F.getCallee(I.A);
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::ConstObject: {
    const StaticLocalRef &C = F.getConstant(I.A);
    Pointer P;
    if (!constObjectAlloc(C.Init, C.Object.withoutConst(), C.Var, P.Alloc))
      return false;
    Out = RValue::pointer(std::move(P));
    return true;
  }

  //===--- Memory -------------------------------------------------------===//
  case Op::Slot: {
    if (I.Flags & SlotResult) {
      Out = Fr.Args[0];
      return beginResult(Fr, V);
    }
    Cell C = makeCell(T);
    if (I.Flags & SlotZeroed) {
      // Made when the frame started (execute); zero again.
      zeroCell(C);
      Allocs[Out.asPtr().Alloc].root() = std::move(C);
      return true;
    }
    bool Temp = I.Flags & SlotTemporary;
    std::string Name = Temp || F.getString(I.A).empty()
                           ? std::string("a temporary object")
                           : "'" + F.getString(I.A).str() + "'";
    // Reached again, in a loop: the object from before is over (if an End
    // has not said so already), and a new one begins.
    if (Out.kind() == RValue::None)
      Fr.Slots.push_back(V.Id);
    else
      kill(Out.asPtr().Alloc);
    Pointer P;
    P.Alloc = allocate(Temp ? Allocation::Temporary : Allocation::Local,
                       std::move(C), Name, CurLoc);
    Allocs[P.Alloc].Const = I.Flags & SlotConst;
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::End: {
    if (const Inst &Slot = F.getInst({I.A}); Slot.Flags & SlotResult)
      return finish(R[I.A].asPtr(), F.getType(Slot.Ty));
    if (uint32_t Id = R[I.A].asPtr().Alloc; Id && Allocs[Id].Alive)
      kill(Id);
    return true;
  }
  // Nothing else runs while compiling, so these are what they are made of.
  case Op::AtomicFence:
    return true;
  case Op::CpuCounter:
    return fail("reads the processor's counter, which only the program can");
  case Op::AtomicUpdate:
  case Op::AtomicCompareExchange: {
    bool Swaps = I.Opcode == Op::AtomicCompareExchange;
    Value At{Swaps ? I.A : I.B};
    auto Read = [&](Value Addr) -> std::optional<RValue> {
      Cell *C = navigate(R[Addr.Id].asPtr(), /*Write=*/false, "reads");
      if (!C)
        return std::nullopt;
      if (!C->Init) {
        fail("reads " + describe(R[Addr.Id].asPtr()) +
             ", which has no value yet");
        return std::nullopt;
      }
      return C->V;
    };
    auto Write = [&](Value Addr, const RValue &New) {
      Cell *C = navigate(R[Addr.Id].asPtr(), /*Write=*/true, "writes");
      if (C)
        C->V = New;
      return C != nullptr;
    };
    std::optional<RValue> Was = Read(At);
    if (!Was)
      return false;
    if (Swaps) {
      std::optional<RValue> Expected = Read({I.B});
      if (!Expected)
        return false;
      bool Same = Was->kind() == RValue::Int
                      ? Was->asInt() == Expected->asInt()
                      : Was->asPtr() == Expected->asPtr();
      Out = RValue::integer(APInt(1, Same));
      return (!Same || Write(At, R[I.C])) && Write({I.B}, *Was);
    }
    Out = *Was;
    RValue New = R[I.A];
    switch (kir::updateOf(I.Flags)) {
    case AtomicUpdate::Exchange:
      break;
    case AtomicUpdate::Add:
      New = RValue::integer(Was->asInt() + New.asInt());
      break;
    case AtomicUpdate::Sub:
      New = RValue::integer(Was->asInt() - New.asInt());
      break;
    case AtomicUpdate::And:
      New = RValue::integer(Was->asInt() & New.asInt());
      break;
    case AtomicUpdate::Or:
      New = RValue::integer(Was->asInt() | New.asInt());
      break;
    case AtomicUpdate::Xor:
      New = RValue::integer(Was->asInt() ^ New.asInt());
      break;
    }
    return Write(At, New);
  }
  case Op::AtomicLoad:
  case Op::Load: {
    Cell *C = navigate(R[I.A].asPtr(), /*Write=*/false, "reads");
    if (!C)
      return false;
    if (C->K != Cell::Scalar)
      return fail("reads a whole object as a value (a bug in the compiler)");
    if (!C->Init) {
      fail("reads " + describe(R[I.A].asPtr()) + ", which has no value yet");
      return false;
    }
    Out = C->V;
    // A pointer read as a pointer, a number as a number of that type.
    if (Out.kind() == RValue::Int && isIntLike(T) &&
        Out.asInt().getBitWidth() != widthOf(T))
      return fail("reads a " + describeType(C->Ty) + " as a " +
                  describeType(T));
    if ((Out.kind() == RValue::Float) != repr(T)->isFloating())
      return fail("reads a " + describeType(C->Ty) + " as a " +
                  describeType(T));
    return true;
  }
  case Op::AtomicStore:
  case Op::Store: {
    Cell *C = navigate(R[I.B].asPtr(), /*Write=*/true, "writes");
    if (!C)
      return false;
    if (C->K != Cell::Scalar)
      return fail("writes a value over a whole object (a bug in the "
                  "compiler)");
    C->V = R[I.A];
    C->Init = true;
    return true;
  }
  case Op::Zero: {
    Pointer P = R[I.A].asPtr();
    for (uint64_t Left = F.getInt(I.B);;) {
      Cell *C = navigate(P, /*Write=*/true, "writes");
      if (!C)
        return false;
      zeroCell(*C);
      if (--Left == 0)
        return true;
      if (!offset(P, 1, P))
        return false;
    }
  }
  case Op::Copy: {
    if (R[I.A].asPtr() == R[I.B].asPtr())
      return true;
    // Copying an object with nothing in it reads nothing, so it can be one
    // of the program, whose value is not known.
    Cell *Src = navigate(R[I.B].asPtr(), /*Write=*/false, "reads",
                         /*Creating=*/false, /*OnlyUse=*/holdsNothing(T));
    if (!Src)
      return false;
    Cell Copy = *Src;
    Cell *Dest = navigate(R[I.A].asPtr(), /*Write=*/true, "writes");
    if (!Dest)
      return false;
    *Dest = std::move(Copy);
    return true;
  }
  case Op::BitCast:
    return bitCast(T, F.getType(I.C), R[I.A].asPtr(), R[I.B].asPtr());
  case Op::Field: {
    // Only the address: whether the member can be read or written is up
    // to what is done with it (a member of a union is named before it is
    // written to and made active).
    Pointer P = R[I.A].asPtr();
    if (P.isNull() && (I.Flags & BaseKeepsNull)) {
      Out = R[I.A];
      return true;
    }
    if (P.isNull())
      return fail("uses a member through a null pointer");
    P.Path.push_back(I.B);
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Decay: {
    Pointer P = R[I.A].asPtr();
    if (P.isNull())
      return fail("uses an array through a null pointer");
    P.Path.push_back(0);
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Outer: {
    Pointer P = R[I.A].asPtr();
    if (P.isNull() && (I.Flags & BaseKeepsNull)) {
      Out = R[I.A];
      return true;
    }
    if (P.Path.empty() && P.Alloc && !P.Fn &&
        Allocs[P.Alloc].isUnknownIdentity()) {
      fail("casts " + Allocs[P.Alloc].Name + " to a class derived from its "
           "type, and whether it is a part of an object of that class is "
           "not known while compiling");
      noteDeclared(Allocs[P.Alloc]);
      return false;
    }
    if (P.Path.empty() || P.Path.back() != I.B)
      return fail("casts a pointer to a base to the class around it, and "
                  "the object is not part of one");
    P.Path.pop_back();
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::Reinterpret:
    return fail("converts a pointer with 'reinterpret_cast', which code that "
                "runs while compiling cannot do: the object it points to "
                "would be used as one of another type");
  case Op::CompleteObject: {
    Pointer P = R[I.A].asPtr();
    if (P.isNull()) {
      Out = R[I.A];
      return true;
    }
    // Outside its lifetime it is undefined (C++ [basic.life]/6.5).
    if (!use(P, "uses dynamic_cast on"))
      return false;
    if (!outermost(P))
      return false;
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::VBase: {
    // Where the whole object around A has it: what the table of A says.
    const Pointer &P = R[I.A].asPtr();
    if (P.isNull())
      return fail("finds a virtual base through a null pointer");
    if (!use(P, "finds a virtual base of"))
      return false;
    Pointer In;
    const FieldDecl *M = T->getRecordDecl()->getFields()[I.B];
    if (!vbaseOf(P, RecordDecl::classOf(M), In))
      return false;
    Out = RValue::pointer(std::move(In));
    return true;
  }
  case Op::VBaseAt: {
    Pointer P = R[I.A].asPtr();
    P.Path.push_back(uint32_t(T->getRecordDecl()->getFields().size() + I.B));
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::VTT: {
    const RecordDecl *X = T->getRecordDecl();
    auto [It, New] = VTTs.try_emplace(X, 0);
    if (New) {
      llvm::SmallVector<std::pair<int, int>, 8> Entries;
      getVTTEntries(SubobjectGraph(X), Entries);
      Cell Root = makeArray(Ctx.getPointerType(Ctx.getVoidType()),
                            Entries.size());
      zeroCell(Root);
      It->second = allocate(Allocation::Constant, std::move(Root),
                            "the VTT of '" + X->getName().str() + "'",
                            llvm::SMLoc());
      Allocs[It->second].ReadOnly = true;
    }
    Pointer P;
    P.Alloc = It->second;
    P.Path.push_back(I.B);
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::SetVPtrVTT:
    return setDynamic(R[I.A].asPtr(), T->getRecordDecl());
  case Op::Offset: {
    Pointer P;
    if (!offset(R[I.A].asPtr(), R[I.B].asInt().getSExtValue(), P))
      return false;
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::PtrDiff: {
    const Pointer &A = R[I.A].asPtr(), &B = R[I.B].asPtr();
    uint32_t AI = 0, BI = 0;
    Pointer AP = A, BP = B;
    bool AArr = arrayOf(AP, AI), BArr = arrayOf(BP, BI);
    AP.Path.pop_back_n(AArr ? 1 : 0);
    BP.Path.pop_back_n(BArr ? 1 : 0);
    if (A.isNull() && B.isNull()) {
      Out = RValue::integer(APInt(64, 0));
      return true;
    }
    if (AP.Alloc != BP.Alloc || AP.Path != BP.Path || AArr != BArr ||
        A.isNull() || B.isNull())
      return fail("subtracts pointers to different objects");
    int64_t D = AArr ? int64_t(AI) - int64_t(BI)
                     : int64_t(A.PastEnd) - int64_t(B.PastEnd);
    Out = RValue::integer(APInt(64, uint64_t(D)));
    return true;
  }

  //===--- Computation --------------------------------------------------===//
  case Op::Neg:
    if (R[I.A].kind() == RValue::Float) {
      APFloat X = R[I.A].asFloat();
      X.changeSign();
      Out = RValue::floating(X);
    } else {
      Out = RValue::integer(-R[I.A].asInt());
    }
    return true;
  case Op::Not:
    Out = RValue::integer(~R[I.A].asInt());
    return true;
  case Op::PopCount:
  case Op::CountLeadingZeros:
  case Op::CountTrailingZeros: {
    const APInt &X = R[I.A].asInt();
    unsigned N = I.Opcode == Op::PopCount            ? X.popcount()
                 : I.Opcode == Op::CountLeadingZeros ? X.countl_zero()
                                                     : X.countr_zero();
    Out = RValue::integer(APInt(widthOf(T), N));
    return true;
  }
  case Op::ByteSwap: {
    const APInt &X = R[I.A].asInt();
    Out = RValue::integer(X.getBitWidth() == 8 ? X : X.byteSwap());
    return true;
  }
  case Op::Sqrt: {
    // The square root is exactly rounded, so the compiler's machine gives
    // the same bits as the program's. The sign of the NaN of a negative
    // number is what differs between machines; here it is positive.
    APFloat X = R[I.A].asFloat();
    if (X.isNegative() && !X.isZero() && !X.isNaN())
      X = APFloat::getQNaN(X.getSemantics());
    else if (!X.isNaN())
      X = &X.getSemantics() == &APFloat::IEEEsingle()
              ? APFloat(std::sqrt(X.convertToFloat()))
              : APFloat(std::sqrt(X.convertToDouble()));
    Out = RValue::floating(X);
    return true;
  }
  case Op::Floor:
  case Op::Ceil:
  case Op::Trunc:
  case Op::Round: {
    APFloat X = R[I.A].asFloat();
    X.roundToIntegral(I.Opcode == Op::Floor   ? APFloat::rmTowardNegative
                      : I.Opcode == Op::Ceil  ? APFloat::rmTowardPositive
                      : I.Opcode == Op::Trunc ? APFloat::rmTowardZero
                                              : APFloat::rmNearestTiesToAway);
    Out = RValue::floating(X);
    return true;
  }
  case Op::FAbs: {
    APFloat X = R[I.A].asFloat();
    X.clearSign();
    Out = RValue::floating(X);
    return true;
  }
  case Op::MulHigh: {
    const APInt &A = R[I.A].asInt(), &B = R[I.B].asInt();
    unsigned W = A.getBitWidth();
    auto Widen = [&](const APInt &X) {
      return isSigned(T) ? X.sext(2 * W) : X.zext(2 * W);
    };
    Out = RValue::integer((Widen(A) * Widen(B)).lshr(W).trunc(W));
    return true;
  }
  case Op::Add:
  case Op::Sub:
  case Op::Mul:
  case Op::Div:
  case Op::Rem:
  case Op::And:
  case Op::Xor:
  case Op::Or:
    return arith(I.Opcode, R[I.A], R[I.B], T, Out);
  case Op::Shl:
  case Op::Shr: {
    const APInt &A = R[I.A].asInt(), &B = R[I.B].asInt();
    QualType CountTy = F.getType(I.C);
    unsigned W = A.getBitWidth();
    if (B.uge(W)) {
      if (isSigned(CountTy) && B.isNegative())
        return fail("shifts by " + llvm::toString(B, 10, true) +
                    ", a negative amount");
      return fail("shifts by " + llvm::toString(B, 10, false) +
                  " bits, and '" + describeType(T) + "' has only " +
                  std::to_string(W));
    }
    unsigned N = B.getZExtValue();
    if (I.Opcode == Op::Shl)
      Out = RValue::integer(A.shl(N));
    else
      Out = RValue::integer(isSigned(T) ? A.ashr(N) : A.lshr(N));
    return true;
  }
  case Op::Lt:
  case Op::Gt:
  case Op::Le:
  case Op::Ge:
  case Op::Eq:
  case Op::Ne:
    return compare(I.Opcode, R[I.A], R[I.B], T, Out);
  case Op::Convert:
    return convert(R[I.A], F.getType(I.B), T, Out);
  case Op::Lanes:
    return lanes(Fr, V, I, Out);
  case Op::Phi:
    return true; // taken care of when the block was entered

  case Op::Call:
    return callInst(Fr, I, F.getCallee(I.A), F.getOperands(I.B, I.C), Out);
  case Op::CallIndirect: {
    llvm::ArrayRef<uint32_t> Ops = F.getOperands(I.B, I.C);
    const Pointer &Fn = R[Ops[0]].asPtr();
    if (!Fn.Fn)
      return fail(Fn.isNull() ? "calls a null function pointer"
                              : "calls a pointer that does not point to a "
                                "function");
    return callInst(Fr, I, Fn.Fn, Ops.drop_front(), Out);
  }
  case Op::Allocate: {
    uint64_t N = R[I.A].asInt().getZExtValue();
    constexpr uint64_t Max = uint64_t(1) << 24;
    if (N > Max)
      return fail("allocates " + std::to_string(N) +
                  " objects; the compiler allows at most " +
                  std::to_string(Max) + " in one allocation");
    // The elements begin at std::construct_at.
    Cell C;
    C.K = Cell::Array;
    C.Ty = T;
    Cell Empty;
    Empty.Ty = T;
    Empty.Life = Cell::NotCreated;
    C.Elems.assign(N, Empty);
    Pointer P;
    P.Alloc = allocate(Allocation::Heap, std::move(C),
                       "memory from 'std::allocate'", CurLoc);
    P.Path.push_back(0);
    Out = RValue::pointer(std::move(P));
    return true;
  }
  case Op::IsWithinLifetime: {
    bool Within = false;
    if (!withinLifetime(R[I.A].asPtr(), Within))
      return false;
    Out = RValue::integer(intOf(Within, widthOf(T)));
    return true;
  }
  case Op::Deallocate: {
    const Pointer &P = R[I.A].asPtr();
    if (P.isNull())
      return true;
    if (P.Fn || Allocs[P.Alloc].Kind != Allocation::Heap ||
        P.Path.size() != 1 || P.Path[0] != 0)
      return fail("frees " + describe(P) +
                  ", which is not the start of memory from 'std::allocate'");
    Allocation &A = Allocs[P.Alloc];
    if (!A.Alive)
      return fail("frees memory that was freed before");
    // C++ requires the count std::allocate was given ([allocator.members]).
    uint64_t N = R[I.B].asInt().getZExtValue();
    if (N != A.root().Elems.size()) {
      fail("frees memory for " + std::to_string(N) + " object" +
           (N == 1 ? "" : "s") + ", but it was allocated for " +
           std::to_string(A.root().Elems.size()));
      if (A.Loc.isValid())
        noteAt(A.Loc, "it was allocated here");
      return false;
    }
    A.Alive = false;
    return true;
  }
  case Op::Begin:
    return begin(R[I.A].asPtr(), T);
  case Op::Finish:
    return finish(R[I.A].asPtr(), T);
  case Op::Alive: {
    const Pointer &P = R[I.A].asPtr();
    if (P.isNull())
      return true;
    if (I.Flags & AliveOrNotMade) {
      const Cell *C = P.Alloc < Allocs.size() && Allocs[P.Alloc].Alive
                          ? cellAt(P)
                          : nullptr;
      if (C && C->Life != Cell::Ended)
        return true;
    }
    return use(P, "static_casts a pointer to") != nullptr;
  }
  case Op::Activate: {
    Cell *C =
        navigate(R[I.A].asPtr(), /*Write=*/true, "assigns to a member of");
    if (!C)
      return false;
    if (C->K != Cell::Record || !C->Ty->getRecordDecl()->isUnion())
      return fail("makes a member of something that is not a union active "
                  "(a bug in the compiler)");
    if (C->Active != int(I.B))
      activateMember(*C, I.B);
    return true;
  }
  case Op::SetVPtr:
    return setDynamic(R[I.A].asPtr(), T->getRecordDecl());
  case Op::StaticBegin:
  case Op::StaticDone:
  case Op::AtExit:
    return fail("initializes a static local variable, which would outlive "
                "the computation");

  //===--- Ends of blocks -----------------------------------------------===//
  case Op::Jump:
    Next = {I.A};
    return true;
  case Op::Branch:
    Next = R[I.A].isTrue() ? Block{I.B} : Block{I.C};
    return true;
  case Op::Switch: {
    llvm::ArrayRef<uint32_t> Ops = F.getOperands(I.B, 1 + 2 * I.C);
    Next = {Ops[0]};
    const APInt &X = R[I.A].asInt();
    for (size_t K = 1; K + 1 < Ops.size(); K += 2)
      if (X == intOf(F.getInt(Ops[K]), X.getBitWidth())) {
        Next = {Ops[K + 1]};
        break;
      }
    return true;
  }
  case Op::Return:
    if (I.Flags == ReturnValue)
      Result = R[I.A];
    Returned = true;
    return true;
  case Op::Unreachable:
    return fail("gets to code that control never gets to (a bug in the "
                "compiler)");
  case Op::Trap:
    return fail("finds no value for this 'try'");
  }
  return fail("runs an instruction the interpreter does not know");
}

const ConstValue *Interp::run(const Function &F, const Function *Destroy) {
  QualType T = F.getResultType();
  std::vector<RValue> Args;
  uint32_t ResultAlloc = 0;
  // A class is built at an address passed first.
  if (T && T->isRecord()) {
    ResultAlloc = allocate(Allocation::Result, makeCell(T), "the result",
                           llvm::SMLoc());
    Pointer P;
    P.Alloc = ResultAlloc;
    Args.push_back(RValue::pointer(P));
  }
  Frame Fr;
  Fr.F = &F;
  Fr.Args = Args;
  Stack.push_back(&Fr);
  RValue Result;
  bool Ok = execute(Fr, Result);
  Stack.pop_back();
  if (!Ok)
    return nullptr;
  // What std::allocate gave has to be given back before the end (C++20).
  auto Leaks = [&] {
    for (const Allocation &A : Allocs)
      if (A.Kind == Allocation::Heap && A.Alive) {
        CurLoc = llvm::SMLoc();
        fail("allocates memory and does not free it");
        Failure.Notes.insert(Failure.Notes.begin(),
                             {A.Loc, "the memory is allocated here"});
        return true;
      }
    return false;
  };
  if (Leaks())
    return nullptr;
  CurLoc = llvm::SMLoc();
  const ConstValue *Value = ResultAlloc
                                ? toConstValue(Allocs[ResultAlloc].root(), T)
                                : toConstValue(Result, T);
  if (!Value || !Destroy)
    return Value;
  // A constant is destroyed while compiling, as C++ requires ("constant
  // destruction"); the program never destroys it.
  Failure.Destroying = true;
  Frame DFr;
  DFr.F = Destroy;
  DFr.Args = Args;
  Stack.push_back(&DFr);
  RValue Unused;
  Ok = execute(DFr, Unused);
  Stack.pop_back();
  if (!Ok || Leaks())
    return nullptr;
  return Value;
}

} // namespace

const ConstValue *kir::interpret(const Function &F, ASTContext &Ctx,
                                 InterpHost &Host, const InterpLimits &Limits,
                                 InterpFailure &Failure,
                                 const Function *Destroy) {
  return Interp(Ctx, Host, Limits, Failure).run(F, Destroy);
}
