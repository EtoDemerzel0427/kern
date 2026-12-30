#include "codegen/DebugInfo.h"

#include "ast/DebugName.h"
#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "ast/RecordLayout.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/TargetParser/Triple.h"

using namespace kern;
namespace dwarf = llvm::dwarf;
using llvm::DINode;
using llvm::DISubprogram;

/// "vector<int32_t>": the name of a class or function without what is around
/// it.
static std::string ownName(const Decl *D) {
  std::string Name = D->getName().str();
  if (D->getTemplate()) {
    Name += '<';
    for (size_t I = 0; I != D->getTemplateArgs().size(); ++I)
      Name += (I ? ", " : "") + toString(D->getTemplateArgs()[I]);
    Name += '>';
  }
  return Name;
}

//===----------------------------------------------------------------------===//
// The module
//===----------------------------------------------------------------------===//

DebugInfoWriter::DebugInfoWriter(llvm::Module &M, const llvm::SourceMgr &SM,
                                 const kir::Module &Mod, bool Optimized)
    : M(M), SM(SM), DIB(M), Own(Mod.Decl), Optimized(Optimized) {
  const llvm::Triple &TT = M.getTargetTriple();
  // What clang 23 writes for both platforms.
  M.addModuleFlag(llvm::Module::Max, "Dwarf Version", 5);
  M.addModuleFlag(llvm::Module::Warning, "Debug Info Version",
                  llvm::DEBUG_METADATA_VERSION);

  // A module is one compile unit, of several files. The unit is named
  // after the first of them with a function of the module's own.
  llvm::DIFile *Main = nullptr;
  for (const kir::Function *F : Mod.Functions)
    if (!Main && F->getDecl() && !F->getDecl()->isMadeByUsers() &&
        F->getDecl()->getNameLoc().isValid())
      Main = positionOf(F->getDecl()->getNameLoc()).File;
  for (const VarDecl *V : Mod.Variables)
    if (!Main && V->getNameLoc().isValid())
      Main = positionOf(V->getNameLoc()).File;
  if (!Main) {
    llvm::SmallString<128> Dir;
    llvm::sys::fs::current_path(Dir);
    Main = DIB.createFile(M.getName(), Dir);
  }
  Unit = DIB.createCompileUnit(
      llvm::DISourceLanguageName(dwarf::DW_LANG_C_plus_plus_20), Main,
      "kernc " KERN_VERSION, Optimized, /*Flags=*/"", /*RV=*/0,
      /*SplitName=*/"", llvm::DICompileUnit::FullDebug, /*DWOId=*/0,
      /*SplitDebugInlining=*/true, /*DebugInfoForProfiling=*/false,
      TT.isOSDarwin() ? llvm::DICompileUnit::DebugNameTableKind::Apple
                      : llvm::DICompileUnit::DebugNameTableKind::Default);
}

//===----------------------------------------------------------------------===//
// Places
//===----------------------------------------------------------------------===//

DebugInfoWriter::Position DebugInfoWriter::positionOf(llvm::SMLoc Loc) {
  if (!Loc.isValid())
    return {};
  unsigned Buffer = SM.FindBufferContainingLoc(Loc);
  if (!Buffer)
    return {};
  std::unique_ptr<File> &F = Files[Buffer];
  if (!F) {
    F = std::make_unique<File>();
    const llvm::MemoryBuffer *Text = SM.getMemoryBuffer(Buffer);
    F->Start = Text->getBufferStart();
    F->Lines.push_back(0);
    for (const char *C = F->Start; C != Text->getBufferEnd(); ++C)
      if (*C == '\n')
        F->Lines.push_back(C + 1 - F->Start);
    // The whole path: the program may be debugged from another directory
    // than it was compiled in.
    llvm::SmallString<128> Path(Text->getBufferIdentifier());
    llvm::sys::fs::make_absolute(Path);
    llvm::sys::path::remove_dots(Path, /*remove_dot_dot=*/true);
    F->DI = DIB.createFile(llvm::sys::path::filename(Path),
                           llvm::sys::path::parent_path(Path));
  }
  uint32_t At = Loc.getPointer() - F->Start;
  unsigned Line = llvm::upper_bound(F->Lines, At) - F->Lines.begin();
  return {F->DI, Line, At - F->Lines[Line - 1] + 1};
}

