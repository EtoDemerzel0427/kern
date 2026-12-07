#include "sema/Sema.h"

#include "ast/ASTContext.h"
#include "basic/Diagnostic.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/Casting.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

class Sema::InstantiationScope {
public:
  /// Instance is what the template arguments belong to. What the code
  /// looks up is written down for Code: the same, or a member function
  /// of the class Instance whose body is being checked.
  InstantiationScope(Sema &S, const Decl *Instance, const Decl *Code = nullptr)
      : S(S), Scopes(std::move(S.Scopes)), Module(S.CurModule),
        File(S.CurFile), Function(S.CurFunction), LoopDepth(S.LoopDepth),
        Body(S.Body), Uses(S.CurUses), InInstantiation(S.InInstantiation),
        Depth(S.InstantiationDepth) {
    S.InInstantiation = true;
    S.InstantiationDepth = S.InstantiationDepths.lookup(Instance);
    const TemplateDecl *T = Instance->getTemplate();
    if (S.Deps)
      S.CurUses = &S.Deps->of(Code ? Code : Instance);
    S.CurModule = const_cast<ModuleDecl *>(T->getModule());
    S.CurFile = T->getFile();
    S.CurFunction = nullptr;
    S.LoopDepth = 0;

    // Scope 0 is namespace scope, which lives in the module. Scope 1 holds
    // what the template parameters stand for. Local scopes come on top.
    S.Scopes.clear();
    S.Scopes.resize(2);
    auto Bind = [&](llvm::StringRef Name, QualType Ty) {
      S.Scopes[1][Name] = S.Ctx.create<TypeAliasDecl>(Name, T->getNameLoc(), Ty);
    };
    for (size_t I = 0; I != T->getParams().size(); ++I) {
      llvm::StringRef Name = T->getParams()[I].Name;
      const TemplateArg &Arg = Instance->getTemplateArgs()[I];
      if (Arg.IsValue)
        S.Scopes[1][Name] = S.Ctx.create<ConstantDecl>(Name, T->getNameLoc(),
                                                       Arg.Ty, Arg.Value);
      else
        Bind(Name, Arg.Ty);
    }
    // Inside "template<typename T> class vector", "vector" on its own is
    // the class being instantiated.
    if (const auto *R = dyn_cast<RecordDecl>(Instance))
      Bind(T->getName(), R->getType());
  }
  ~InstantiationScope() {
    S.Scopes = std::move(Scopes);
    S.CurModule = Module;
    S.CurFile = File;
    S.CurFunction = Function;
    S.LoopDepth = LoopDepth;
    S.Body = Body;
    S.CurUses = Uses;
    S.InInstantiation = InInstantiation;
    S.InstantiationDepth = Depth;
  }

private:
  Sema &S;
  std::vector<llvm::StringMap<Decl *>> Scopes;
  ModuleDecl *Module;
  TranslationUnit *File;
  FunctionDecl *Function;
  unsigned LoopDepth;
  BodyInfo *Body;
  UseSet *Uses;
  bool InInstantiation;
  unsigned Depth;
};

bool Sema::enterInstantiation(const TemplateDecl *T, const Decl *D,
                              llvm::SMLoc Loc) {
  if (InstantiationDepth >= MaxInstantiationDepth) {
    error(Loc, "instantiating '" + T->getName() + "' here is more than " +
                   llvm::Twine(MaxInstantiationDepth) +
                   " instantiations deep; a template probably leads to "
                   "itself with new arguments each time");
    return false;
  }
  InstantiationDepths[D] = InstantiationDepth + 1;
  return true;
}

