#ifndef FORSCAPE_PARSE_TREE_H
#define FORSCAPE_PARSE_TREE_H

#include <code_parsenode_ops.h>
#include "forscape_common.h"
#include "forscape_monotonic_arena.h"
#include "typeset_selection.h"
#include <cassert>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#ifndef NDEBUG
#include <unordered_set>
#endif

namespace Forscape {

namespace Typeset {
class Model;
}

struct Symbol;

using Typeset::Selection; //EVENTUALLY: Selection may depend on environment, e.g. string_view

namespace Code {

/// Flat arena-allocated AST node with trailing ParseNode children immediately following `this + 1`.
/// Trivially destructible; uses no virtual functions or dynamic polymorphism.
/// Hot fields sit in the first 32 bytes (`op` at offset 0); `selection` sits in the second 32 bytes.
struct AstNode {
    uint32_t op;
    uint32_t num_args;
    size_t flag;
    ParseNode simplification;
    TypeIndex inferred_type;
    Typeset::Selection selection;

    ParseNode* args() noexcept {
        return reinterpret_cast<ParseNode*>(this + 1);
    }
    const ParseNode* args() const noexcept {
        return reinterpret_cast<const ParseNode*>(this + 1);
    }

    ParseNode arg(size_t index) const noexcept {
        assert(index < num_args);
        return args()[index];
    }
    void setArg(size_t index, ParseNode val) noexcept {
        assert(index < num_args || (op == OP_ERROR && index < 2));
        args()[index] = val;
    }

    const Typeset::Marker& left() const noexcept { return selection.left; }
    Typeset::Marker& left() noexcept { return selection.left; }
    const Typeset::Marker& right() const noexcept { return selection.right; }
    Typeset::Marker& right() noexcept { return selection.right; }
};

/// Metadata stored contiguously immediately behind an OP_MATRIX AstNode so common field offsets stay constant.
struct MatrixMeta {
    size_t row_frame = NONE;
    size_t col_frame = NONE;
    size_t rows = 0;
    size_t cols = 0;
};

/// Zero-cost non-virtual view for OP_MATRIX nodes.
struct MatrixNode : AstNode {
    MatrixMeta& meta() noexcept { return *(reinterpret_cast<MatrixMeta*>(this) - 1); }
    const MatrixMeta& meta() const noexcept { return *(reinterpret_cast<const MatrixMeta*>(this) - 1); }

    size_t rowFrame() const noexcept { return meta().row_frame; }
    size_t colFrame() const noexcept { return meta().col_frame; }
    size_t rows() const noexcept { return meta().rows; }
    size_t cols() const noexcept { return meta().cols; }

    void setFrames(size_t row_frame, size_t col_frame) noexcept {
        meta().row_frame = row_frame;
        meta().col_frame = col_frame;
    }
};

/// Zero-cost non-virtual view for identifier / accessed-var / symbolic-var / maybe-member nodes.
struct IdentifierNode : AstNode {
    Symbol* sym() const noexcept {
        return (flag == NONE) ? nullptr : reinterpret_cast<Symbol*>(flag);
    }
    void setSym(Symbol* s) noexcept {
        flag = reinterpret_cast<size_t>(s);
    }
};

/// Zero-cost non-virtual view for OP_ALGORITHM / OP_LAMBDA nodes.
struct AlgorithmNode : AstNode {
    ParseNode valCapList() const noexcept { return arg(0); }
    ParseNode refCapList() const noexcept { return arg(1); }
    ParseNode paramList() const noexcept { return arg(2); }
    ParseNode body() const noexcept { return arg(3); }
    void setBody(ParseNode b) noexcept { setArg(3, b); }
    ParseNode retType() const noexcept { assert(op == OP_ALGORITHM); return arg(4); }
    ParseNode name() const noexcept { assert(op == OP_ALGORITHM); return arg(5); }
    void setRefList(ParseNode list) noexcept { setArg(1, list); }
};

/// Zero-cost non-virtual view for OP_CLASS nodes.
struct ClassNode : AstNode {
    ParseNode parentList() const noexcept { return arg(0); }
    ParseNode memberList() const noexcept { return arg(1); }
    ParseNode name() const noexcept { return arg(2); }
};

static_assert(std::is_trivially_destructible_v<AstNode>,
              "AstNode must be trivially destructible for MonotonicArena");
static_assert(std::is_trivially_destructible_v<MatrixMeta>,
              "MatrixMeta must be trivially destructible for MonotonicArena");
static_assert(sizeof(MatrixNode) == sizeof(AstNode)
              && sizeof(IdentifierNode) == sizeof(AstNode)
              && sizeof(AlgorithmNode) == sizeof(AstNode)
              && sizeof(ClassNode) == sizeof(AstNode),
              "AstNode subclass views must be zero-cost");
static_assert(!std::is_polymorphic_v<AstNode> && !std::is_polymorphic_v<MatrixNode>,
              "AstNode types must not use dynamic polymorphism");
static_assert(offsetof(AstNode, op) == 0,
              "AstNode::op must be at offset 0");
static_assert(sizeof(AstNode) == 64 || sizeof(void*) != 8,
              "AstNode should fit in a single 64-byte cache line on 64-bit targets");
static_assert(sizeof(AstNode) % alignof(ParseNode) == 0,
              "Trailing ParseNode args after AstNode must be properly aligned");
static_assert(sizeof(MatrixMeta) % alignof(AstNode) == 0,
              "MatrixMeta prefix must preserve AstNode alignment");

class ParseTree {
public:
    #ifndef NDEBUG
    ParseTree();
    ~ParseTree();
    ParseTree(ParseTree&& other) noexcept;
    ParseTree& operator=(ParseTree&& other) noexcept;
    #else
    ParseTree() = default;
    ~ParseTree() = default;
    ParseTree(ParseTree&&) noexcept = default;
    ParseTree& operator=(ParseTree&&) noexcept = default;
    #endif
    ParseTree(const ParseTree&) = delete;
    ParseTree& operator=(const ParseTree&) = delete;