DebugInfoWriter::Position DebugInfoWriter::placeOf(const Decl *D) {
  return D->getModule() == Own ? positionOf(D->getNameLoc()) : Position();
}

llvm::DIScope *DebugInfoWriter::scopeOf(uint32_t S) {
  if (Scopes[S])
    return Scopes[S];
  const kir::DebugInfo::Scope &Info = Cur->getDebugInfo()->Scopes[S];
  llvm::DIScope *Parent = scopeOf(Info.Parent);
  Position P = positionOf(Info.Loc);
  return Scopes[S] = DIB.createLexicalBlock(
             Parent, P.File ? P.File : Parent->getFile(), P.Line, P.Column);
}

llvm::DILocation *DebugInfoWriter::locate(llvm::SMLoc Loc, uint32_t S) {
  llvm::DIScope *Scope = scopeOf(S);
  Position P = positionOf(Loc);
  if (!P.File) // code nobody wrote: no line, but in the function
    return llvm::DILocation::get(M.getContext(), 0, 0, Scope);
  if (P.File != Scope->getFile()) {
    llvm::DIScope *&There = Elsewhere[{Scope, P.File}];
    if (!There)
      There = DIB.createLexicalBlockFile(Scope, P.File);
    Scope = There;
  }
  return llvm::DILocation::get(M.getContext(), P.Line, P.Column, Scope);
}

llvm::DebugLoc DebugInfoWriter::locationOf(uint32_t Inst) {
  const kir::DebugInfo *Info = Cur->getDebugInfo();
  const kir::DebugInfo::Place &At = Info->Places[Inst];
  if (Inst < Info->BodyStart)
    return {};
  if (At.Loc.isValid())
    return locate(At.Loc, At.Scope);
  return locate(Info->Scopes[0].Loc, At.Scope);
}

//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

llvm::DISubroutineType *DebugInfoWriter::signatureOf(const FunctionDecl *F) {
  llvm::SmallVector<llvm::Metadata *, 8> Types;
  Types.push_back(typeOf(F->getReturnType()));
  if (F->isMethod()) {
    QualType This(F->getParent()->getType().getType(), F->isConst());
    Types.push_back(llvm::DIBuilder::createObjectPointerType(
        pointerTo(This), /*Implicit=*/true));
  }
  for (const ParamDecl *P : F->getParams())
    Types.push_back(typeOf(P->getType().withoutConst()));
  if (F->isVariadic())
    Types.push_back(DIB.createUnspecifiedParameter());
  DINode::DIFlags Flags = DINode::FlagZero;
  if (F->getRefQualifier() == FunctionDecl::RefQualifier::LValue)
    Flags |= DINode::FlagLValueReference;
  else if (F->getRefQualifier() == FunctionDecl::RefQualifier::RValue)
    Flags |= DINode::FlagRValueReference;
  return DIB.createSubroutineType(DIB.getOrCreateTypeArray(Types), Flags);
}

/// The name of a function without what is around it.
static std::string calledName(const FunctionDecl *F) {
  if (F->isConstructor())
    return F->getParent()->getName().str();
  if (F->isDestructor())
    return "~" + F->getParent()->getName().str();
  return ownName(F);
}

DISubprogram *DebugInfoWriter::declarationOf(const FunctionDecl *F,
                                             llvm::DIScope *Class) {
  F = F->getCanonical();
  llvm::TrackingMDRef &Known = Declarations[F];
  if (Known)
    return llvm::cast<DISubprogram>(Known.get());
  Position At = placeOf(F);
  DINode::DIFlags Flags = DINode::FlagPrototyped;
  if (F->isStatic() || F->isExplicitObject())
    Flags |= DINode::FlagStaticMember;
  if (F->isNoreturn())
    Flags |= DINode::FlagNoReturn;
  if (F->isSynthesized())
    Flags |= DINode::FlagArtificial;
  DISubprogram::DISPFlags SPFlags =
      Optimized ? DISubprogram::SPFlagOptimized : DISubprogram::SPFlagZero;
  // A virtual destructor is not where a C++ compiler would have it: see
  // makeRecord.
  unsigned Slot = 0;
  if (F->isVirtual() && !F->isDestructor()) {
    SPFlags |= F->isPure() ? DISubprogram::SPFlagPureVirtual
                           : DISubprogram::SPFlagVirtual;
    Slot = F->getVTableIndex();
  }
  DISubprogram *Made =
      DIB.createMethod(Class, calledName(F), getDebugName(F), At.File, At.Line,
                       signatureOf(F), Slot, 0, nullptr, Flags, SPFlags);
  Declarations[F].reset(Made);
  return Made;
}