bool Sema::resolveTemplateArgs(const TemplateDecl *T,
                               llvm::ArrayRef<TypeRepr *> Written,
                               llvm::SMRange Range,
                               llvm::SmallVectorImpl<TemplateArg> &Args) {
  size_t NumParams = T->getParams().size();
  if (Written.size() > NumParams ||
      (T->isClassTemplate() && Written.size() != NumParams)) {
    error(Range.Start,
          "'" + T->getName() + "' takes " + llvm::Twine(NumParams) +
              " template argument" + (NumParams == 1 ? "" : "s") + ", but " +
              llvm::Twine(Written.size()) +
              (Written.size() == 1 ? " was" : " were") + " given",
          Range);
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return false;
  }
  bool Valid = true;
  for (size_t I = 0; I != Written.size(); ++I) {
    const TypeRepr *Repr = Written[I];
    const TemplateParam &Param = T->getParams()[I];
    const auto *Value = dyn_cast<ValueTypeRepr>(Repr);
    if (Param.ValueType || Value) {
      // One of them is a value: then both have to be.
      TemplateArg Arg;
      QualType ParamTy =
          Param.ValueType ? Ctx.getBuiltinType(*Param.ValueType) : QualType();
      if (!Value || !Param.ValueType)
        error(Repr->getRange().Start,
              "template parameter '" + Param.Name + "' of '" + T->getName() +
                  "' is a " +
                  (Value ? llvm::Twine("type, but a value was given")
                         : "value of type '" + toString(ParamTy) +
                               "', but a type was given"),
              Repr->getRange());
      else if (std::optional<uint64_t> V =
                   checkValueArg(Value->getValue(), ParamTy))
        Arg = TemplateArg::value(ParamTy, *V);
      Valid &= !Arg.isNull();
      Args.push_back(Arg);
      continue;
    }
    QualType Arg = resolveType(Repr);
    // A container of T creates objects of type T and pointers to them,
    // which neither void nor a reference allows.
    if (Arg && (Arg->isVoid() || Arg->isReference())) {
      error(Repr->getRange().Start,
            "'" + toString(Arg) + "' cannot be a template argument",
            Repr->getRange());
      Arg = {};
    }
    Valid &= !Arg.isNull();
    Args.push_back(Arg);
  }
  return Valid;
}

void Sema::noteInstantiation(const Decl *D, unsigned ErrorsBefore) {
  llvm::SMLoc Loc = Ctx.getInstantiationLoc(D);
  if (Diags.getNumErrors() == ErrorsBefore || !Loc.isValid())
    return;
  std::string Name;
  if (const auto *R = dyn_cast<RecordDecl>(D)) {
    Name = R->getQualifiedName();
  } else {
    Name = D->getName().str() + "<";
    for (size_t I = 0; I != D->getTemplateArgs().size(); ++I)
      Name += (I ? ", " : "") + toString(D->getTemplateArgs()[I]);
    Name += ">";
  }
  note(Loc, "in the instantiation of '" + Name + "' requested here");
}

std::optional<uint64_t> Sema::checkValueArg(Expr *E, QualType ParamTy) {
  // Written in the body being checked, the expression is part of it and
  // can name its constexpr variables. Anywhere else - the type of a
  // parameter, of a member - it has a record of its own.
  BodyInfo Own;
  BodyInfo *Outer = Body;
  if (!Body || !Body->contains(E))
    Body = &Own;
  std::optional<uint64_t> Result;
  if (checkExpr(E, ParamTy))
    if (Expr *Converted = convertTo(E, ParamTy, ConversionSite::Argument))
      if (std::optional<llvm::APSInt> V =
              evaluateConstant(Converted, "a template argument"))
        Result = V->getZExtValue();
  Body = Outer;
  return Result;
}

