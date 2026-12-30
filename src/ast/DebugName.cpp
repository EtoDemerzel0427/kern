#include "ast/DebugName.h"

#include "ast/Decl.h"
#include "ast/Mangle.h"
#include "ast/Type.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Demangle/Demangle.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include <cstdlib>

using namespace kern;

namespace {

// Writes names that every demangler reads, not the exact ones clang would
// make: a part that was there before is written out again instead of being
// referred to (S_, S0_), which the grammar allows.
class Writer {
public:
  std::string Out;

  /// <encoding>: the name, and the parameters. main has none, as in C++.
  void function(const FunctionDecl *F) {
    if (F->isExternC() || F->isMain())
      return source(F->getName());
    const RecordDecl *Class = F->isFriend() ? nullptr : F->getParent();
    std::string Quals;
    if (F->isConst())
      Quals += 'K';
    if (F->getRefQualifier() == FunctionDecl::RefQualifier::LValue)
      Quals += 'R';
    else if (F->getRefQualifier() == FunctionDecl::RefQualifier::RValue)
      Quals += 'O';
    entity(Class, F->getModule(), Quals, [&] {
      if (F->isConstructor())
        Out += "C1";
      else if (F->isDestructor())
        Out += "D1";
      else if (F->isConversion()) {
        Out += "cv";
        type(F->getReturnType());
      } else if (F->isOperator())
        Out += getOperatorCode(F->getOperatorSpelling());
      else
        source(F->getName());
      templateArgs(F);
    });
    // The return type is part of the name of what a template makes. One
    // that is worked out from the body is "auto": it can be a lambda in the
    // body, whose name starts with that of this function.
    if (F->getTemplate() && !F->isConstructor() && !F->isConversion()) {
      if (F->isReturnDeduced())
        Out += "Da";
      else
        type(F->getReturnType());
    }
    parameters(F);
  }

private:
  /// <source-name>
  void source(llvm::StringRef Name) {
    Out += std::to_string(Name.size());
    Out += Name;
  }
  /// A type of Kern's own: u <source-name>.
  void vendor(llvm::StringRef Name) {
    Out += 'u';
    source(Name);
  }

  /// The value of a template parameter, as it is written: "Color::Red",
  /// "&count". The length in front must not run into a number: "(1.5)".
  void value(const std::string &Text) {
    vendor(llvm::isDigit(Text[0]) ? "(" + Text + ")" : Text);
  }

  void parameters(const FunctionDecl *F) {
    if (F->getParams().empty() && !F->isVariadic())
      Out += 'v';
    for (const ParamDecl *P : F->getParams())
      type(P->getType().withoutConst());
    if (F->isVariadic())
      Out += 'z';
  }

  void templateArgs(const Decl *D) {
    if (!D->getTemplate())
      return;
    Out += 'I';
    for (const TemplateArg &A : D->getTemplateArgs()) {
      if (!A.IsValue)
        type(A.Ty);
      else if (A.Other || A.Ty->isEnum())
        value(toString(A));
      else {
        Out += 'L';
        type(A.Ty.withoutConst());
        std::string Number =
            A.Ty->isBool() ? std::to_string(A.Value) : integer(A);
        if (Number[0] == '-')
          Number[0] = 'n';
        Out += Number + "E";
      }
    }
    Out += 'E';
  }
  static std::string integer(const TemplateArg &A) {
    unsigned Unused = 64 - A.Ty->getIntegerWidth();
    return A.Ty->isSignedInteger()
               ? std::to_string(int64_t(A.Value << Unused) >> Unused)
               : std::to_string(A.Value);
  }

  /// The function a class is declared in, or null.
  static const FunctionDecl *functionAround(const RecordDecl *R) {
    if (const ClosureInfo *C = R->getClosure())
      return C->Enclosing;
    const LocalClassInfo *L = R->getParentClass() ? nullptr : R->getLocal();
    return L ? L->Enclosing : nullptr;
  }