void DebugInfoWriter::startFunction(const kir::Function &F,
                                    llvm::Function *Fn) {
  Cur = &F;
  CurFn = Fn;
  Elsewhere.clear();
  Scopes.assign(F.getDebugInfo()->Scopes.size(), nullptr);

  Position At = positionOf(F.getDebugInfo()->Scopes[0].Loc);
  if (!At.File)
    At.File = Unit->getFile();
  DISubprogram::DISPFlags SPFlags = DISubprogram::SPFlagDefinition;
  if (Fn->hasLocalLinkage())
    SPFlags |= DISubprogram::SPFlagLocalToUnit;
  if (Optimized)
    SPFlags |= DISubprogram::SPFlagOptimized;
  DINode::DIFlags Flags = DINode::FlagPrototyped;
  // Lets the debugger show frames that a tail call replaced.
  DINode::DIFlags Defined =
      Optimized ? DINode::FlagAllCallsDescribed : DINode::FlagZero;

  if (const StaticLocalRef *S = F.getExitOf()) {
    // Nobody wrote it: what destroys S when the program exits.
    Program = DIB.createFunction(
        contextOf(nullptr, S->Var->getModule()),
        (S->Var->getName() + " (destroyed at exit)").str(), "", At.File,
        At.Line, DIB.createSubroutineType(DIB.getOrCreateTypeArray({nullptr})),
        At.Line, Flags | Defined | DINode::FlagArtificial, SPFlags);
    Fn->setSubprogram(Program);
    Scopes[0] = Program;
    return;
  }

  const FunctionDecl *D = F.getDecl();
  const RecordDecl *Class = D->isFriend() ? nullptr : D->getParent();
  // What the code works with is known in full.
  if (Class)
    describe(Class->getType());
  describe(D->getReturnType());
  for (size_t I = 0; I != F.getNumTypes(); ++I)
    describe(F.getType(I));
  if (D->isNoreturn())
    Flags |= DINode::FlagNoReturn;
  if (D->isSynthesized())
    Flags |= DINode::FlagArtificial;
  llvm::DISubroutineType *Type = signatureOf(D);
  llvm::DIScope *Context = contextOf(Class, D->getModule());
  // The definition of a member refers to its declaration in the class.
  DISubprogram *Declared = Class ? declarationOf(D, Context) : nullptr;
  std::string Name = calledName(D);
  std::string Linkage = getDebugName(D);
  unsigned ScopeLine =
      D->getBody() ? positionOf(D->getBody()->getLoc()).Line : At.Line;
  Program = DIB.createFunction(Context, Name, Linkage, At.File, At.Line, Type,
                               ScopeLine ? ScopeLine : At.Line, Flags | Defined,
                               SPFlags, nullptr, Declared);
  Fn->setSubprogram(Program);
  Scopes[0] = Program;
}

//===----------------------------------------------------------------------===//
// Variables
//===----------------------------------------------------------------------===//