QualType Sema::instantiateClass(const TemplateDecl *T,
                                llvm::ArrayRef<TemplateArg> Args,
                                llvm::SMLoc Loc) {
  RecordDecl *R = nullptr;
  auto Find = [&] {
    for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T))
      if (llvm::ArrayRef<TemplateArg>(I.Args) == Args)
        R = cast<RecordDecl>(I.D);
  };
  Find();
  if (!R && !PendingSpecializations.empty()) {
    declarePendingSpecializations(T->getName());
    Find();
  }

  if (!R && !cast<RecordDecl>(T->getPattern())->isDefined()) {
    std::string Name = T->getName().str() + "<";
    for (size_t I = 0; I != Args.size(); ++I)
      Name += (I ? ", " : "") + toString(Args[I]);
    error(Loc, "'" + Name + ">' cannot be used: '" + T->getName() +
                   "' is declared without a definition, and there is no "
                   "specialization for these arguments");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return {};
  }
  // Whoever uses a specialization depends on the module it is written in.
  if (R && R->isSpecialization())
    noteName(R->getModule(), R->getSpecOwner());
  if (!R) {
    R = cast<RecordDecl>(cloneSignature(T->getPattern(), Ctx));
    R->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
    R->setModule(T->getModule());
    R->setExported(T->isExported());
    R->setType(Ctx.createRecordType(R));
    if (!enterInstantiation(T, R, Loc))
      return {};
    // Entered before its members are looked at: they may name the class
    // itself, as in "vector<T>* next".
    Ctx.addInstantiation(T, Args, R, Loc);
    {
      InstantiationScope Scope(*this, R);
      checkRecordFields(R);
    }
    if (MembersDeclared)
      declareInstantiatedMembers(R);
    else
      AwaitingMembers.push_back(R);
  }
  noteInstance(R);
  return R->getType();
}

void Sema::declarePendingSpecializations(llvm::StringRef Name) {
  std::vector<std::pair<RecordDecl *, TranslationUnit *>> Now;
  llvm::erase_if(PendingSpecializations, [&](const auto &P) {
    if (P.first->getName() != Name)
      return false;
    Now.push_back(P);
    return true;
  });
  if (Now.empty())
    return;
  // The class may be asked for in the middle of an instantiation; the
  // specializations are declared the way they are at the top of their
  // module.
  const ModuleDecl *Mod = Now.front().first->getModule();
  llvm::SaveAndRestore SavedScopes(Scopes);
  llvm::SaveAndRestore SavedModule(CurModule, const_cast<ModuleDecl *>(Mod));
  llvm::SaveAndRestore SavedFile(CurFile);
  llvm::SaveAndRestore<FunctionDecl *> SavedFunction(CurFunction, nullptr);
  llvm::SaveAndRestore<const RecordDecl *> SavedRecord(CurRecord, nullptr);
  llvm::SaveAndRestore<BodyInfo *> SavedBody(Body, nullptr);
  llvm::SaveAndRestore SavedLoops(LoopDepth, 0u);
  llvm::SaveAndRestore SavedIn(InInstantiation, false);
  llvm::SaveAndRestore SavedDepth(InstantiationDepth, 0u);
  llvm::SaveAndRestore<UseSet *> SavedUses(CurUses,
                                           Deps ? &Deps->of(Mod) : nullptr);
  Scopes.clear();
  Scopes.resize(1);
  for (auto [R, File] : Now) {
    CurFile = File;
    declareSpecialization(R);
  }
}

/// The name of a class or class template of module M that T is made of:
/// T itself, what it points to, or one of its template arguments, at any
/// depth. Empty if there is none.
static llvm::StringRef findClassOf(QualType T, const ModuleDecl *M) {
  while (!T.isNull() && (T->isPointer() || T->isReference()))
    T = T->getPointee();
  if (T.isNull() || !T->isRecord())
    return {};
  const RecordDecl *Class = T->getRecordDecl();
  const TemplateDecl *Template = Class->getTemplate();
  if ((Template ? Template->getModule() : Class->getModule()) == M)
    return Template ? Template->getName() : Class->getName();
  for (const TemplateArg &Arg : Class->getTemplateArgs())
    if (!Arg.IsValue)
      if (llvm::StringRef Name = findClassOf(Arg.Ty, M); !Name.empty())
        return Name;
  return {};
}

