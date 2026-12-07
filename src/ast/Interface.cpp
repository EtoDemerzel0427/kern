#include "ast/Interface.h"

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/Casting.h"
#include <algorithm>

using namespace kern;
using llvm::dyn_cast;
using llvm::isa;

namespace {

llvm::StringRef textOf(llvm::SMLoc Start, llvm::SMLoc End) {
  return llvm::StringRef(Start.getPointer(), End.getPointer() - Start.getPointer());
}

/// Appends Text with every run of white space turned into one space, so
/// that re-indenting a declaration does not change the interface.
void appendCollapsed(llvm::StringRef Text, std::string &Out) {
  bool Space = false;
  for (char C : Text) {
    if (llvm::isSpace(C)) {
      Space = true;
      continue;
    }
    if (Space && !Out.empty() && Out.back() != '\n')
      Out += ' ';
    Space = false;
    Out += C;
  }
}

/// Whether an initializer means the same in every module: a literal,
/// possibly negated or converted. Anything else can name functions and
/// classes of its module.
bool isSelfContained(const Expr *E) {
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E))
    return isSelfContained(Cast->getOperand());
  if (const auto *Unary = dyn_cast<UnaryExpr>(E))
    return !Unary->getOperator() && isSelfContained(Unary->getOperand());
  if (const auto *Paren = dyn_cast<ParenExpr>(E))
    return isSelfContained(Paren->getInner());
  return isa<IntegerLiteral>(E) || isa<FloatLiteral>(E) ||
         isa<BoolLiteral>(E) || isa<CharLiteral>(E) ||
         isa<StringLiteral>(E) || isa<NullptrLiteral>(E);
}

class InterfaceWriter {
public:
  InterfaceWriter(const ModuleDecl &M,
                  llvm::SmallVectorImpl<const ModuleDecl *> &Uses)
      : M(M), Uses(Uses) {}

  std::string run() {
    for (const TranslationUnit *TU : M.getFiles())
      for (const Decl *D : TU->getDecls()) {
        if (const auto *T = dyn_cast<TemplateDecl>(D)) {
          // A template is instantiated, and its code generated, in the
          // modules that use it. So its whole text is interface, bodies
          // included, and so is everything those bodies may name.
          if (T->isExported())
            Everything = true;
        } else if (const auto *R = dyn_cast<RecordDecl>(D)) {
          if (R->isExported())
            addRecord(R);
        } else if (const auto *F = dyn_cast<FunctionDecl>(D)) {
          if (F->getQualifier().empty() && F->getCanonical()->isExported())
            addFunction(F);
        }
      }

    // A default member initializer that is not a literal is evaluated in
    // the importing module, where it may call any function of this one and
    // create objects of any of its classes. The same goes for the body of
    // an exported template. Working out which names they use would mean
    // walking the code; until that is worth it, every declaration of the
    // module counts as part of the interface.
    if (Everything)
      for (const TranslationUnit *TU : M.getFiles())
        for (const Decl *D : TU->getDecls()) {
          if (const auto *R = dyn_cast<RecordDecl>(D)) {
            addRecord(R);
          } else if (const auto *F = dyn_cast<FunctionDecl>(D)) {
            if (F->getQualifier().empty())
              addFunction(F);
          } else if (const auto *T = dyn_cast<TemplateDecl>(D)) {
            Text += T->isExported() ? "export " : "module ";
            appendCollapsed(textOf(T->getRange().Start, T->getRange().End),
                            Text);
            Text += '\n';
          }
        }
    return std::move(Text);
  }

private:
  void addType(QualType T) {
    while (T) {
      if (T->isReference())
        T = T->getReferent();
      else if (T->isPointer())
        T = T->getPointee();
      else
        break;
    }
    if (T && T->isRecord())
      addRecord(T->getRecordDecl());
  }

  void addSignatureTypes(const FunctionDecl *F) {
    addType(F->getReturnType());
    for (const ParamDecl *P : F->getParams())
      addType(P->getType());
  }

  /// The declaration up to its body. For a constructor that includes the
  /// member initializer list, which is more than a caller depends on.
  void appendSignature(const FunctionDecl *F) {
    llvm::SMRange Range = F->getRange();
    appendCollapsed(textOf(Range.Start, F->getBody()
                                            ? F->getBody()->getRange().Start
                                            : Range.End),
                    Text);
  }

  void addFunction(const FunctionDecl *F) {
    if (!Seen.insert(F).second)
      return;
    Text += F->getCanonical()->isExported() ? "export " : "module ";
    appendSignature(F);
    Text += '\n';
    addSignatureTypes(F);
  }

  void addRecord(const RecordDecl *R) {
    if (!Seen.insert(R).second)
      return;
    // "vector<Point>": the layout depends on Point as well as on vector.
    for (QualType Arg : R->getTemplateArgs())
      addType(Arg);
    if (R->getModule() != &M) {
      if (R->getModule() &&
          std::find(Uses.begin(), Uses.end(), R->getModule()) == Uses.end())
        Uses.push_back(R->getModule());
      return;
    }
    // An instantiation is described by its template, which is listed
    // whole, and by its arguments.
    if (R->getTemplate()) {
      Everything = true;
      return;
    }

    // The source text of the class with the bodies of the member functions
    // defined in it cut out.
    llvm::SmallVector<const FunctionDecl *, 16> Members;
    Members.append(R->getConstructors().begin(), R->getConstructors().end());
    if (const FunctionDecl *Dtor = R->getDestructor())
      Members.push_back(Dtor);
    Members.append(R->getMethods().begin(), R->getMethods().end());
    llvm::SmallVector<llvm::SMRange, 16> Bodies;
    for (const FunctionDecl *F : Members)
      if (F->getBody())
        Bodies.push_back(F->getBody()->getRange());
    std::sort(Bodies.begin(), Bodies.end(),
              [](llvm::SMRange A, llvm::SMRange B) {
                return A.Start.getPointer() < B.Start.getPointer();
              });

    Text += R->isExported() ? "export " : "module ";
    llvm::SMLoc At = R->getRange().Start;
    for (llvm::SMRange Body : Bodies) {
      appendCollapsed(textOf(At, Body.Start), Text);
      Text += ';';
      At = Body.End;
    }
    appendCollapsed(textOf(At, R->getRange().End), Text);
    Text += '\n';

    for (const FieldDecl *Field : R->getFields()) {
      addType(Field->getType());
      if (const Expr *Init = Field->getDefaultInit())
        Everything |= !isSelfContained(Init);
    }
    for (const FunctionDecl *F : Members)
      addSignatureTypes(F);
  }

  const ModuleDecl &M;
  llvm::SmallVectorImpl<const ModuleDecl *> &Uses;
  llvm::SmallPtrSet<const Decl *, 32> Seen;
  std::string Text;
  bool Everything = false;
};

} // namespace

std::string
kern::getInterfaceText(const ModuleDecl &M,
                       llvm::SmallVectorImpl<const ModuleDecl *> &Uses) {
  return InterfaceWriter(M, Uses).run();
}
