#ifndef FORSCAPE_PARSE_TREE_H
#define FORSCAPE_PARSE_TREE_H

#include <code_ast_fields.h>
#include <code_parsenode_ops.h>
#include "forscape_monotonic_arena.h"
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
class Selection;
struct Marker;
class Model;
}

struct Symbol;

using Typeset::Selection; //EVENTUALLY: Selection may depend on environment, e.g. string_view

namespace Code {

/// Zero-cost non-virtual view over a flat word-aligned AST node allocated in ParseTree's arena.
/// Fields live at constant word offsets from `this`.
struct AstNodeHeader {
    size_t* words() noexcept { return reinterpret_cast<size_t*>(this); }
    const size_t* words() const noexcept { return reinterpret_cast<const size_t*>(this); }
};

/// Zero-cost non-virtual subclass for OP_MATRIX nodes whose 4 metadata words
/// [row_frame, col_frame, rows, cols] are allocated contiguously immediately behind the node address.
struct MatrixNodeHeader : AstNodeHeader {
    static constexpr size_t HEADER_WORDS = 4;

    size_t rowFrame() const noexcept { return words()[-4]; }
    size_t colFrame() const noexcept { return words()[-3]; }
    size_t rows() const noexcept { return words()[-2]; }
    size_t cols() const noexcept { return words()[-1]; }

    void setFrames(size_t row_frame, size_t col_frame) noexcept {
        words()[-4] = row_frame;
        words()[-3] = col_frame;
    }
};

static_assert(sizeof(MatrixNodeHeader) == sizeof(AstNodeHeader),
              "MatrixNodeHeader inheritance must be zero-cost");
static_assert(!std::is_polymorphic_v<AstNodeHeader> && !std::is_polymorphic_v<MatrixNodeHeader>,
              "AST node headers must not use dynamic polymorphism");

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

    FORSCAPE_AST_FIELD_CODEGEN_DECLARATIONS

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
    void addNaryChildIfNotNone(ParseNode pn) alloc_except;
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
    static size_t* nodeWords(ParseNode pn) noexcept { return reinterpret_cast<size_t*>(pn); }
    static MatrixNodeHeader* matrixNode(ParseNode pn) noexcept { return reinterpret_cast<MatrixNodeHeader*>(pn); }
    static const MatrixNodeHeader* matrixNodeConst(ParseNode pn) noexcept { return reinterpret_cast<const MatrixNodeHeader*>(pn); }
    size_t* allocateNodeWords(size_t total_words, size_t prefix_words = 0);

    ParseNode cloneSubtreeHelper(ParseNode pn);
    std::vector<ParseNode> clone_heads;

    MonotonicArena arena;
    size_t node_count = 0;
    std::vector<ParseNode> nary_construction_stack;
    std::vector<size_t> nary_start;

    #ifndef NDEBUG
    FORSCAPE_UNORDERED_SET<ParseNode> created;
    #endif

    static constexpr size_t LEFT_MARKER_OFFSET = SELECTION_OFFSET + 2;
    static constexpr size_t RIGHT_MARKER_OFFSET = SELECTION_OFFSET;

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
