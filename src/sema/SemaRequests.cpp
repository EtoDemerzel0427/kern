//===--- SemaRequests.cpp - What declarations mean, when it is asked ------===//
//
// Nothing at namespace scope depends on the order of declarations (spec
// §2). So nothing about a declaration is worked out in a fixed order
// either: the type of a member, the signature of a function, the value of a
// constant are each worked out the first time something asks, in the place
// the declaration is written in (Sema::ask). What has to be found by name
// is put into tables before that (declareNames). checkModule then asks for
// everything, so that mistakes are also found in what nobody uses.
//
//===----------------------------------------------------------------------===//

#include "sema/Sema.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/SaveAndRestore.h"

using namespace kern;
using llvm::cast;
using llvm::dyn_cast;
using llvm::isa;

bool Sema::ask(Decl *D, Property P, llvm::function_ref<void()> WorkOut,
               llvm::SMLoc Loc) {
  if (D->isKnown(P))
    return true;
  if (D->isAsked(P)) {
    if (Loc.isValid())
      reportCycle(D, P, Loc);
    return false;
  }
  // One question leads to another, as deep as the program is long.
  if (needsNewStack()) {
    onNewStack([&] { ask(D, P, WorkOut, Loc); });
    return true;
  }
  D->setAsked(P);
  WorkOut();
  D->setKnown(P);
  return true;
}

void Sema::reportCycle(const Decl *D, Property P, llvm::SMLoc Loc,
                       llvm::SMRange Range, const FunctionDecl *Of) {
  std::string Name = "'" + D->getName().str() + "'";
  if (P == Property::SpecialMembers) {
    AskedWhileSettling = cast<RecordDecl>(D);
    error(Loc,
          "how objects of '" + toString(AskedWhileSettling->getType()) +
              "' are copied and destroyed is asked here while it is being "
              "worked out: the answer would depend on itself",
          Range);
    return;
  }
  if (const auto *Param = dyn_cast<ParamDecl>(D)) {
    // "void f(int32_t n = f())": the call needs the value being worked out.
    error(Loc, "the default argument of parameter " + Name +
                   " of '" +
                   (Of ? Of->getName() : "") + "' is needed to work out itself");
    note(Param->getDefaultArg()->getLoc(), "the default argument is here");
    return;
  }
  if (isa<FunctionDecl>(D))
    // As in C++, where a function is declared once its signature ends.
    error(Loc, "the signature of " + Name + " depends on itself: a "
               "'decltype' or a value in it needs " + Name +
                   ", directly or through another function");
  else if (isa<AliasDecl>(D))
    error(Loc, "the alias " + Name + " stands for itself");
  else if (isa<FieldDecl>(D))
    error(Loc, "the type of " + Name + " depends on itself");
  else if (isa<EnumDecl>(D))
    error(Loc, "the type that " + Name + " is stored as depends on itself");
  else
    error(Loc, "the value of " + Name + " depends on itself", Range);
  note(D->getNameLoc(), Name + " is declared here");
}

void Sema::whereWritten(const Decl *D, llvm::function_ref<void()> WorkOut) {
  const auto *R = dyn_cast<RecordDecl>(D);
  if (R && R->isMissing() && R->getTemplate())
    return;
  if (R && R->getLocal()) {
    // Part of the code of the function, whose record of what was looked up
    // it shares.
    ContextSwitch Switch(*this);
    CurModule = const_cast<ModuleDecl *>(R->getModule());
    CurFile = WrittenIn.lookup(R);
    CurUses = Switch.outer().CurUses;
    InstantiationDepth = Switch.outer().InstantiationDepth;
    InInstantiation = R->isTemplated();
    CurRecord = R;
    WorkOut();
    return;
  }
  if (R && R->isInstantiated()) {
    inClassOf(R, WorkOut);
    return;
  }
  // In a specialization, the name of the template is the class itself.
  if (R)
    for (const RecordDecl *C = R; C; C = C->getParentClass())
      if (C->isSpecialization())
        askSpecialization(const_cast<RecordDecl *>(C));
  whereDeclared(D, WorkOut);
}

void Sema::whereDeclared(const Decl *D, llvm::function_ref<void()> WorkOut) {
  ContextSwitch Switch(*this);
  CurModule = const_cast<ModuleDecl *>(CheckedModule);
  CurFile = WrittenIn.lookup(D);
  CurUses = Deps ? &Deps->of(CheckedModule) : nullptr;
  InstantiationDepth = Switch.outer().InstantiationDepth;
  inClassOf(dyn_cast<RecordDecl>(D), WorkOut);
}