void DebugInfoWriter::declare(const kir::DebugInfo::Variable &V,
                              llvm::Value *Addr, llvm::IRBuilder<> &B) {
  llvm::DIScope *Scope = scopeOf(V.Scope);
  Position P = positionOf(V.Loc);
  llvm::DILocation *At =
      V.IsThis ? llvm::DILocation::get(M.getContext(), 0, 0, Scope)
               : locate(V.Loc, V.Scope);
  if (!V.IsThis)
    describe(V.Ty);
  llvm::DIType *Type = V.IsThis ? pointerTo(V.Ty) : typeOf(V.Ty);
  if (!P.File)
    P.File = Scope->getFile();
  DINode::DIFlags Flags =
      V.IsThis ? DINode::FlagArtificial | DINode::FlagObjectPointer
               : DINode::FlagZero;
  llvm::DILocalVariable *Var =
      V.Param ? DIB.createParameterVariable(Scope, V.Name, V.Param, P.File,
                                            P.Line, Type, !Optimized, Flags)
              : DIB.createAutoVariable(Scope, V.Name, P.File, P.Line, Type,
                                       !Optimized);

  // What is known is an address: 'this' and a reference are that address,
  // any other variable is the object there.
  bool IsAddress = V.IsThis || V.Ty->isReference();
  llvm::BasicBlock *Here = B.GetInsertBlock();
  llvm::InsertPosition Pos(B.GetInsertPoint());
  if (B.GetInsertPoint() == Here->end())
    Pos = llvm::InsertPosition(Here);
  llvm::SmallVector<uint64_t, 3> Ops;
  if (!IsAddress) {
    // On the stack, perhaps inside another object there ("auto [a, b]").
    llvm::APInt Offset(64, 0);
    llvm::Value *Base = Addr->stripAndAccumulateConstantOffsets(
        M.getDataLayout(), Offset, /*AllowNonInbounds=*/true);
    if (llvm::isa<llvm::AllocaInst>(Base)) {
      if (Offset != 0)
        Ops = {dwarf::DW_OP_plus_uconst, Offset.getZExtValue()};
      DIB.insertDeclare(Base, Var, DIB.createExpression(Ops), At, Pos);
      return;
    }
    if (Optimized && llvm::isa<llvm::Argument>(Addr)) {
      DIB.insertDeclare(Addr, Var, DIB.createExpression(), At, Pos);
      return;
    }
    Ops.push_back(dwarf::DW_OP_deref);
  }
  if (Optimized) {
    DIB.insertDbgValueIntrinsic(Addr, Var, DIB.createExpression(Ops), At, Pos);
    return;
  }
  // The address is only in a register, for as long as the code needs it.
  // Unoptimized code keeps it in memory, as clang's does, so that the
  // variable can be looked at to the end of its scope.
  llvm::IRBuilder<> Entry(&CurFn->getEntryBlock(),
                          CurFn->getEntryBlock().begin());
  llvm::AllocaInst *Kept =
      Entry.CreateAlloca(Entry.getPtrTy(), nullptr, V.Name + ".addr");
  llvm::DebugLoc Saved = B.getCurrentDebugLocation();
  if (V.Param)
    B.SetCurrentDebugLocation({});
  B.CreateStore(Addr, Kept);
  B.SetCurrentDebugLocation(Saved);
  Pos = B.GetInsertPoint() == Here->end()
            ? llvm::InsertPosition(Here)
            : llvm::InsertPosition(B.GetInsertPoint());
  DIB.insertDeclare(Kept, Var, DIB.createExpression(Ops), At, Pos);
}

void DebugInfoWriter::declareStatic(const kir::DebugInfo::Variable &V,
                                    llvm::GlobalVariable *G) {
  Position P = positionOf(V.Loc);
  const StaticLocalRef &S = Cur->getStatic(V.Static);
  // A reference to a temporary: the storage is the temporary.
  QualType T = V.Ty->isReference() && S.Object ? S.Object : V.Ty;
  G->addDebugInfo(DIB.createGlobalVariableExpression(
      scopeOf(V.Scope), V.Name, G->getName(), P.File, P.Line, typeOf(T),
      G->hasLocalLinkage()));
}