void Sema::declareSpecialization(RecordDecl *R) {
  llvm::SMRange NameRange(R->getNameLoc(), R->getNameLoc());
  const ModuleDecl *Mod = CurModule;
  if (!R->getSpecQualifier().empty()) {
    if (!findModule(R->getSpecQualifier(), NameRange, Mod))
      return;
    noteName(Mod, R->getName());
  }
  Decl *D = Mod->Names.lookup(R->getName());
  auto *T = llvm::dyn_cast_if_present<TemplateDecl>(D);
  if (!T || !T->isClassTemplate()) {
    error(R->getNameLoc(), "'" + R->getName() +
                               "' is not a class template, so there is "
                               "nothing to specialize");
    return;
  }
  if (Mod != CurModule && !T->isExported()) {
    error(R->getNameLoc(),
          "'" + R->getName() + "' is not exported from module '" +
              Mod->getName() + "'; only declarations marked 'export' can be "
              "used from another module");
    note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
    return;
  }
  llvm::SmallVector<TemplateArg, 2> Args;
  if (!resolveTemplateArgs(T, R->getSpecArgs(), NameRange, Args))
    return;
  std::string Name = T->getName().str() + "<";
  for (size_t I = 0; I != Args.size(); ++I)
    Name += (I ? ", " : "") + toString(Args[I]);
  Name += ">";

  // Where it may be written: with the template, or with a class or class
  // template that the arguments are made of ("hash<Point*>" and
  // "hash<pair<Point, Point>>" with Point). Whoever can write the
  // specialized type down has named that class, so it has read this
  // module and cannot miss the specialization. And two modules can each
  // write one only if each can name a class of the other, which takes
  // imports in a circle.
  //
  // The name found is also the one the specialization is filed under for
  // incremental builds: code that uses the type depends on that name.
  llvm::StringRef Owner;
  if (T->getModule() == CurModule)
    Owner = T->getName();
  for (const TemplateArg &Arg : Args)
    if (Owner.empty() && !Arg.IsValue)
      Owner = findClassOf(Arg.Ty, CurModule);
  if (Owner.empty()) {
    error(R->getNameLoc(),
          "'" + Name + "' cannot be specialized here: a specialization is "
              "written in the module of the template or in the module of a "
              "class that its arguments are made of");
    return;
  }

  for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T)) {
    if (llvm::ArrayRef<TemplateArg>(I.Args) != llvm::ArrayRef<TemplateArg>(Args))
      continue;
    const auto *Earlier = cast<RecordDecl>(I.D);
    if (Earlier->isSpecialization()) {
      error(R->getNameLoc(), "'" + Name + "' is specialized twice");
      note(Earlier->getNameLoc(), "the other specialization is here");
    } else {
      error(R->getNameLoc(), "'" + Name + "' is specialized after it has "
                                 "been used");
      note(Ctx.getInstantiationLoc(Earlier), "it is used here");
    }
    return;
  }

  R->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
  R->setExported(T->isExported());
  R->setSpecOwner(Owner);
  Ctx.addSpecialization(T, Args, R);
  CurModule->Specializations.push_back(R);
}

void Sema::declareInstantiatedMembers(RecordDecl *R) {
  InstantiationScope Scope(*this, R);
  declareConstructors(R);
  for (FunctionDecl *Method : R->getMethods())
    declareMethod(R, Method);
  declareSpecialMembers(R);
}

FunctionDecl *Sema::instantiateFunction(const TemplateDecl *T,
                                        llvm::ArrayRef<TemplateArg> Args,
                                        llvm::SMLoc Loc) {
  FunctionDecl *F = nullptr;
  for (const ASTContext::Instantiation &I : Ctx.getInstantiations(T))
    if (llvm::ArrayRef<TemplateArg>(I.Args) == Args)
      F = cast<FunctionDecl>(I.D);

  if (!F) {
    F = cast<FunctionDecl>(cloneSignature(T->getPattern(), Ctx));
    F->setTemplate(T, Ctx.copyArray<TemplateArg>(Args));
    F->setModule(T->getModule());
    F->setExported(T->isExported());
    if (!enterInstantiation(T, F, Loc))
      return nullptr;
    Ctx.addInstantiation(T, Args, F, Loc);
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, F);
      resolveSignature(F);
    }
    noteInstantiation(F, ErrorsBefore);
  }
  noteInstance(F);
  // A signature that failed leaves the return type null.
  return F->getReturnType() ? F : nullptr;
}