    AstNode* node(ParseNode pn) noexcept {
        assert(isNode(pn));
        return reinterpret_cast<AstNode*>(pn);
    }
    const AstNode* node(ParseNode pn) const noexcept {
        assert(isNode(pn));
        return reinterpret_cast<const AstNode*>(pn);
    }
    template<typename T>
    T* nodeAs(ParseNode pn) noexcept {
        static_assert(std::is_base_of_v<AstNode, T> && sizeof(T) == sizeof(AstNode));
        return static_cast<T*>(node(pn));
    }
    template<typename T>
    const T* nodeAs(ParseNode pn) const noexcept {
        static_assert(std::is_base_of_v<AstNode, T> && sizeof(T) == sizeof(AstNode));
        return static_cast<const T*>(node(pn));
    }

    uint32_t getOp(ParseNode pn) const noexcept { return node(pn)->op; }
    void setOp(ParseNode pn, size_t op) noexcept {
        assert(op <= std::numeric_limits<uint32_t>::max());
        node(pn)->op = static_cast<uint32_t>(op);
    }
    size_t getFlag(ParseNode pn) const noexcept { return node(pn)->flag; }
    void setFlag(ParseNode pn, size_t flag) noexcept { node(pn)->flag = flag; }
    const Typeset::Selection& getSelection(ParseNode pn) const noexcept {
        const Typeset::Selection& sel = node(pn)->selection;
        assert(sel.inValidState());
        return sel;
    }
    void setSelection(ParseNode pn, const Typeset::Selection& selection) noexcept {
        assert(selection.inValidState(false));
        node(pn)->selection = selection;
    }
    TypeIndex getInferredType(ParseNode pn) const noexcept { return node(pn)->inferred_type; }
    void setInferredType(ParseNode pn, TypeIndex inferred_type) noexcept { node(pn)->inferred_type = inferred_type; }
    ParseNode getSimplification(ParseNode pn) const noexcept { return node(pn)->simplification; }
    void setSimplification(ParseNode pn, ParseNode simplification) noexcept { node(pn)->simplification = simplification; }
    uint32_t getNumArgs(ParseNode pn) const noexcept { return node(pn)->num_args; }
    void setNumArgs(ParseNode pn, size_t num_args) noexcept {
        assert(num_args <= std::numeric_limits<uint32_t>::max());
        node(pn)->num_args = static_cast<uint32_t>(num_args);
    }