void DebugInfoWriter::declareGlobal(const VarDecl *V, llvm::GlobalVariable *G) {
  if (!V->getType() || !Globals.try_emplace(V, true).second)
    return;
  llvm::DIExpression *Value = nullptr;
  if (!G) {
    const ConstValue *C = V->getValue();
    QualType T = getRepresentation(V->getType());
    if (!C || V->getType()->isReference() || V->getType()->isPointer())
      return;
    if (C->TheKind == ConstValue::Int || C->TheKind == ConstValue::Zero) {
      if (!T->isInteger() && !T->isBool() && !T->isChar())
        return;
      uint64_t Bits = C->TheKind == ConstValue::Int ? C->Int64 : 0;
      if (T->isSignedInteger())
        Bits = llvm::SignExtend64(Bits, T->getIntegerWidth());
      Value = DIB.createConstantValueExpression(Bits);
    } else if (C->TheKind == ConstValue::Float) {
      bool IsFloat = T->isBuiltin(BuiltinTypeKind::Float);
      Value = DIB.createConstantValueExpression(
          parseFloatDigits(IsFloat ? llvm::APFloat::IEEEsingle()
                                   : llvm::APFloat::IEEEdouble(),
                           C->Digits)
              .bitcastToAPInt()
              .getZExtValue());
    } else {
      return;
    }
  }
  Position P = placeOf(V);
  llvm::DIScope *Context = contextOf(V->getParentClass(), V->getModule());
  describe(V->getType());
  llvm::DIType *Type = typeOf(V->getType());
  llvm::MDNode *Declared = nullptr;
  if (V->getParentClass())
    Declared = DIB.createStaticMemberType(Context, V->getName(), P.File, P.Line,
                                          Type, DINode::FlagZero, nullptr,
                                          dwarf::DW_TAG_member);
  llvm::DIGlobalVariableExpression *E = DIB.createGlobalVariableExpression(
      Context, V->getName(), "", P.File, P.Line, Type,
      /*IsLocalToUnit=*/!G, /*isDefined=*/true, Value, Declared);
  if (G)
    G->addDebugInfo(E);
}

//===----------------------------------------------------------------------===//
// Types
//===----------------------------------------------------------------------===//

llvm::DIScope *DebugInfoWriter::contextOf(const RecordDecl *Parent,
                                          const ModuleDecl *Mod) {
  if (Parent)
    return llvm::cast<llvm::DIScope>(typeOf(Parent->getType()));
  if (!Mod || Mod->isRoot())
    return nullptr;
  llvm::DIScope *&Scope = Namespaces[Mod];
  if (!Scope)
    for (llvm::StringRef Rest = Mod->getNamespace(); !Rest.empty();) {
      auto [Part, Tail] = Rest.split("::");
      bool IsStd = !Scope && Part == "std";
      Scope = DIB.createNameSpace(Scope, Part, /*ExportSymbols=*/false);
      // lldb takes a std::vector for that of libstdc++ and shows it as
      // that one is laid out, which is nonsense. As libc++ does, the
      // library says it is another one with an inline namespace, which
      // needs no writing out: std::kern::vector.
      if (IsStd)
        Scope = DIB.createNameSpace(Scope, "kern", /*ExportSymbols=*/true);
      Rest = Tail;
    }
  return Scope;
}

/// A specialization, or a class in one or in a function.
static bool isFromTemplate(const RecordDecl *R) {
  for (; R; R = R->getParentClass())
    if (R->getTemplate() || R->getClosure() || R->getLocal())
      return true;
  return false;
}

llvm::DIType *DebugInfoWriter::pointerTo(QualType T) {
  return DIB.createPointerType(typeOf(T), 64);
}

llvm::DIType *DebugInfoWriter::typeOf(QualType T) {
  if (!T || (T->isVoid() && !T.isConst()))
    return nullptr;
  std::pair<const Type *, unsigned> Key(T.getType(), T.isConst());
  if (auto It = Types.find(Key); It != Types.end())
    return llvm::cast<llvm::DIType>(It->second.get());
  // makeRecord notes the class itself, before its members lead back to it.
  llvm::DIType *Made = T.isConst()
                           ? DIB.createQualifiedType(dwarf::DW_TAG_const_type,
                                                     typeOf(T.withoutConst()))
                           : makeType(T);
  Types[Key].reset(Made);
  if (T->isRecord() && !T.isConst() && !isFromTemplate(T->getRecordDecl()))
    describe(T);
  return llvm::cast<llvm::DIType>(Types[Key].get());
}