  /// A name in class Class (or none) of module Mod: Name writes the last
  /// part, Quals are those of a member function.
  void entity(const RecordDecl *Class, const ModuleDecl *Mod,
              llvm::StringRef Quals, llvm::function_ref<void()> Name) {
    llvm::SmallVector<const RecordDecl *, 4> Around;
    for (const RecordDecl *R = Class; R; R = R->getParentClass()) {
      Around.push_back(R);
      if (R->getClosure())
        break;
    }
    const FunctionDecl *In =
        Around.empty() ? nullptr : functionAround(Around.back());
    if (In) {
      Out += 'Z';
      function(In);
      Out += 'E';
    } else if (Class) {
      Mod = Class->getNamingModule();
    }
    bool InModule = !In && Mod && !Mod->isRoot();
    if (Around.empty() && !InModule)
      return Name();
    Out += ("N" + Quals).str();
    if (InModule)
      for (llvm::StringRef Rest = Mod->getNamespace(); !Rest.empty();) {
        auto [Part, Tail] = Rest.split("::");
        source(Part);
        Rest = Tail;
      }
    for (const RecordDecl *R : llvm::reverse(Around))
      ownName(R);
    Name();
    Out += 'E';
  }

  void ownName(const RecordDecl *R) {
    if (R->getClosure()) {
      const FunctionDecl *Call = nullptr;
      for (const FunctionDecl *M : R->getMethods())
        if (M->isOperator() && M->getOperatorSpelling() == "()")
          Call = M;
      Out += "Ul";
      // Of a generic lambda, "auto" for each parameter.
      if (Call)
        parameters(Call);
      else
        Out += 'z';
      Out += "E_";
      return;
    }
    if (R->isAnonymous()) {
      Out += "Ut_";
      return;
    }
    source(R->getName());
    templateArgs(R);
  }

  void type(QualType T) {
    if (T->isArray()) {
      Out += "A" + std::to_string(T->getArraySize()) + "_";
      return type(T->getElementType());
    }
    if (T.isConst())
      Out += 'K';
    if (const auto *F = llvm::dyn_cast<FunctionType>(T.getType())) {
      Out += 'F';
      type(F->getReturnType());
      for (QualType P : F->getParams())
        type(P);
      if (F->isVariadic())
        Out += 'z';
      else if (F->getParams().empty())
        Out += 'v';
      Out += 'E';
      return;
    }
    if (T->isReference()) {
      Out += T->isRValueReference() ? 'O' : 'R';
      return type(T->getReferent());
    }
    if (T->isPointer()) {
      Out += 'P';
      return type(T->getPointee());
    }
    if (T->isRecord()) {
      const RecordDecl *R = T->getRecordDecl();
      // The class itself is the last of the classes around nothing.
      const FunctionDecl *In = functionAround(R);
      if (In) {
        Out += 'Z';
        function(In);
        Out += 'E';
        return ownName(R);
      }
      return entity(R->getClosure() ? nullptr : R->getParentClass(),
                    R->getNamingModule(), "", [&] { ownName(R); });
    }
    if (T->isEnum()) {
      const EnumDecl *E = T->getEnumDecl();
      if (const FunctionDecl *In = E->getLocalFunction()) {
        Out += 'Z';
        function(In);
        Out += 'E';
        return source(E->getName());
      }
      return entity(E->getParentClass(), E->getModule(), "",
                    [&] { source(E->getName()); });
    }
    if (T->isVoid())
      Out += 'v';
    else if (T->isBool())
      Out += 'b';
    else if (T->isChar())
      Out += 'c';
    else if (T->isNullPtr())
      Out += "Dn";
    else if (T->isFloating())
      Out += T->isBuiltin(BuiltinTypeKind::Float) ? 'f' : 'd';
    else
      vendor(toString(T.withoutConst()));
  }
};

} // namespace

std::string kern::getDebugName(const FunctionDecl *F) {
  if (F->isExternC() || F->isMain())
    return "";
  Writer W;
  W.Out = "_Z";
  W.function(F);
#ifndef NDEBUG
  char *Read = llvm::itaniumDemangle(W.Out);
  if (!Read)
    llvm::report_fatal_error(llvm::Twine("kernc: no demangler reads '") +
                             W.Out + "'");
  std::free(Read);
#endif
  return W.Out;
}
