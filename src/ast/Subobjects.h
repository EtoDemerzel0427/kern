#ifndef KERN_AST_SUBOBJECTS_H
#define KERN_AST_SUBOBJECTS_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"

#include "ast/Type.h"

namespace kern {

class FieldDecl;
class FunctionDecl;
class RecordDecl;

/// The objects inside a complete object of a class, as C++ has them
/// (spec §5.7): the object itself, each of its bases at every depth, and
/// each virtual base once, however many classes name it. A class that is
/// a non-virtual base twice ("struct D : B, C" with B and C both derived
/// from A) is two nodes.
///
/// Node 0 is the object. The non-virtual bases follow, depth first in the
/// order they are written; then each virtual base (in the order
/// RecordDecl::getVirtualBases gives) with its own non-virtual bases.
class SubobjectGraph {
public:
  struct Node {
    const RecordDecl *Class = nullptr;
    /// The node this one is a non-virtual base of; -1 for the object
    /// itself and for a virtual base.
    int Parent = -1;
    /// The base member of the parent's class that holds it; null for the
    /// object and for a virtual base.
    const FieldDecl *Via = nullptr;
    bool Virtual = false;
    /// Whether the node has a pointer to a table of its own, rather than
    /// sharing that of the class it is the primary base of (one that is
    /// not virtual: a virtual primary base shares it in some objects only,
    /// so it counts as having its own; see tableNode).
    bool OwnVPtr = false;
    /// For each base member of Class, in order: the node it is (-1 for
    /// one not resolved).
    llvm::SmallVector<int, 2> Bases;
  };

  explicit SubobjectGraph(const RecordDecl *R);

  llvm::ArrayRef<Node> nodes() const { return Nodes; }
  const Node &operator[](int I) const { return Nodes[I]; }
  int size() const { return int(Nodes.size()); }
  const RecordDecl *getClass() const { return Nodes[0].Class; }

  /// Whether S is A or a base of it, at any depth.
  bool contains(int A, int S) const;
  /// The nodes of class C, in order.
  void nodesOf(const RecordDecl *C, llvm::SmallVectorImpl<int> &Out) const;
  /// The node of virtual base V; -1 if V is not one.
  int virtualBase(const RecordDecl *V) const;
  /// Where node N is in an object of the graph's class (RecordLayout).
  uint64_t offset(int N) const;
  /// The node of class C reached from N through primary bases only, a
  /// virtual one too (N itself if it is of class C); -1 if there is none.
  int primaryDescendant(int N, const RecordDecl *C) const;
  /// The node of the primary base of N's class, a virtual one too; -1 for
  /// none.
  int primaryBaseOf(int N) const;
  /// The node whose pointer to a table N uses: N, or the class N is the
  /// primary base of, and so on up.
  int vptrOwner(int N) const;
  /// The nodes with a pointer of their own, in order; the object first.
  void vptrNodes(llvm::SmallVectorImpl<int> &Out) const;
  /// The node reached from N through the base member Base of N's class.
  int baseOf(int N, const FieldDecl *Base) const;
  /// Base members from node 0 to N: a way there, through the parents and
  /// the virtual base at the top, if any.
  void pathTo(int N, llvm::SmallVectorImpl<const FieldDecl *> &Out) const;

private:
  int addTree(const RecordDecl *C, int Parent, const FieldDecl *Via,
              bool Virtual);
  llvm::SmallVector<Node, 8> Nodes;
};

/// What a call through a slot runs: the function, and the node whose
/// address it takes as 'this'.
struct Overrider {
  const FunctionDecl *Fn = nullptr;
  int Node = -1;
};

/// The final overrider of the virtual function F in node Sf of G, whose
/// class declares F: the one function, among those that override F in
/// the classes that contain Sf, that no other one overrides from a class
/// containing it. When there are several, the first, with another one in
/// *Other.
Overrider findFinalOverrider(const SubobjectGraph &G, int Sf,
                             const FunctionDecl *F, Overrider *Other = nullptr);

/// Whether a call through a slot that returns Base needs the result of a
/// function that returns Over moved: a covariant return of a class that
/// does not have the other at its start.
bool returnNeedsAdjustment(QualType Over, QualType Base);

/// One slot of a table: the function that introduced it, which gives the
/// type the caller expects, and what runs.
struct VTableSlot {
  const FunctionDecl *Owner = nullptr;
  Overrider Final;
  /// Set when the final overrider is not unique.
  Overrider Other;
};

/// The slots of the table the pointer of node S holds in an object of
/// G's class: the layout of the table of S's class, with what G's class
/// runs for each.
void getTableSlots(const SubobjectGraph &G, int S,
                   llvm::SmallVectorImpl<VTableSlot> &Out);

//===--- Construction of classes with virtual bases --------------------===//
//
// While the constructor of a base B of an object of class X runs, the
// object is a B: calls of virtual functions run B's. But B's own tables
// would find B's virtual bases where they are in an object of class B,
// and in X they are elsewhere. So B gets tables made for it as part of X
// (construction tables), and X hands the constructor of B their
// addresses: the VTT, as the Itanium C++ ABI calls it.
//
// The part for B (its sub-VTT) has a table for each node of B's graph
// with a pointer of its own, then the parts of B's non-virtual bases that
// have virtual bases, in order. X's VTT has the parts of its non-virtual
// bases that have virtual bases, then those of its virtual bases that
// have virtual bases. A destructor uses the same tables.

/// The size of the part for a base of class C.
unsigned getSubVTTSize(const RecordDecl *C);
/// Where the part for base member F of C starts in the part for C.
unsigned getSubVTTIndex(const RecordDecl *C, const FieldDecl *F);
/// Where the part for the base at node N starts in X's VTT, for N a
/// direct non-virtual base of X or a virtual base.
unsigned getVTTIndex(const SubobjectGraph &X, int N);
/// The entries of X's VTT: for each, the node of X being constructed and
/// the node of that node's class (in its own graph) the table is for.
void getVTTEntries(const SubobjectGraph &X,
                   llvm::SmallVectorImpl<std::pair<int, int>> &Out);
/// Node K of Sub, the graph of the class of node N of G, as a node of G.
int mapSubobject(const SubobjectGraph &G, int N, const SubobjectGraph &Sub,
                 int K);
/// The node of Sub whose table the pointer of node K of Sub holds, when
/// the object of Sub's class is the one at node N of G: K, unless K is a
/// virtual base that is the primary base of another node of Sub at the
/// same place in G. That one's table starts with K's, and the two share
/// the pointer.
int tableNode(const SubobjectGraph &G, int N, const SubobjectGraph &Sub,
              int K);
/// Every function the tables of X name, its own and the construction
/// tables of its bases.
void getTableFunctions(const RecordDecl *X,
                       llvm::SmallVectorImpl<const FunctionDecl *> &Out);

} // namespace kern

#endif