llvm::DIType *DebugInfoWriter::makeType(QualType T) {
  if (T->isRecord())
    return makeRecord(T->getRecordDecl());
  if (T->isEnum())
    return makeEnum(T->getEnumDecl());
  if (T->isPointer())
    return pointerTo(T->getPointee());
  if (T->isReference())
    return DIB.createReferenceType(T->isRValueReference()
                                       ? dwarf::DW_TAG_rvalue_reference_type
                                       : dwarf::DW_TAG_reference_type,
                                   typeOf(T->getReferent()), 64);
  if (T->isArray()) {
    llvm::Metadata *Count =
        DIB.getOrCreateSubrange(0, int64_t(T->getArraySize()));
    TypeLayout L = hasLayout(T->getElementType()) ? getLayout(T) : TypeLayout();
    return DIB.createArrayType(L.Size * 8, 0, typeOf(T->getElementType()),
                               DIB.getOrCreateArray(Count));
  }
  if (const auto *F = llvm::dyn_cast<FunctionType>(T.getType())) {
    llvm::SmallVector<llvm::Metadata *, 8> Types{typeOf(F->getReturnType())};
    for (QualType P : F->getParams())
      Types.push_back(typeOf(P));
    if (F->isVariadic())
      Types.push_back(DIB.createUnspecifiedParameter());
    return DIB.createSubroutineType(DIB.getOrCreateTypeArray(Types));
  }

  auto Basic = [&](const char *Name, unsigned Bits, unsigned Encoding) {
    return DIB.createBasicType(Name, Bits, Encoding);
  };
  // int64_t is a 'long long' in Apple's headers, a 'long' in glibc's.
  bool LongLong = M.getTargetTriple().isOSDarwin();
  llvm::DIType *Of = nullptr;
  switch (llvm::cast<BuiltinType>(T.getType())->getBuiltinKind()) {
  case BuiltinTypeKind::Void:
  case BuiltinTypeKind::Auto:
    return nullptr;
  case BuiltinTypeKind::NullPtr:
    return DIB.createNullPtrType();
  case BuiltinTypeKind::Bool:
    return Basic("bool", 8, dwarf::DW_ATE_boolean);
  case BuiltinTypeKind::Char:
    return Basic("char", 8, dwarf::DW_ATE_unsigned_char);
  case BuiltinTypeKind::Float:
    return Basic("float", 32, dwarf::DW_ATE_float);
  case BuiltinTypeKind::Double:
    return Basic("double", 64, dwarf::DW_ATE_float);
  case BuiltinTypeKind::Int8:
    Of = Basic("signed char", 8, dwarf::DW_ATE_signed_char);
    break;
  case BuiltinTypeKind::Int16:
    Of = Basic("short", 16, dwarf::DW_ATE_signed);
    break;
  case BuiltinTypeKind::Int32:
    Of = Basic("int", 32, dwarf::DW_ATE_signed);
    break;
  case BuiltinTypeKind::Int64:
    Of = Basic(LongLong ? "long long" : "long", 64, dwarf::DW_ATE_signed);
    break;
  case BuiltinTypeKind::UInt8:
    Of = Basic("unsigned char", 8, dwarf::DW_ATE_unsigned_char);
    break;
  case BuiltinTypeKind::UInt16:
    Of = Basic("unsigned short", 16, dwarf::DW_ATE_unsigned);
    break;
  case BuiltinTypeKind::UInt32:
    Of = Basic("unsigned int", 32, dwarf::DW_ATE_unsigned);
    break;
  case BuiltinTypeKind::UInt64:
    Of = Basic(LongLong ? "unsigned long long" : "unsigned long", 64,
               dwarf::DW_ATE_unsigned);
    break;
  case BuiltinTypeKind::Size:
    Of = Basic("unsigned long", 64, dwarf::DW_ATE_unsigned);
    break;
  case BuiltinTypeKind::PtrDiff:
    Of = Basic("long", 64, dwarf::DW_ATE_signed);
    break;
  }
  return DIB.createTypedef(Of, toString(T), nullptr, 0, nullptr);
}