//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

void Sema::declareSignature(FunctionDecl *F) {
  if (!F->getQualifier().empty())
    checkOutOfClassDefinition(F);
  else if (auto *R = const_cast<RecordDecl *>(F->getParent()); !R)
    declareFunction(F);
  else if (F->isConstructor())
    declareConstructor(R, F);
  else if (F->isDestructor())
    resolveSignature(F);
  else
    declareMethod(R, F);
}

void Sema::askSignature(FunctionDecl *F) {
  if (F->isKnown(Property::Type) || F->isAsked(Property::Type))
    return;
  const Decl *Where = F;
  if (F->getQualifier().empty() && F->getParent())
    Where = F->getParent();
  // The declaration callers see is the one without a body, wherever it is:
  // the files of a module have no order, nor do the declarations in one.
  if (Where == F && F->getQualifier().empty() && F->getBody())
    for (FunctionDecl *Other : FunctionsByName.lookup(F->getName()))
      if (!Other->getBody())
        askSignature(Other);
  whereWritten(Where, [&] {
    ask(F, Property::Type, [&] { declareSignature(F); });
  });
}

void Sema::askFunctions(const ModuleDecl *Mod, llvm::StringRef Name) {
  if (Mod != CheckedModule)
    return;
  auto It = FunctionsByName.find(Name);
  if (It == FunctionsByName.end())
    return;
  const FunctionDecl *Own = nullptr;
  for (FunctionDecl *F : It->second)
    // Not visible in its own signature, as in C++.
    if (F->isAsked(Property::Type))
      Own = F;
    else
      askSignature(F);
  if (Own && Mod->Functions.lookup(Name).empty() && UseLoc.isValid() &&
      ReportedCycles.insert(Own).second)
    reportCycle(Own, Property::Type, UseLoc);
}

void Sema::askMethods(const RecordDecl *R, llvm::StringRef Name) {
  if (R->isKnown(Property::Members))
    return;
  if (R->hasUsing(Name) && !R->isKnown(Property::Usings) &&
      !R->isAsked(Property::Usings)) {
    // They name a base. While those are worked out, Name is not one the
    // class has from them.
    askBases(R);
    if (llvm::all_of(R->getBaseFields(), [](const FieldDecl *F) {
          return F->isKnown(Property::Type);
        }))
      whereWritten(R, [&] {
        auto *C = const_cast<RecordDecl *>(R);
        ask(C, Property::Usings, [&] { resolveUsings(C); });
      });
  }
  for (FunctionDecl *M : R->getMethods())
    if (M->getName() == Name)
      askSignature(M);
  for (FunctionDecl *F : R->getFriends())
    if (F->getName() == Name)
      askSignature(F);
}

void Sema::askDefinition(const FunctionDecl *F) {
  if (F->getDefinition() || !F->getParent())
    return;
  auto It = DefinitionsByName.find(F->getName());
  if (It != DefinitionsByName.end())
    for (FunctionDecl *Def : It->second)
      askSignature(Def);
}

//===----------------------------------------------------------------------===//
// Classes
//===----------------------------------------------------------------------===//

void Sema::askField(RecordDecl *R, FieldDecl *F) {
  if (F->isKnown(Property::Type) || F->isAsked(Property::Type))
    return;
  whereWritten(R, [&] { declareField(R, F); });
}

void Sema::askBases(const RecordDecl *R) {
  if (R->isKnown(Property::Members))
    return;
  for (FieldDecl *F : R->getBaseFields()) {
    askField(const_cast<RecordDecl *>(R), F);
    if (RecordDecl::classOf(F))
      askBases(RecordDecl::classOf(F));
  }
}

bool Sema::askNamedField(const FieldDecl *F, llvm::SMLoc Loc) {
  if (F->getParent() && F->getParent()->getUnionMember() &&
      !askNamedField(F->getParent()->getUnionMember(), Loc))
    return false;
  if (F->isKnown(Property::Type) || !F->getParent())
    return true;
  if (F->isAsked(Property::Type)) {
    reportCycle(F, Property::Type, Loc);
    return false;
  }
  askField(const_cast<RecordDecl *>(F->getParent()),
           const_cast<FieldDecl *>(F));
  return true;
}