void Sema::checkInstantiatedMemberInits() {
  if (InterfaceOnly)
    return;
  // Every instantiated class, not only those of this module: one may have
  // been created by a module that was only read for its declarations.
  // Checking an initializer can instantiate more classes, so the list is
  // walked by index.
  for (size_t I = 0; I != Ctx.getAllInstantiations().size(); ++I) {
    auto *R = dyn_cast<RecordDecl>(Ctx.getAllInstantiations()[I]);
    if (!R || R->isLateChecked())
      continue;
    R->setLateChecked();
    unsigned ErrorsBefore = Diags.getNumErrors();
    {
      InstantiationScope Scope(*this, R);
      checkDefaultMemberInits(R);
    }
    noteInstantiation(R, ErrorsBefore);
  }
}

void Sema::checkInstantiatedBody(FunctionDecl *F) {
  if (F->isLateChecked())
    return;
  F->setLateChecked();
  // A member function is checked with the template arguments of its class.
  const Decl *Instance = F->getTemplate() ? static_cast<const Decl *>(F)
                                          : F->getParent();
  unsigned ErrorsBefore = Diags.getNumErrors();
  {
    InstantiationScope Scope(*this, Instance, F);
    if (F->getBody() && F->getReturnType())
      checkFunctionBody(F);
  }
  // The initializers of classes that the body was the first to name.
  checkInstantiatedMemberInits();
  noteInstantiation(Instance, ErrorsBefore);
}

void Sema::checkUsedInstantiations() {
  checkInstantiatedMemberInits();
  // In the order they were first used, which is the order their errors
  // are best reported in. Checking one body adds the functions it uses.
  while (FunctionDecl *F = Ctx.takeUsedInstantiation())
    checkInstantiatedBody(F);
}

//===----------------------------------------------------------------------===//
// Which functions are used
//===----------------------------------------------------------------------===//

/// The class of a member of class type, null for any other member.
static const RecordDecl *getMemberClass(const FieldDecl *F) {
  return F->getType() && F->getType()->isRecord()
             ? F->getType()->getRecordDecl()
             : nullptr;
}

void Sema::markUsed(const FunctionDecl *F) {
  if (!F)
    return;
  const RecordDecl *R = F->getParent();
  if (R && F->isDefaulted()) {
    // Copying a class the compiler's way copies each member its own way,
    // and so on for the other special members.
    bool IsCopy = F == R->getCopyConstructor();
    bool IsMove = F == R->getMoveConstructor();
    for (const FieldDecl *Field : R->getFields()) {
      const RecordDecl *M = getMemberClass(Field);
      if (!M)
        continue;
      if (IsCopy || IsMove)
        markCopyOrMoveUsed(M, IsMove);
      else if (F->isConstructor()) {
        if (!Field->getDefaultInit())
          markDefaultInitUsed(M);
      } else if (F->isDestructor())
        markDestroyUsed(Field->getType());
      else
        markAssignUsed(M, F == R->getMoveAssignment());
    }
    return;
  }
  bool FromTemplate = F->isInstantiated();
  if (!FromTemplate || !F->getBody())
    return;
  // Whoever uses the function depends on what its body looks up.
  noteInstance(F);
  if (F->isUsed())
    return;
  auto *Fn = const_cast<FunctionDecl *>(F);
  Fn->setUsed();
  Ctx.addUsedInstantiation(Fn);
}

void Sema::markCopyOrMoveUsed(const RecordDecl *R, bool IsMove) {
  markDestroyUsed(R->getType());
  if (R->hasTrivialCopy())
    return;
  // A class without a move constructor is copied instead.
  const FunctionDecl *Ctor = IsMove ? R->getMoveConstructor() : nullptr;
  if (!Ctor) {
    Ctor = R->getCopyConstructor();
    IsMove = false;
  }
  if (!Ctor) // not possible at all, which is reported where it is asked for
    return;
  if (!Ctor->isDefaulted()) {
    markUsed(Ctor);
    return;
  }
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = getMemberClass(F))
      markCopyOrMoveUsed(M, IsMove);
}

void Sema::markAssignUsed(const RecordDecl *R, bool IsMove) {
  if (R->hasTrivialCopy())
    return;
  const FunctionDecl *Op = IsMove ? R->getMoveAssignment() : nullptr;
  if (!Op) {
    Op = R->getCopyAssignment();
    IsMove = false;
  }
  if (!Op)
    return;
  if (!Op->isDefaulted()) {
    markUsed(Op);
    // An operator= that returns an object leaves a temporary behind.
    if (Op->getReturnType())
      markDestroyUsed(Op->getReturnType());
    return;
  }
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = getMemberClass(F))
      markAssignUsed(M, IsMove);
}