llvm::DIType *DebugInfoWriter::makeEnum(const EnumDecl *E) {
  QualType Under = E->getUnderlyingType();
  unsigned Bits = Under->getIntegerWidth();
  bool Unsigned = !Under->isSignedInteger();
  llvm::SmallVector<llvm::Metadata *, 16> Names;
  for (const EnumeratorDecl *N : E->getEnumerators())
    Names.push_back(DIB.createEnumerator(
        N->getName(), llvm::APSInt(llvm::APInt(Bits, N->getValue(),
                                               /*isSigned=*/false,
                                               /*implicitTrunc=*/true),
                                   Unsigned)));
  Position P = placeOf(E);
  return DIB.createEnumerationType(
      contextOf(E->getParentClass(), E->getModule()), E->getName(), P.File,
      P.Line, Bits, 0, DIB.getOrCreateArray(Names), typeOf(Under),
      /*RunTimeLang=*/0, getTypeSymbol(E->getType()), /*IsScoped=*/true);
}

static std::string nameOf(const RecordDecl *R) {
  return R->getClosure() ? "(lambda)" : ownName(R);
}

llvm::DIType *DebugInfoWriter::makeRecord(const RecordDecl *R) {
  Position P = placeOf(R);
  llvm::DIScope *Context = contextOf(R->getParentClass(), R->getNamingModule());
  // A class around it that has it as a member made it meanwhile.
  if (auto It = Types.find({R->getType().getType(), 0u}); It != Types.end())
    return llvm::cast<llvm::DIType>(It->second.get());
  // Its members can lead back to it, and whether they are to be known may
  // not have turned out yet.
  llvm::DICompositeType *Class = DIB.createReplaceableCompositeType(
      dwarf::DW_TAG_structure_type, nameOf(R), Context, P.File, P.Line, 0, 0, 0,
      DINode::FlagZero, getClassSymbol(R));
  NotDescribed.insert({R, Class});
  return Class;
}

