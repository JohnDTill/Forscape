#ifndef FORSCAPE_PARSE_TREE_H
#define FORSCAPE_PARSE_TREE_H

#include <code_ast_fields.h>
#include <code_parsenode_ops.h>
#include <cassert>
#include <limits>
#include <string>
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

using Typeset::Selection; //EVENTUALLY: Selection may depend on environment, e.g. string_view

namespace Code {

class ParseTree {
public:
    #ifndef NDEBUG
    ParseTree();
    ~ParseTree();
    #endif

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
    void setSymId(ParseNode pn, size_t sym_id) noexcept;
    size_t getSymId(ParseNode pn) const noexcept;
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
    ParseNode popNaryChild() noexcept;
    ParseNode finishNary(Op type, const Selection& sel) alloc_except;
    ParseNode finishNary(Op type) alloc_except;
    void cancelNary() noexcept;

    void pushMatrixDims(size_t rows, size_t cols);
    void setMatrixFrames(ParseNode pn, size_t row_frame, size_t col_frame) noexcept;
    size_t matrixRowFrame(ParseNode pn) const noexcept;
    size_t matrixColFrame(ParseNode pn) const noexcept;
    size_t matrixRows(ParseNode pn) const noexcept;
    size_t matrixCols(ParseNode pn) const noexcept;

    ParseNode cloneSubtree(ParseNode pn);
    void takeSimplifications(ParseNode pn);

    #ifndef NDEBUG
    bool isNode(ParseNode pn) const noexcept;
    bool isLastAllocatedNode(ParseNode pn) const noexcept;
    bool inFinalState() const noexcept;
    template<typename T> bool notAccessingDataWhileModifying(const T& obj) const noexcept;
    std::string toGraphviz() const;
    std::string toGraphviz(ParseNode pn) const;
    #endif

    size_t root;

    size_t getNumSpacesForNewline(const Typeset::Marker& m) const noexcept;

    /// Allow to finalise the ParseTree, so that it can be traversed entirely using pointers.
    /// This is very helpful when we consider the whole project with multiple source files,
    /// as it avoids the reference being a combination of the index and specific tree.
    ///
    /// Noteably, this only changes the way that traversing through child nodes works.
    /// Functions which read properties of a single node using the index approach will still
    /// work.

    #ifndef NDEBUG
    static bool parseNodeExists(ParseNodePtr pn) noexcept;
    #endif

    ParseNodePtr getRootPtr() const noexcept;
    ParseNodePtr getPtr(ParseNode pn) noexcept;
    static Op getOp(ParseNodePtr pn) noexcept;
    static void setOp(ParseNodePtr pn, Op op) noexcept;
    static const Typeset::Marker& getLeft(ParseNodePtr pn) noexcept;
    static const Typeset::Marker& getRight(ParseNodePtr pn) noexcept;
    static const Typeset::Selection& getSelection(ParseNodePtr pn) noexcept;
    static std::string_view strView(ParseNodePtr pn) noexcept;
    static size_t getFlag(ParseNodePtr pn) noexcept;
    static void setFlag(ParseNodePtr pn, size_t val) noexcept;
    static size_t getInferredType(ParseNodePtr pn) noexcept;
    static size_t numArgs(ParseNodePtr pn) noexcept;
    static ParseNodePtr arg(ParseNodePtr pn, size_t index) noexcept;
    static ParseNodePtr* beginArgs(ParseNodePtr pn) noexcept;
    static ParseNodePtr* endArgs(ParseNodePtr pn) noexcept;
    static ParseNodePtr* rbeginArgs(ParseNodePtr pn) noexcept;
    static ParseNodePtr* rendArgs(ParseNodePtr pn) noexcept;
    void finalise() noexcept;

    #ifndef NDEBUG
    bool is_finalised = false;
    #endif

private:
    ParseNodePtr finalise(ParseNode pn) noexcept;
    ParseNode cloneSubtreeHelper(ParseNode pn);
    std::vector<ParseNode> clone_heads;

    std::vector<size_t> data;
    std::vector<ParseNode> nary_construction_stack;
    std::vector<size_t> nary_start;

    #ifndef NDEBUG
    FORSCAPE_UNORDERED_SET<ParseNode> created;
    #endif

    /// Used to finalise the parse tree, while allowing for a DAG and not colouring
    std::vector<ParseNode> all_nodes;

    static constexpr size_t LEFT_MARKER_OFFSET = SELECTION_OFFSET + 2;
    static constexpr size_t RIGHT_MARKER_OFFSET = SELECTION_OFFSET;

    #ifndef NDEBUG
    void graphvizHelper(std::string& src, ParseNode n, size_t& size) const;
    void writeType(std::string& src, ParseNode n) const;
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