void Sema::markDefaultInitUsed(const RecordDecl *R) {
  markDestroyUsed(R->getType());
  if (const FunctionDecl *Ctor = R->getDefaultConstructor()) {
    markUsed(Ctor);
    return;
  }
  // No constructor: the members are created from their defaults, whose
  // expressions were checked with the class.
  for (const FieldDecl *F : R->getFields())
    if (const RecordDecl *M = getMemberClass(F); M && !F->getDefaultInit())
      markDefaultInitUsed(M);
}

void Sema::markDestroyUsed(QualType T) {
  if (!T || !T->isRecord())
    return;
  const RecordDecl *R = T->getRecordDecl();
  if (!DestroyMarked.insert(R).second)
    return;
  if (const FunctionDecl *D = R->getDestructor(); D && !D->isDefaulted())
    markUsed(D);
  // With or without a destructor of its own, the members go as well.
  for (const FieldDecl *F : R->getFields())
    markDestroyUsed(F->getType());
}

//===----------------------------------------------------------------------===//
// Calls of function templates
//===----------------------------------------------------------------------===//

bool Sema::deduceTemplateArgs(const TemplateDecl *T, const TypeRepr *P,
                              QualType A,
                              llvm::MutableArrayRef<TemplateArg> Deduced,
                              unsigned &Conflict, TemplateArg &Other) {
  // What a parameter stands for has been found; false if something else
  // was found for it before.
  auto Record = [&](unsigned Index, const TemplateArg &Arg) {
    if (Deduced[Index].isNull()) {
      Deduced[Index] = Arg;
      return true;
    }
    if (Deduced[Index] == Arg)
      return true;
    Conflict = Index;
    Other = Arg;
    return false;
  };
  auto FindParam = [&](llvm::StringRef Name) -> const TemplateParam * {
    for (const TemplateParam &P : T->getParams())
      if (P.Name == Name)
        return &P;
    return nullptr;
  };

  if (const auto *Ref = dyn_cast<ReferenceTypeRepr>(P))
    return deduceTemplateArgs(T, Ref->getReferent(), A, Deduced, Conflict,
                              Other);
  if (const auto *Ptr = dyn_cast<PointerTypeRepr>(P)) {
    // An argument that is not a pointer says nothing here; converting it
    // to the parameter type reports the mismatch.
    if (!A->isPointer())
      return true;
    return deduceTemplateArgs(T, Ptr->getPointee(), A->getPointee(), Deduced,
                              Conflict, Other);
  }
  const auto *Named = dyn_cast<NamedTypeRepr>(P);
  if (!Named)
    return true;
  // "const T" matched against "const int32_t" gives T = int32_t.
  if (Named->isConst())
    A = A.withoutConst();

  if (Named->hasTemplateArgs()) {
    // "vector<T>" matched against "vector<int32_t>".
    const RecordDecl *R = A->isRecord() ? A->getRecordDecl() : nullptr;
    if (!R || !R->getTemplate() || R->getTemplate()->getName() != Named->getName() ||
        R->getTemplateArgs().size() != Named->getTemplateArgs().size())
      return true;
    for (size_t I = 0; I != R->getTemplateArgs().size(); ++I) {
      const TypeRepr *Written = Named->getTemplateArgs()[I];
      const TemplateArg &Arg = R->getTemplateArgs()[I];
      const auto *Value = dyn_cast<ValueTypeRepr>(Written);
      if (!Arg.IsValue) {
        if (!Value &&
            !deduceTemplateArgs(T, Written, Arg.Ty, Deduced, Conflict, Other))
          return false;
        continue;
      }
      // "buffer<T, N>" matched against "buffer<int32_t, 4>" gives N = 4,
      // if N is a parameter of the same type as the 4. Any other
      // expression, "N + 1", says nothing, as in C++.
      const auto *Ref =
          Value ? dyn_cast<DeclRefExpr>(Value->getValue()) : nullptr;
      if (!Ref || !Ref->getQualifier().empty() || Ref->hasTemplateArgs())
        continue;
      const TemplateParam *Param = FindParam(Ref->getName());
      if (!Param || !Param->ValueType ||
          Ctx.getBuiltinType(*Param->ValueType) != Arg.Ty)
        continue;
      if (!Record(Param - T->getParams().begin(), Arg))
        return false;
    }
    return true;
  }

  if (!Named->getQualifier().empty())
    return true;
  const TemplateParam *Param = FindParam(Named->getName());
  if (!Param || Param->ValueType)
    return true;
  return Record(Param - T->getParams().begin(), A);
}