void Sema::askMembers(RecordDecl *R) {
  if (R->isKnown(Property::Members) || R->isAsked(Property::Members))
    return;
  whereWritten(R, [&] {
    ask(R, Property::Members, [&] {
      // The data members first, in order: one may ask about those before
      // it.
      for (FieldDecl *F : R->getFields())
        declareField(R, F);
      ask(R, Property::Usings, [&] { resolveUsings(R); });
      // Before anything asks how large an object is.
      ask(R, Property::Contents, [&] { checkRecordCycles(R); });
      breakRecordCycles();
      for (FunctionDecl *F : R->getMemberFunctions())
        ask(F, Property::Type, [&] { declareSignature(F); });
    });
  });
}

void Sema::askDefaultMemberInits(const RecordDecl *CR) {
  auto *R = const_cast<RecordDecl *>(CR);
  // One whose members are not known yet is checked later. A value that
  // runs code can get here first.
  if (R->isKnown(Property::Value) || R->isAsked(Property::Value) ||
      !R->isKnown(Property::SpecialMembers))
    return;
  whereWritten(R, [&] {
    ask(R, Property::Value, [&] { checkDefaultMemberInits(R); });
  });
}

void Sema::completeClass(const RecordDecl *CR) {
  auto *R = const_cast<RecordDecl *>(CR);
  noteContents(R);
  if (R->isKnown(Property::Members) && R->isKnown(Property::SpecialMembers))
    return;
  if (R->isMissing())
    return;
  askMembers(R);
  declareSpecialMembers(R);
}

const FieldDecl *Sema::findUnknownField(const RecordDecl *R) const {
  llvm::SmallPtrSet<const RecordDecl *, 8> Seen;
  auto Visit = [&](auto &&Self, const RecordDecl *C) -> const FieldDecl * {
    if (C->isKnown(Property::SpecialMembers) || !Seen.insert(C).second)
      return nullptr;
    for (const FieldDecl *F : C->getFields()) {
      if (!F->isKnown(Property::Type))
        return F;
      if (RecordDecl::classOf(F))
        if (const FieldDecl *Found =
                Self(Self, RecordDecl::classOf(F)))
          return Found;
    }
    return nullptr;
  };
  return Visit(Visit, R);
}

bool Sema::requireComplete(QualType Ty, const Expr *E, llvm::StringRef Asks) {
  if (!Ty)
    return true;
  QualType T = Ty.getNonReferenceType();
  bool Pointer = false;
  if (T->isPointer()) {
    T = T->getPointee();
    Pointer = true;
  }
  if (!T || !T->isRecord())
    return true;
  const RecordDecl *R = T->getRecordDecl();
  // A pointer or a reference to a class says nothing about what is in it.
  if (!R->isMade() && (Pointer || (!E && Ty->isReference())))
    return true;
  if (!Pointer || E)
    noteContents(R);
  if (R->isKnown(Property::SpecialMembers) && R->isKnown(Property::Members))
    return true;
  // Errors inside it lead here, not to where it was only named.
  if (E && !Trap && !R->isMade())
    Ctx.setInstantiationLoc(R, E->getLoc());
  completeClass(R);
  if (R->isMissing()) {
    markBroken();
    return false;
  }
  // The class whose members are being worked out, or one that holds it: an
  // object of it needs them all, as in C++, where it is not complete yet. A
  // pointer does not, nor does a call that decltype asks about.
  if (Pointer || !E || E == DecltypeOperand)
    return true;
  const FieldDecl *F = findUnknownField(R);
  if (!F)
    return true;
  std::string Name = "'" + toString(T.withoutConst()) + "'";
  error(E->getLoc(),
        (Asks.empty() ? "an object of " + Name + " is used here"
                      : "'" + Asks.str() + "' asks about " + Name) +
            " while the types of its members are being worked out: the type "
            "of '" + F->getName() + "' depends on it",
        E->getRange());
  note(F->getNameLoc(), "'" + F->getName() + "' is declared here");
  return false;
}

bool Sema::checkSettled(const RecordDecl *R, llvm::SMLoc Loc,
                        llvm::SMRange Range) {
  if (!Settling.contains(R))
    return true;
  reportCycle(R, Property::SpecialMembers, Loc, Range);
  return false;
}

bool Sema::settleSpecialMembers(const RecordDecl *R, const Expr *E) {
  if (R->isAsked(Property::SpecialMembers)) {
    reportCycle(R, Property::SpecialMembers, E->getLoc(), E->getRange());
    return false;
  }
  completeClass(R);
  return true;
}

void Sema::finishEarlyClasses() {
  // The list grows while it is walked.
  for (size_t I = 0; I != EarlyClasses.size(); ++I) {
    RecordDecl *R = EarlyClasses[I];
    forEachClassInside(R, [&](RecordDecl *C) { completeClass(C); });
  }
}

