#include "ast/Mangle.h"

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Type.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/Casting.h"
#include <cassert>

using namespace kern;
using llvm::cast;

namespace {

/// Appends a module's part of a symbol name, N <part>* _ : net.http is
/// N3net4http_. The root module has none.
void mangleModule(const ModuleDecl *Mod, std::string &Out) {
  if (!Mod || Mod->isRoot())
    return;
  Out += 'N';
  for (llvm::StringRef Rest = Mod->getNamespace(); !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    Out += (llvm::Twine(Part.size()) + Part).str();
    Rest = Tail;
  }
  Out += '_';
}

void mangleType(QualType T, std::string &Out);
void mangleTemplateArg(const TemplateArg &Arg, std::string &Out);

/// The name of a class or function is <length><identifier>. An
/// instantiation of a template has its arguments behind it, between I and
/// E: vector<int32_t> is 6vectorIi32E. A value is L, its type, the number
/// (n in front of a negative one) and E: buffer<int32_t, 4> is
/// 6bufferIi32Luz4EE. A value of an enum is the number it is stored as,
/// after the enum's name; any other value is as TemplateValue.cpp writes
/// it. The arguments of a parameter pack stand
/// between J and E: print<int32_t, bool> of "template<typename T,
/// typename... Ts>" is 5printIi32JbEE, which keeps it apart from the
/// same arguments given to "template<typename T, typename U>".
void mangleTemplateArgs(const Decl *D, std::string &Out) {
  if (!D->getTemplate())
    return;
  Out += 'I';
  llvm::ArrayRef<TemplateParam> Params = D->getTemplate()->getParams();
  // Each pack between J and E, wherever it is among the parameters;
  // the length an instance keeps in front of one is not mangled.
  auto ByParam = argsByParam(Params, D->getTemplateArgs());
  for (size_t I = 0; I != Params.size(); ++I) {
    if (Params[I].IsPack)
      Out += 'J';
    for (const TemplateArg &Arg : ByParam[I])
      mangleTemplateArg(Arg, Out);
    if (Params[I].IsPack)
      Out += 'E';
  }
  Out += 'E';
}

void mangleTemplateArg(const TemplateArg &Arg, std::string &Out) {
  if (!Arg.IsValue) {
    mangleType(Arg.Ty, Out);
    return;
  }
  Out += 'L';
  mangleType(Arg.Ty, Out);
  if (Arg.Other) {
    Out += (Arg.Other->Mangled + "E").str();
    return;
  }
  QualType Stored = getRepresentation(Arg.Ty);
  std::string Number =
      Stored->isSignedInteger()
          ? std::to_string(
                llvm::SignExtend64(Arg.Value, Stored->getIntegerWidth()))
          : std::to_string(Arg.Value);
  if (Number[0] == '-')
    Number[0] = 'n';
  Out += Number + 'E';
}

void mangleName(const Decl *D, std::string &Out) {
  // The closure type of a lambda: Z, the symbol of the function the
  // lambda is written in with its length in front, E, the lambda's number
  // in that function, '_', as for an enum declared in a function. Outside
  // every function, the symbol of the variable instead, as the Itanium
  // C++ ABI does; a lambda in a static_assert is never in the program.
  if (const auto *R = llvm::dyn_cast<RecordDecl>(D))
    if (const ClosureInfo *C = R->getClosure()) {
      std::string Symbol = C->Enclosing  ? getSymbolName(C->Enclosing)
                           : C->Variable ? getSymbolName(C->Variable)
                                         : std::string("static_assert");
      Out += ("Z" + llvm::Twine(Symbol.size()) + Symbol + "E" +
              llvm::Twine(C->Lambda->getIndex()) + "_")
                 .str();
      // One made for an element of a pack: which.
      for (unsigned Element : C->Elements)
        Out += std::to_string(Element) + "_";
    }
  // A class declared in a function: the same with its number there.
  if (const auto *R = llvm::dyn_cast<RecordDecl>(D); R && !R->getParentClass())
    if (const LocalClassInfo *L = R->getLocal()) {
      std::string Symbol = getSymbolName(L->Enclosing);
      Out += ("Z" + llvm::Twine(Symbol.size()) + Symbol + "E" +
              llvm::Twine(L->Index) + "_")
                 .str();
    }
  // A union without a name: U and which one it is in its class.
  if (const auto *R = llvm::dyn_cast<RecordDecl>(D); R && R->isAnonymous()) {
    llvm::ArrayRef<RecordDecl *> All = R->getParentClass()
                                           ? R->getParentClass()->getNested()
                                           : llvm::ArrayRef<RecordDecl *>();
    Out += ("U" + llvm::Twine(llvm::find(All, R) - All.begin()) + "_").str();
    return;
  }
  Out += (llvm::Twine(D->getName().size()) + D->getName()).str();
  mangleTemplateArgs(D, Out);
}

/// A class and the classes it is declared inside, the outermost first:
/// "5Outer5Inner". No member of Outer can be called Inner besides the
/// class, so this is not the name of a member function of Outer.
void mangleClassPath(const RecordDecl *R, std::string &Out) {
  if (const RecordDecl *Parent = R->getParentClass())
    mangleClassPath(Parent, Out);
  mangleName(R, Out);
}

/// Appends the encoding of a parameter type to a symbol name.
void mangleType(QualType T, std::string &Out) {
  // "T[N]": A, N, '_' and T, which holds the const of the elements.
  if (T->isArray()) {
    Out += ("A" + llvm::Twine(T->getArraySize()) + "_").str();
    mangleType(T->getElementType(), Out);
    return;
  }
  if (T.isConst())
    Out += 'k';
  // F, the return type, '.' and a parameter type for each parameter, z
  // for "...", E: "int32_t(*)(int32_t)" is pFi32.i32E.
  if (const auto *F = llvm::dyn_cast<FunctionType>(T.getType())) {
    Out += 'F';
    mangleType(F->getReturnType(), Out);
    for (QualType P : F->getParams()) {
      Out += '.';
      mangleType(P, Out);
    }
    if (F->isVariadic())
      Out += 'z';
    Out += 'E';
    return;
  }
  if (T->isReference()) {
    Out += T->isRValueReference() ? 'x' : 'r';
    mangleType(T->getReferent(), Out);
  } else if (T->isPointer()) {
    Out += 'p';
    mangleType(T->getPointee(), Out);
  } else if (T->isRecord()) {
    // Two modules may each have a class of this name, and a function can
    // be overloaded on them, so the module is part of the encoding.
    // One declared inside a class: M and that class, as for an enum.
    if (const RecordDecl *Parent = T->getRecordDecl()->getParentClass()) {
      Out += 'M';
      mangleType(Parent->getType(), Out);
    } else {
      mangleModule(T->getRecordDecl()->getNamingModule(), Out);
    }
    mangleName(T->getRecordDecl(), Out);
  } else if (T->isEnum()) {
    // The enum, not the integers it is stored as: f(Color) and
    // f(uint8_t) are two functions.
    const EnumDecl *E = T->getEnumDecl();
    if (const FunctionDecl *F = E->getLocalFunction()) {
      // One declared inside a function: Z, the function's symbol with
      // its length in front, E, the enum's number in the function, '_'.
      std::string Symbol = getSymbolName(F);
      Out += ("Z" + llvm::Twine(Symbol.size()) + Symbol + "E" +
              llvm::Twine(E->getLocalIndex()) + "_")
                 .str();
    } else if (const RecordDecl *Parent = E->getParentClass()) {
      // One declared inside a class: M and the class. Without the M,
      // f(Token::Kind) and f(Token, Kind) would be one symbol.
      Out += 'M';
      mangleType(Parent->getType(), Out);
    } else {
      mangleModule(E->getModule(), Out);
    }
    mangleName(E, Out);
  } else {
    static const char *const Codes[] = {
        "v",   "b",   "c",   "i8",  "i16", "i32", "i64", "u8", "u16",
        "u32", "u64", "uz",  "iz",  "f32", "f64", "a",   "n"};
    Out += Codes[static_cast<unsigned>(
        cast<BuiltinType>(T.getType())->getBuiltinKind())];
  }
}

/// The name the linker sees. extern "C" functions and main keep their name.
/// Everything else is mangled, for two reasons: a Kern function called
/// "abs" or "exit" must not collide with the C library, and overloaded
/// functions need different symbols.
///
///   _K <module>? <class>? <name> <param>*
///   <module> is N <length><part>... _ and is left out for the root module
///   <name> is <length><identifier>, C, D, or o<code> for an operator
///
///   class   length + name                      3Vec
///   name    length + name, or C for a constructor, D for the destructor,
///           plus K for a const member function  3dot  C  D  3getK
///   param   '.' + type                          .i32  .rk3Vec  .pkc
///   type    k = const, r = T&, x = T&&, p = pointer, then a built-in code
///           or <module>? length + class name
///
/// So "int32_t Vec::dot(const Vec&) const" is _K3Vec3dotK.rk3Vec. The
/// declaration in a class and a definition outside it have the same
/// parent, name and parameters, and therefore the same symbol.
} // namespace

