//===--- TemplateShape.h - Types written in templates, compared --*- C++ -*-===//
//
// Templates are compared before any of them is instantiated: whether two
// declarations are one template, which of two is more specialized, whether
// two requires-clauses are the same. What is compared is what the
// templates say, not how they are written:
//
//   - a template parameter is its position, whatever it is called;
//   - a name is the declaration it means, and an alias is what it stands
//     for, alias templates included;
//   - an expression is its tokens, with the parameters in it replaced by
//     what they stand for, as C++ compares expressions in declarations
//     ([temp.over.link]/5).
//
// A Shape is interned: two that say the same are the same object.
//
//===----------------------------------------------------------------------===//

#ifndef KERN_SEMA_TEMPLATESHAPE_H
#define KERN_SEMA_TEMPLATESHAPE_H

#include "ast/Type.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace kern {

class Decl;
class DiagnosticEngine;
class Expr;
class ModuleDecl;
class RecordDecl;
class NamedTypeRepr;
class TemplateDecl;
class TranslationUnit;
class TypeRepr;

struct Shape {
  enum Kind : uint8_t {
    /// A parameter of the template: Index is its position, Flag says it
    /// is a value, of the type Kids[0].
    Param,
    /// Index is the BuiltinTypeKind.
    Builtin,
    /// A class, enum or class template: D, with template arguments in Kids
    /// if Flag.
    Named,
    /// A name that means nothing where it is written, or a member of a
    /// class that is not looked into: Text, with arguments as for Named.
    Unresolved,
    /// "T::Kind": Kids[0] is T, Text the name, then arguments as above.
    Member,
    Pointer,
    /// Flag for "&&".
    Reference,
    /// Kids[0] is the return type, then the parameters; Flag for "...".
    Function,
    /// "Ts...": Kids[0] is the pattern, Packs the parameters it expands.
    PackExpansion,
    /// "Ts...[I]": Kids[0] is the pack, Kids[1] the index.
    PackIndex,
    /// "decltype(e)": Text is e. Flag for "decltype(auto)".
    Decltype,
    /// A value other than a parameter on its own: Text is its tokens.
    Value
  };

  Kind K = Builtin;
  /// Const at the top: "const T", "T* const".
  bool Const = false;
  bool Flag = false;
  unsigned Index = 0;
  const Decl *D = nullptr;
  std::string Text;
  /// For PackExpansion, see there. For Value and Decltype: the parameters
  /// that Text names.
  llvm::SmallVector<unsigned, 2> Packs;
  llvm::SmallVector<const Shape *, 2> Kids;

  /// A value, as opposed to a type.
  bool isValue() const { return K == Value || (K == Param && Flag); }
};

class ShapeBuilder {
public:
  /// What a name stands for: one shape, or, for the pack of an alias
  /// template being written out, the arguments given for it.
  struct Binding {
    llvm::SmallVector<const Shape *, 1> Shapes;
    bool Pack = false;
  };
  using Env = llvm::StringMap<Binding>;
  /// What a name written in Mod and File refers to there; null if
  /// nothing.
  using FindFn = std::function<const Decl *(
      const NamedTypeRepr *, const ModuleDecl *, TranslationUnit *)>;

  ShapeBuilder(DiagnosticEngine &Diags, FindFn Find)
      : Diags(Diags), Find(std::move(Find)) {}

  /// The parameters of T, each standing for its position.
  const Env &paramsOf(const TemplateDecl *T);
  /// T is written in another class to name a member template of C, whose
  /// member types can be named in it first ([class.friend]/9).
  void namesMemberOf(const TemplateDecl *T, const RecordDecl *C) {
    MemberOf[T] = C;
  }
  /// A type written in template T.
  const Shape *of(const TypeRepr *R, const TemplateDecl *T);
  /// A type written in module Mod and file File, its names standing for
  /// what Names says.
  const Shape *of(const TypeRepr *R, const Env &Names, const ModuleDecl *Mod,
                  TranslationUnit *File);
  /// A type that is known.
  const Shape *of(QualType T);
  /// The tokens of an expression, the names Names knows replaced by what
  /// they stand for.
  std::string tokens(const Expr *E, const Env &Names);
  /// Whether two requires-clauses say the same: the same conditions joined
  /// by the same '&&' and '||'. Parentheses around a condition, or around
  /// a group of them, do not count.
  bool sameConstraint(const Expr *A, const Env &AEnv, const Expr *B,
                      const Env &BEnv);
  /// S, with const at the top or without it.
  const Shape *withConst(const Shape *S, bool Const);
  /// A short text that only this shape has, for keys.
  static std::string keyOf(const Shape *S);
  /// Adds the parameters S is made of, by position.
  static void addParams(const Shape *S, llvm::SmallVectorImpl<unsigned> &Out);

  /// The one shape that is like S.
  const Shape *intern(Shape S);

private:
  const Shape *named(const NamedTypeRepr *N, const Env &Names,
                     const ModuleDecl *Mod, TranslationUnit *File);
  const Shape *value(const Expr *V, const Env &Names);
  /// S says what the expression E says.
  void setText(Shape &S, const Expr *E, const Env &Names);
  /// The type that is the member Name of R, written out if it is an alias;
  /// null if R declares none.
  const Shape *memberType(const RecordDecl *R, llvm::StringRef Name,
                          const ModuleDecl *Mod, TranslationUnit *File);
  void list(llvm::ArrayRef<TypeRepr *> Written, const Env &Names,
            const ModuleDecl *Mod, TranslationUnit *File,
            llvm::SmallVectorImpl<const Shape *> &Out);
  const Shape *failed();

  DiagnosticEngine &Diags;
  FindFn Find;
  std::unordered_map<std::string, std::unique_ptr<Shape>> Interned;
  llvm::DenseMap<const TemplateDecl *, std::unique_ptr<Env>> Params;
  llvm::DenseMap<std::pair<const TypeRepr *, const TemplateDecl *>,
                 const Shape *>
      Written;
  /// The tokens of each expression: whether a token is a name, and its
  /// text.
  llvm::DenseMap<const Expr *, std::vector<std::pair<bool, std::string>>>
      Tokens;
  /// The pack of an alias template was used other than as "Ts..." among
  /// template arguments: the alias cannot be written out.
  bool Failed = false;
  /// The class that what is being written out is in: its member types can
  /// be named there.
  const RecordDecl *Within = nullptr;
  /// For what namesMemberOf says: the class to look in before.
  const RecordDecl *First = nullptr;
  llvm::DenseMap<const TemplateDecl *, const RecordDecl *> MemberOf;
  /// How many aliases are being written out inside one another.
  unsigned Depth = 0;
};

} // namespace kern

#endif