FunctionDecl *Sema::resolveTemplateCall(const TemplateDecl *T,
                                        DeclRefExpr *Callee, CallExpr *E) {
  auto CheckArgs = [&] {
    bool Valid = true;
    for (Expr *Arg : E->getArgs())
      if (!typeOf(Arg))
        Valid &= !checkExpr(Arg).isNull();
    return Valid;
  };
  const auto *Pattern = cast<FunctionDecl>(T->getPattern());
  size_t NumParams = T->getParams().size();

  // What is written, "max<int64_t>", comes first; the rest is worked out
  // from the arguments.
  llvm::SmallVector<TemplateArg, 2> Args;
  if (Callee->hasTemplateArgs() &&
      !resolveTemplateArgs(T, Callee->getTemplateArgs(), Callee->getRange(),
                           Args)) {
    CheckArgs();
    return nullptr;
  }
  bool Complete = Args.size() == NumParams;
  Args.resize(NumParams);

  if (!Complete) {
    if (!CheckArgs())
      return nullptr;
    llvm::ArrayRef<ParamDecl *> Params = Pattern->getParams();
    if (E->getArgs().size() != Params.size()) {
      error(E->getLoc(),
            "'" + T->getName() + "' takes " + llvm::Twine(Params.size()) +
                " argument" + (Params.size() == 1 ? "" : "s") + ", but " +
                llvm::Twine(E->getArgs().size()) +
                (E->getArgs().size() == 1 ? " was" : " were") + " given",
            E->getRange());
      note(T->getNameLoc(), "'" + T->getName() + "' is declared here");
      return nullptr;
    }
    for (size_t I = 0; I != Params.size(); ++I) {
      const Expr *Arg = E->getArgs()[I];
      const TypeRepr *P = Params[I]->getTypeRepr();
      // Passing by value or to "const T&" or "T&&" drops the argument's
      // own const; "T&" refers to the argument as it is.
      QualType A = typeOf(Arg);
      const auto *Ref = dyn_cast<ReferenceTypeRepr>(P);
      if (!Ref || Ref->isRValue())
        A = A.withoutConst();
      unsigned Conflict;
      TemplateArg Other;
      if (!deduceTemplateArgs(T, P, A, Args, Conflict, Other)) {
        error(Arg->getLoc(),
              "template parameter '" + T->getParams()[Conflict].Name + "' of '" +
                  T->getName() + "' would be '" + toString(Args[Conflict]) +
                  "' for an earlier argument and '" + toString(Other) +
                  "' for this one; say which: '" + T->getName() + "<...>(...)'",
              Arg->getRange());
        return nullptr;
      }
    }
    for (size_t I = 0; I != NumParams; ++I)
      if (Args[I].isNull()) {
        error(Callee->getLoc(),
              "template parameter '" + T->getParams()[I].Name + "' of '" +
                  T->getName() + "' cannot be worked out from the arguments; "
                  "write it: '" + T->getName() + "<...>(...)'",
              Callee->getRange());
        return nullptr;
      }
  }

  FunctionDecl *F = instantiateFunction(T, Args, Callee->getLoc());
  if (!F)
    CheckArgs();
  return F;
}

//===----------------------------------------------------------------------===//
// The memory functions (spec §11)
//===----------------------------------------------------------------------===//

