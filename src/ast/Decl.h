#ifndef KERN_AST_DECL_H
#define KERN_AST_DECL_H

#include "ast/Type.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/SMLoc.h"
#include <cstdint>

namespace kern {

class CompoundStmt;
class Expr;
class TypeRepr;

/// Base class of everything that introduces a name.
class Decl {
public:
  enum Kind : uint8_t { K_Function, K_Param, K_Var };

  Kind getKind() const { return TheKind; }
  llvm::SMRange getRange() const { return Range; }
  llvm::SMLoc getLoc() const { return Range.Start; }

  /// Empty for an unnamed parameter.
  llvm::StringRef getName() const { return Name; }
  llvm::SMLoc getNameLoc() const { return NameLoc; }

protected:
  Decl(Kind K, llvm::StringRef Name, llvm::SMLoc NameLoc, llvm::SMRange Range)
      : TheKind(K), Range(Range), Name(Name), NameLoc(NameLoc) {}

private:
  Kind TheKind;
  llvm::SMRange Range;
  llvm::StringRef Name;
  llvm::SMLoc NameLoc;
};

class ParamDecl : public Decl {
public:
  ParamDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
            llvm::SMRange Range)
      : Decl(K_Param, Name, NameLoc, Range), Type(Type) {}
  TypeRepr *getTypeRepr() const { return Type; }
  /// The resolved type. Set by semantic analysis.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  static bool classof(const Decl *D) { return D->getKind() == K_Param; }

private:
  TypeRepr *Type;
  QualType Ty;
};

/// A variable, local or at namespace scope.
class VarDecl : public Decl {
public:
  /// The three ways to write an initializer (spec §3.2).
  enum class InitStyle : uint8_t {
    None,   // T x;
    Copy,   // T x = expr;
    Direct, // T x{args...};
  };

  VarDecl(TypeRepr *Type, llvm::StringRef Name, llvm::SMLoc NameLoc,
          InitStyle Style, llvm::MutableArrayRef<Expr *> InitArgs,
          bool IsConstexpr,
          llvm::SMRange Range)
      : Decl(K_Var, Name, NameLoc, Range), Type(Type), InitArgs(InitArgs),
        Style(Style), IsConstexpr(IsConstexpr) {}

  TypeRepr *getTypeRepr() const { return Type; }
  /// The resolved type; for "auto", the deduced one. Set by semantic
  /// analysis, and null if the declaration is ill-formed.
  QualType getType() const { return Ty; }
  void setType(QualType T) { Ty = T; }
  InitStyle getInitStyle() const { return Style; }
  /// One expression for Copy, any number for Direct, none for None.
  llvm::ArrayRef<Expr *> getInitArgs() const { return InitArgs; }
  void setInitArg(unsigned I, Expr *E) { InitArgs[I] = E; }
  bool isConstexpr() const { return IsConstexpr; }
  static bool classof(const Decl *D) { return D->getKind() == K_Var; }

private:
  TypeRepr *Type;
  QualType Ty;
  llvm::MutableArrayRef<Expr *> InitArgs;
  InitStyle Style;
  bool IsConstexpr;
};

class FunctionDecl : public Decl {
public:
  FunctionDecl(TypeRepr *ReturnType, llvm::StringRef Name, llvm::SMLoc NameLoc,
               llvm::ArrayRef<ParamDecl *> Params, CompoundStmt *Body,
               bool IsExternC, bool IsVariadic, llvm::SMRange Range)
      : Decl(K_Function, Name, NameLoc, Range), ReturnType(ReturnType),
        Params(Params), Body(Body), IsExternC(IsExternC),
        IsVariadic(IsVariadic) {}

  TypeRepr *getReturnTypeRepr() const { return ReturnType; }
  /// The resolved return type. Set by semantic analysis.
  QualType getReturnType() const { return ReturnTy; }
  void setReturnType(QualType T) { ReturnTy = T; }
  llvm::ArrayRef<ParamDecl *> getParams() const { return Params; }
  /// Null for a declaration without a definition.
  CompoundStmt *getBody() const { return Body; }
  bool isExternC() const { return IsExternC; }
  /// Whether the parameter list ends in "...".
  bool isVariadic() const { return IsVariadic; }
  static bool classof(const Decl *D) { return D->getKind() == K_Function; }

private:
  TypeRepr *ReturnType;
  QualType ReturnTy;
  llvm::ArrayRef<ParamDecl *> Params;
  CompoundStmt *Body;
  bool IsExternC;
  bool IsVariadic;
};

/// The root of the tree: everything declared in one source file.
class TranslationUnit {
public:
  explicit TranslationUnit(llvm::ArrayRef<Decl *> Decls) : Decls(Decls) {}
  llvm::ArrayRef<Decl *> getDecls() const { return Decls; }

private:
  llvm::ArrayRef<Decl *> Decls;
};

} // namespace kern

#endif