void DebugInfoWriter::describe(QualType Of) {
  while (Of && Of->isArray())
    Of = Of->getElementType();
  if (!Of || !Of->isRecord())
    return;
  const RecordDecl *R = Of->getRecordDecl();
  typeOf(R->getType());
  auto Known = NotDescribed.find(R);
  // Not made: an error was found in it, or it is only named after all.
  QualType T = R->getType();
  if (Known == NotDescribed.end() || !R->isMade() || !R->isLayoutFinal() ||
      !hasLayout(T))
    return;
  llvm::DICompositeType *Class = Known->second;
  NotDescribed.erase(Known);

  Position P = placeOf(R);
  std::string Name = nameOf(R);
  std::string Symbol = getClassSymbol(R);
  TypeLayout L = getLayout(T);
  bool IsUnion = R->isUnion();
  unsigned Tag = IsUnion ? dwarf::DW_TAG_union_type
                 : R->getTagKind() == TagKind::Class
                     ? dwarf::DW_TAG_class_type
                     : dwarf::DW_TAG_structure_type;
  llvm::SmallVector<llvm::Metadata *, 16> Members;
  const RecordLayout *Layout = IsUnion ? nullptr : &getRecordLayout(R);
  if (Layout && Layout->HasVPtr) {
    // By this name debuggers know the pointer to the table.
    llvm::DIType *Table = DIB.createPointerType(
        DIB.createPointerType(
            DIB.createSubroutineType(DIB.getOrCreateTypeArray({nullptr})), 64,
            0, std::nullopt, "__vtbl_ptr_type"),
        64);
    Members.push_back(
        DIB.createMemberType(Class, ("_vptr$" + R->getName()).str(), P.File, 0,
                             64, 0, 0, DINode::FlagArtificial, Table));
  }
  llvm::SmallVector<const RecordDecl *, 4> VirtualOrder;
  if (R->hasVirtualBases())
    R->getVBaseTableOrder(VirtualOrder);
  for (const FieldDecl *F : R->getFields()) {
    describe(F->getType());
    llvm::DIType *Of = typeOf(F->getType());
    uint64_t Offset = Layout ? Layout->FieldOffsets[F->getIndex()] * 8 : 0;
    DINode::DIFlags Access =
        F->getAccess() == AccessSpecifier::Private     ? DINode::FlagPrivate
        : F->getAccess() == AccessSpecifier::Protected ? DINode::FlagProtected
                                                       : DINode::FlagPublic;
    if (F->isVirtualBase()) {
      // Where the table says it is: so many bytes before the address the
      // object holds (CodeGen::getTable).
      unsigned K = llvm::find(VirtualOrder, RecordDecl::classOf(F)) -
                   VirtualOrder.begin();
      Members.push_back(DIB.createInheritance(
          Class, Of, -8 * RecordDecl::getVBaseTableIndex(K), 0,
          Access | DINode::FlagVirtual));
      continue;
    }
    if (F->isBase()) {
      Members.push_back(DIB.createInheritance(Class, Of, Offset, 0, Access));
      continue;
    }
    Position At = P.File ? positionOf(F->getNameLoc()) : Position();
    uint64_t Size =
        F->getType()->isReference() ? 8 : getLayout(F->getType()).Size;
    // The members a pack makes all have its name, which would make them one
    // for LLVM: "alts_0", "alts_1".
    std::string Name = F->getName().str();
    if (F->getPackIndex() >= 0)
      Name += "_" + std::to_string(F->getPackIndex());
    Members.push_back(DIB.createMemberType(Class, Name, At.File, At.Line,
                                           Size * 8, 0, Offset, Access, Of));
  }

  // A debugger calls a virtual function through the table, and finds its
  // place by the order of the declarations. Ours is that of the Itanium C++
  // ABI but for the destructor: it is always first, and has one place, not
  // two. So for a debugger another function is there. (Not an artificial
  // one: lldb leaves those out.)
  if (R->isPolymorphic() &&
      !(R->getPrimaryBase() && R->getPrimaryBase()->isPolymorphic()))
    Members.push_back(DIB.createMethod(
        Class, "_destroy", "", P.File, 0,
        DIB.createSubroutineType(DIB.getOrCreateTypeArray(
            {nullptr, llvm::DIBuilder::createObjectPointerType(
                          pointerTo(T), /*Implicit=*/true)})),
        0, 0, nullptr, DINode::FlagPrototyped, DISubprogram::SPFlagVirtual));
  // Of the other functions, those of a class made from a template are
  // generated where they are used, and the module that does says so. The
  // rest are all in the module of the class, for a debugger to call.
  // (Not "auto f()" of another module: what it returns may only be known if
  // that was compiled this time.)
  bool All = !isFromTemplate(R);
  for (const FunctionDecl *F : R->getMethods())
    if ((F->isVirtual() && !F->isDestructor()) ||
        (All && !F->isSynthesized() && !F->isDeleted() && !F->isImmediate() &&
         F->getReturnType() &&
         (!F->isReturnDeduced() || R->getModule() == Own)))
      Members.push_back(declarationOf(F, Class));

  llvm::DINodeArray Elements = DIB.getOrCreateArray(Members);
  llvm::DIScope *Context = contextOf(R->getParentClass(), R->getNamingModule());
  llvm::DICompositeType *Whole =
      IsUnion ? DIB.createUnionType(Context, Name, P.File, P.Line, L.Size * 8,
                                    L.Align * 8, DINode::FlagZero, Elements, 0,
                                    Symbol)
      : Tag == dwarf::DW_TAG_class_type
          ? DIB.createClassType(Context, Name, P.File, P.Line, L.Size * 8,
                                L.Align * 8, 0, DINode::FlagZero, nullptr,
                                Elements, 0, nullptr, nullptr, Symbol)
          : DIB.createStructType(Context, Name, P.File, P.Line, L.Size * 8,
                                 L.Align * 8, DINode::FlagZero, nullptr,
                                 Elements, 0, nullptr, Symbol);
  DIB.replaceTemporary(llvm::TempDICompositeType(Class), Whole);
}

void DebugInfoWriter::finish() {
  // The other classes are only named here. Another module knows more.
  while (!NotDescribed.empty()) {
    auto [R, Class] = NotDescribed.back();
    NotDescribed.pop_back();
    Position P = placeOf(R);
    llvm::DIScope *Context =
        contextOf(R->getParentClass(), R->getNamingModule());
    DIB.replaceTemporary(
        llvm::TempDICompositeType(Class),
        DIB.createForwardDecl(dwarf::DW_TAG_structure_type, nameOf(R), Context,
                              P.File, P.Line, 0, 0, 0, getClassSymbol(R)));
  }
  DIB.finalize();
}