QualType Sema::checkBuiltinCall(BuiltinCallExpr *E) {
  llvm::ArrayRef<Expr *> Args = E->getArgs();
  static const char *const Names[] = {"std::allocate", "std::deallocate",
                                      "std::construct_at", "std::destroy_at"};
  std::string Name = Names[static_cast<unsigned>(E->getFn())];
  bool Valid = true;

  auto RequireArgs = [&](size_t Min, size_t Max, const char *Usage) {
    if (Args.size() >= Min && Args.size() <= Max)
      return true;
    error(E->getLoc(), "'" + Name + "' is called as '" + Usage + "'",
          E->getRange());
    for (Expr *Arg : Args)
      checkExpr(Arg);
    return false;
  };
  // The pointer argument: what it points to is the type the call works on.
  auto CheckPointer = [&](bool NeedsObjectType) {
    QualType Ty = checkExpr(Args[0]).withoutConst();
    if (!Ty)
      return QualType();
    QualType Pointee = Ty->isPointer() ? Ty->getPointee() : QualType();
    if (!Pointee || (NeedsObjectType && (Pointee->isVoid() || Pointee.isConst()))) {
      error(Args[0]->getLoc(),
            "the first argument of '" + Name + "' has to be a pointer to " +
                (NeedsObjectType ? "an object that is not const"
                                 : "the memory") +
                ", not a '" + toString(Ty) + "'",
            Args[0]->getRange());
      return QualType();
    }
    return Pointee;
  };
  auto ConvertCount = [&](unsigned I) {
    QualType SizeTy = Ctx.getBuiltinType(BuiltinTypeKind::Size);
    return checkExpr(Args[I], SizeTy) &&
           convertTo(Args[I], SizeTy, ConversionSite::Argument);
  };

  QualType Result;
  switch (E->getFn()) {
  case BuiltinFn::Allocate: {
    QualType Ty = resolveType(E->getTypeArg());
    if (Ty && (Ty->isVoid() || Ty->isReference())) {
      error(E->getTypeArg()->getRange().Start,
            "cannot allocate memory for objects of type '" + toString(Ty) + "'",
            E->getTypeArg()->getRange());
      Ty = {};
    }
    if (!RequireArgs(1, 1, "std::allocate<T>(count)"))
      return {};
    Valid = ConvertCount(0) && !Ty.isNull();
    if (Valid) {
      setObjectType(E, Ty.withoutConst());
      Result = Ctx.getPointerType(Ty.withoutConst());
    }
    break;
  }
  case BuiltinFn::Deallocate: {
    if (!RequireArgs(2, 2, "std::deallocate(pointer, count)"))
      return {};
    QualType Pointee = CheckPointer(/*NeedsObjectType=*/false);
    Valid = ConvertCount(1) && !Pointee.isNull();
    setObjectType(E, Pointee);
    Result = Ctx.getVoidType();
    break;
  }
  case BuiltinFn::ConstructAt: {
    if (!RequireArgs(1, ~size_t(0), "std::construct_at(pointer, values...)"))
      return {};
    QualType Pointee = CheckPointer(/*NeedsObjectType=*/true);
    // The new object is created exactly as "T{values...}" would be.
    auto *Init = Ctx.create<InitListExpr>(nullptr, Args.drop_front(),
                                          E->getRange());
    if (Pointee) {
      setType(Init, Pointee);
      Valid = !checkInitList(Init).isNull();
    } else {
      for (Expr *Arg : Args.drop_front())
        checkExpr(Arg);
      Valid = false;
    }
    setObjectType(E, Pointee);
    Body->builtin(E).Init = Init;
    if (Valid)
      Result = Ctx.getPointerType(Pointee);
    break;
  }
  case BuiltinFn::DestroyAt: {
    if (!RequireArgs(1, 1, "std::destroy_at(pointer)"))
      return {};
    QualType Pointee = CheckPointer(/*NeedsObjectType=*/true);
    Valid = !Pointee.isNull();
    setObjectType(E, Pointee);
    markDestroyUsed(Pointee);
    Result = Ctx.getVoidType();
    break;
  }
  }
  if (!Valid)
    return {};
  setType(E, Result);
  return Result;
}