// An operator's spelling cannot appear in a symbol, so each operator has
// a two-letter code, the one the Itanium C++ ABI uses, after an 'o'. A
// plain name starts with its length, so the two cannot be confused.
llvm::StringRef kern::getOperatorCode(llvm::StringRef Spelling) {
  const char *Code = llvm::StringSwitch<const char *>(Spelling)
                         .Case("+", "pl").Case("-", "mi").Case("*", "ml")
                         .Case("/", "dv").Case("%", "rm").Case("&", "an")
                         .Case("|", "or").Case("^", "eo").Case("<<", "ls")
                         .Case(">>", "rs").Case("==", "eq").Case("=", "aS")
                         .Case("+=", "pL").Case("-=", "mI").Case("*=", "mL")
                         .Case("/=", "dV").Case("%=", "rM").Case("&=", "aN")
                         .Case("|=", "oR").Case("^=", "eO").Case("<<=", "lS")
                         .Case(">>=", "rS").Case("!", "nt").Case("~", "co")
                         .Case("[]", "ix").Case("()", "cl").Case("++", "pp").Case("--", "mm")
                         .Case("->", "pt").Case("<=>", "ss")
                         .Default(nullptr);
  assert(Code && "the parser accepted an operator without a code");
  return Code;
}

/// The name of a class's LLVM struct type: "Point", or "geom.Point" for a
/// class of module geom.
std::string kern::getStructName(const RecordDecl *R) {
  std::string Name = R->getQualifiedName();
  // "geom::Point" reads as "geom.Point" in LLVM IR, which needs no quotes.
  for (size_t At; (At = Name.find("::")) != std::string::npos;)
    Name.replace(At, 2, ".");
  return Name;
}