void Sema::finishClass(RecordDecl *R) {
  // Its aliases, as C++ makes them with the class: a mistake in one is
  // reported for these arguments.
  forEachClassInside(R, [&](RecordDecl *C) {
    askFriendFunctions(C);
    askMemberSpecializations(C);
    for (AliasDecl *A : C->getAliases())
      resolveAlias(A, A->getNameLoc());
  });
}

void Sema::checkEarlyConstraint(RecordDecl *R, llvm::SMLoc Loc) {
  // What the check looks up belongs to the class, as it does when the class
  // is made later on (instantiateClass).
  llvm::SaveAndRestore<UseSet *> Uses(
      CurUses, Deps && !R->isSpecialization() ? &Deps->ofNaming(R) : CurUses);
  checkClassConstraint(R->getTemplate(), R->getTemplateArgs(), Loc,
                       R->isSpecialization());
}

//===----------------------------------------------------------------------===//
// Specializations, friends, enums
//===----------------------------------------------------------------------===//

void Sema::askSpecialization(Decl *D) {
  // One whose arguments name the template again is not there for them, as
  // in C++.
  if (D->isKnown(Property::Specialized) || D->isAsked(Property::Specialized))
    return;
  auto Declare = [&] {
    ask(D, Property::Specialized, [&] {
      if (auto *T = dyn_cast<TemplateDecl>(D))
        declarePartialSpecialization(T);
      else
        declareSpecialization(cast<RecordDecl>(D));
    });
  };
  const auto *T = dyn_cast<TemplateDecl>(D);
  if (const RecordDecl *Class =
          T ? T->getOuterClass() : cast<RecordDecl>(D)->getParentClass())
    return whereWritten(Class, Declare);
  whereDeclared(D, [&] {
    // What it is for is not code of the class.
    CurRecord = nullptr;
    Declare();
  });
}

void Sema::askMemberSpecializations(const RecordDecl *R, llvm::StringRef Name) {
  // Partial ones first, as in askSpecializations.
  for (TemplateDecl *T : R->getNestedTemplates())
    if (T->isPartialSpecialization() && (Name.empty() || T->getName() == Name))
      askSpecialization(T);
  for (RecordDecl *N : R->getNested())
    if (N->isSpecialization() && (Name.empty() || N->getName() == Name))
      askSpecialization(N);
}

void Sema::askSpecializations(llvm::StringRef Name) {
  auto It = SpecializationsByName.find(Name);
  if (It == SpecializationsByName.end())
    return;
  // Partial ones first: declaring one makes no class, and the arguments of
  // the others may name a class made from one.
  for (bool Partial : {true, false})
    for (Decl *D : It->second)
      if (isa<TemplateDecl>(D) == Partial)
        askSpecialization(D);
}

void Sema::askFriendClasses(const RecordDecl *CR) const {
  auto *R = const_cast<RecordDecl *>(CR);
  auto &Self = const_cast<Sema &>(*this);
  if (R->isKnown(Property::FriendClasses) ||
      R->isAsked(Property::FriendClasses))
    return;
  if (R->getFriendTypes().empty() && R->getFriendTemplateNames().empty()) {
    R->setKnown(Property::FriendClasses);
    return;
  }
  Self.whereWritten(R, [&] {
    Self.ask(R, Property::FriendClasses,
             [&] { Self.resolveFriendClasses(R); });
  });
}

void Sema::askFriendFunctions(const RecordDecl *CR) const {
  auto *R = const_cast<RecordDecl *>(CR);
  auto &Self = const_cast<Sema &>(*this);
  if (R->isKnown(Property::FriendFunctions) ||
      R->isAsked(Property::FriendFunctions))
    return;
  Self.whereWritten(R, [&] {
    Self.ask(R, Property::FriendFunctions, [&] {
      for (FunctionDecl *F : R->getFriends()) {
        Self.askSignature(F);
        if (R->getModule())
          Self.askFunctions(R->getModule(), F->getName());
      }
      Self.resolveFriendFunctions(R);
    });
  });
}

bool Sema::askUnderlyingType(EnumDecl *E, llvm::SMLoc Loc) {
  if (E->isKnown(Property::Type))
    return true;
  if (E->isAsked(Property::Type)) {
    reportCycle(E, Property::Type, Loc);
    return false;
  }
  const RecordDecl *Class = E->getParentClass();
  whereWritten(Class ? static_cast<const Decl *>(Class) : E, [&] {
    ask(E, Property::Type, [&] { resolveUnderlyingType(E); });
  });
  return true;
}