    void clear() noexcept;
    bool empty() const noexcept;
    const Typeset::Marker& getLeft(ParseNode pn) const noexcept;
    void setLeft(ParseNode pn, const Typeset::Marker& m) noexcept;
    const Typeset::Marker& getRight(ParseNode pn) const noexcept;
    void setRight(ParseNode pn, const Typeset::Marker& m) noexcept;
    ParseNode arg(ParseNode pn, size_t index) const noexcept;
    template<size_t index> ParseNode arg(ParseNode pn) const noexcept;
    void setArg(ParseNode pn, size_t index, ParseNode val) noexcept;
    template<size_t index> void setArg(ParseNode pn, ParseNode val) noexcept;
    void reduceNumArgs(ParseNode pn, size_t sze) noexcept;
    ParseNode lhs(ParseNode pn) const noexcept;
    ParseNode rhs(ParseNode pn) const noexcept;
    ParseNode child(ParseNode pn) const noexcept;
    ParseNode valCapList(ParseNode pn) const noexcept;
    ParseNode refCapList(ParseNode pn) const noexcept;
    void setSym(ParseNode pn, Symbol* sym) noexcept;
    Symbol* getSym(ParseNode pn) const noexcept;
    void setRefList(ParseNode fn, ParseNode list) noexcept;
    ParseNode paramList(ParseNode pn) const noexcept;
    ParseNode body(ParseNode pn) const noexcept;
    void setBody(ParseNode pn, ParseNode body) noexcept;
    ParseNode algRetType(ParseNode pn) const noexcept;
    ParseNode algName(ParseNode pn) const noexcept;
    ParseNode className(ParseNode pn) const noexcept;
    ParseNode parentList(ParseNode pn) const noexcept;
    ParseNode memberList(ParseNode pn) const noexcept;
    size_t valListSize(ParseNode pn) const noexcept;
    std::string str(ParseNode pn) const alloc_except;
    std::string_view strView(ParseNode pn) const noexcept;
    template<typename T> ParseNode addNode(Op type, const Selection& sel, const T& children) alloc_except;
    template<typename T> ParseNode addNode(Op type, const T& children) alloc_except;
    template<size_t N> ParseNode addNode(Op type, const Selection& sel, const std::array<ParseNode, N>& children) alloc_except;
    template<size_t N> ParseNode addNode(Op type, const std::array<ParseNode, N>& children) alloc_except;
    ParseNode addError(const Selection& sel) alloc_except;
    ParseNode addTerminal(Op type, const Selection& c) alloc_except;
    ParseNode addUnary(Op type, const Selection& c, ParseNode child) alloc_except;
    ParseNode addUnary(Op type, ParseNode child) alloc_except;
    ParseNode addLeftUnary(Op type, const Typeset::Marker& left, ParseNode child) alloc_except;
    ParseNode addRightUnary(Op type, const Typeset::Marker& right, ParseNode child) alloc_except;

    void prepareNary() alloc_except;
    void addNaryChild(ParseNode pn) alloc_except;
    void addNaryChildIfNotNone(ParseNode pn) noexcept;
    ParseNode popNaryChild() noexcept;
    ParseNode finishNary(Op type, const Selection& sel) alloc_except;
    ParseNode finishNary(Op type) alloc_except;
    void cancelNary() noexcept;

    ParseNode finishMatrix(size_t rows, size_t cols, const Selection& sel) alloc_except;
    void setMatrixFrames(ParseNode pn, size_t row_frame, size_t col_frame) noexcept;
    size_t matrixRowFrame(ParseNode pn) const noexcept;
    size_t matrixColFrame(ParseNode pn) const noexcept;
    size_t matrixRows(ParseNode pn) const noexcept;
    size_t matrixCols(ParseNode pn) const noexcept;

    bool owns(ParseNode pn) const noexcept;

    ParseNode cloneSubtree(ParseNode pn);
    void takeSimplifications(ParseNode pn);

    #ifndef NDEBUG
    bool isNode(ParseNode pn) const noexcept;
    bool inFinalState() const noexcept;
    std::string toGraphviz() const;
    std::string toGraphviz(ParseNode pn) const;
    #endif

    size_t root = NONE;

    size_t getNumSpacesForNewline(const Typeset::Marker& m) const noexcept;

    void writeType(std::string& src, ParseNode n) const;

private:
    AstNode* allocateNode(size_t num_args, size_t prefix_bytes = 0);

    ParseNode cloneSubtreeHelper(ParseNode pn);
    std::vector<ParseNode> clone_heads;

    MonotonicArena arena;
    size_t node_count = 0;
    std::vector<ParseNode> nary_construction_stack;
    std::vector<size_t> nary_start;

    #ifndef NDEBUG
    FORSCAPE_UNORDERED_SET<ParseNode> created;
    #endif

    #ifndef NDEBUG
    void graphvizHelper(std::string& src, ParseNode n, size_t& size) const;
    #endif
};

extern template ParseNode ParseTree::arg<0>(ParseNode) const noexcept;
extern template ParseNode ParseTree::arg<1>(ParseNode) const noexcept;
extern template ParseNode ParseTree::arg<2>(ParseNode) const noexcept;
extern template ParseNode ParseTree::arg<3>(ParseNode) const noexcept;
extern template ParseNode ParseTree::arg<4>(ParseNode) const noexcept;
extern template void ParseTree::setArg<0>(ParseNode, ParseNode) noexcept;
extern template void ParseTree::setArg<1>(ParseNode, ParseNode) noexcept;
extern template void ParseTree::setArg<2>(ParseNode, ParseNode) noexcept;
extern template void ParseTree::setArg<3>(ParseNode, ParseNode) noexcept;
extern template void ParseTree::setArg<4>(ParseNode, ParseNode) noexcept;
extern template ParseNode ParseTree::addNode(Op, const Selection&, const std::vector<ParseNode>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const std::vector<ParseNode>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 2>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 3>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 4>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 5>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 6>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 2>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 3>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 5>&) alloc_except;
extern template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 6>&) alloc_except;

}

}

#endif // FORSCAPE_PARSE_TREE_H