std::string kern::getClassSymbol(const RecordDecl *R) {
  std::string Name;
  mangleModule(R->getNamingModule(), Name);
  mangleClassPath(R, Name);
  return Name;
}

std::string kern::getTypeSymbol(QualType T) {
  std::string Out;
  mangleType(T, Out);
  return Out;
}

std::string kern::getSymbolName(const VarDecl *V) {
  // A name at namespace scope is a class, a constant or functions, never
  // two of them, and a function's symbol goes on with its parameters.
  std::string Name = "_K";
  // "static constexpr int32_t N" of a class: after the class.
  if (const RecordDecl *R = V->getParentClass()) {
    mangleModule(R->getNamingModule(), Name);
    mangleClassPath(R, Name);
  } else {
    mangleModule(V->getModule(), Name);
  }
  Name += (llvm::Twine(V->getName().size()) + V->getName() +
           (V->isConstinit() ? ".var" : ".const"))
              .str();
  return Name;
}

std::string kern::getExitSymbol(const ModuleDecl *M) {
  std::string Name = "_K";
  mangleModule(M, Name);
  return Name + ".exit";
}

std::string kern::getSymbolName(const StaticLocalRef &S) {
  // As for an enum declared in a function: Z, the function's symbol with
  // its length in front, E, the variable's number in the function, '_',
  // the name. Each function made from a template has its own.
  std::string Symbol = getSymbolName(S.Owner);
  return ("_KZ" + llvm::Twine(Symbol.size()) + Symbol + "E" +
          llvm::Twine(S.Var->getIndex()) + "_" +
          llvm::Twine(S.Var->getName().size()) + S.Var->getName())
      .str();
}

std::string kern::getSymbolName(const FunctionDecl *F) {
  if (F->isExternC() || F->isMain())
    return F->getName().str();
  std::string Name = "_K";
  mangleModule(F->getOwningModule(), Name);
  if (const RecordDecl *R = F->getParent())
    mangleClassPath(R, Name);
  // A friend defined in the class is not a member: "friend void f(P)" and
  // "static void f(P)" of P are two functions.
  if (F->isFriend())
    Name += 'F';
  if (const FunctionDecl *From = F->getInheritedFrom()) {
    // "using B::B;": the constructor of this class that hands its arguments
    // to that one of B.
    Name += "Ci";
    mangleModule(From->getOwningModule(), Name);
    mangleClassPath(From->getParent(), Name);
    mangleTemplateArgs(From, Name);
  } else if (F->isConstructor()) {
    // One made from a constructor template is another constructor than
    // one written out with the same parameters.
    Name += 'C';
    mangleTemplateArgs(F, Name);
  } else if (F->isDestructor())
    Name += 'D';
  else if (F->isConversion()) {
    // "operator T()": cv and the type, as in the Itanium C++ ABI.
    Name += "ocv";
    mangleType(F->getReturnType(), Name);
    mangleTemplateArgs(F, Name);
  } else if (F->isOperator()) {
    // One made from a template is another function than one written out
    // with the same parameters.
    Name += 'o';
    Name += getOperatorCode(F->getOperatorSpelling());
    mangleTemplateArgs(F, Name);
  }
  else
    mangleName(F, Name);
  if (F->isExplicitObject())
    Name += 'H';
  if (F->isConst())
    Name += 'K';
  if (F->getRefQualifier() == FunctionDecl::RefQualifier::LValue)
    Name += 'R';
  else if (F->getRefQualifier() == FunctionDecl::RefQualifier::RValue)
    Name += 'O';
  for (const ParamDecl *P : F->getParams()) {
    Name += '.';
    // "T&&" that became "X&" because T stands for "X&" (reference
    // collapsing) is marked: "f(T&&)" and "f(const T&)" are two templates
    // that would otherwise both have an instance "f<X&>(X&)".
    const auto *Written =
        llvm::dyn_cast_if_present<ReferenceTypeRepr>(P->getTypeRepr());
    if (Written && Written->isRValue() && P->getType()->isReference() &&
        !P->getType()->isRValueReference())
      Name += 'x';
    mangleType(P->getType().withoutConst(), Name);
  }
  return Name;
}
