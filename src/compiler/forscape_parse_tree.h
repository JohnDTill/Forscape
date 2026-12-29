#ifndef FORSCAPE_PARSE_TREE_H
#define FORSCAPE_PARSE_TREE_H

#include <code_parsenode_ops.h>
#include "forscape_common.h"
#include "forscape_monotonic_arena.h"
#include "forscape_settings.h"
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

/// Debug-only discriminator for AstNode::flag (fits in existing 4-byte padding after inferred_type).
enum class FlagTag : uint8_t {
    None,
    SymbolPtr,
    ValueIndex,
    CommentNode,
    ParseNodeRef,
    ScopeSegment,
    RefCapFrame,
    ModuleId,
    LiftedSourceIndex,
    SettingsOffset,
    KeywordArgIndex,
    NumPositionalArgs,
    LocalSymbolIndex,
    ParserFlag,
    ErrorSelf,
    RationalConversion,
    MathOptions,
};

/// Flat arena-allocated AST node with trailing ParseNode children immediately following `this + 1`.
/// Trivially destructible; uses no virtual functions or dynamic polymorphism.
/// Hot fields sit in the first 32 bytes (`op` at offset 0); `selection` sits in the second 32 bytes.
struct AstNode {
    uint32_t op;
    uint32_t num_args;
    size_t flag;
    ParseNode simplification;
    TypeIndex inferred_type;
    #ifndef NDEBUG
    FlagTag flag_tag;
    #endif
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
    static constexpr uint32_t SLOT_KIND_SHIFT = 30;
    static constexpr uint32_t SLOT_INDEX_MASK = (1u << SLOT_KIND_SHIFT) - 1u;
    static constexpr uint32_t SLOT_GLOBAL     = 0u << SLOT_KIND_SHIFT;
    static constexpr uint32_t SLOT_LOCAL      = 1u << SLOT_KIND_SHIFT;
    static constexpr uint32_t SLOT_LOCAL_CELL = 2u << SLOT_KIND_SHIFT;
    static constexpr uint32_t SLOT_UPVALUE    = 3u << SLOT_KIND_SHIFT;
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
        return pn;
    }
    const AstNode* node(ParseNode pn) const noexcept {
        assert(isNode(pn));
        return pn;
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

    // Typed payload accessors for AstNode::flag (tag-checked in Debug, zero-cost in Release)
    void clearFlag(ParseNode pn) noexcept { setTaggedFlag(pn, NONE, FlagTag::None); }
    void copyFlag(ParseNode dst, const ParseTree& src_tree, ParseNode src) noexcept {
        AstNode* d = node(dst);
        const AstNode* s = src_tree.node(src);
        d->flag = s->flag;
        #ifndef NDEBUG
        d->flag_tag = s->flag_tag;
        #endif
    }
    void copyFlag(ParseNode dst, ParseNode src) noexcept { copyFlag(dst, *this, src); }

    ValueIndex getValueIndex(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::ValueIndex); }
    void setValueIndex(ParseNode pn, ValueIndex v) noexcept { setTaggedFlag(pn, v, FlagTag::ValueIndex); }

    ParseNode getCommentNode(ParseNode pn) const noexcept {
        const AstNode* n = node(pn);
        #ifndef NDEBUG
        if(n->flag_tag != FlagTag::CommentNode) return nullptr;
        return reinterpret_cast<ParseNode>(n->flag);
        #else
        if(n->flag == NONE) return nullptr;
        ParseNode candidate = reinterpret_cast<ParseNode>(n->flag);
        return owns(candidate) ? candidate : nullptr;
        #endif
    }
    void setCommentNode(ParseNode pn, ParseNode comment_pn) noexcept {
        if(comment_pn == nullptr) clearFlag(pn);
        else setTaggedFlag(pn, reinterpret_cast<size_t>(comment_pn), FlagTag::CommentNode);
    }

    ParseNode getNodeRef(ParseNode pn) const noexcept {
        const size_t raw = getTaggedFlagOrNone(pn, FlagTag::ParseNodeRef);
        return (raw == NONE) ? nullptr : reinterpret_cast<ParseNode>(raw);
    }
    void setNodeRef(ParseNode pn, ParseNode ref) noexcept {
        if(ref == nullptr) clearFlag(pn);
        else setTaggedFlag(pn, reinterpret_cast<size_t>(ref), FlagTag::ParseNodeRef);
    }

    size_t getScopeSegment(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::ScopeSegment); }
    void setScopeSegment(ParseNode pn, size_t seg) noexcept { setTaggedFlag(pn, seg, FlagTag::ScopeSegment); }

    size_t getRefCapFrame(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::RefCapFrame); }
    void setRefCapFrame(ParseNode pn, size_t frame) noexcept { setTaggedFlag(pn, frame, FlagTag::RefCapFrame); }

    size_t getModuleId(ParseNode pn) const noexcept { return getTaggedFlagOrNone(pn, FlagTag::ModuleId); }
    void setModuleId(ParseNode pn, size_t module_id) noexcept { setTaggedFlag(pn, module_id, FlagTag::ModuleId); }

    size_t getLiftedSourceIndex(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::LiftedSourceIndex); }
    void setLiftedSourceIndex(ParseNode pn, size_t idx) noexcept { setTaggedFlag(pn, idx, FlagTag::LiftedSourceIndex); }

    size_t getSettingsOffset(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::SettingsOffset); }
    void setSettingsOffset(ParseNode pn, size_t offset) noexcept { setTaggedFlag(pn, offset, FlagTag::SettingsOffset); }

    size_t getKeywordArgIndex(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::KeywordArgIndex); }
    void setKeywordArgIndex(ParseNode pn, size_t idx) noexcept { setTaggedFlag(pn, idx, FlagTag::KeywordArgIndex); }

    size_t getNumPositionalArgs(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::NumPositionalArgs); }
    void setNumPositionalArgs(ParseNode pn, size_t count) noexcept { setTaggedFlag(pn, count, FlagTag::NumPositionalArgs); }

    size_t getLocalSymbolIndex(ParseNode pn) const noexcept { return getTaggedFlag(pn, FlagTag::LocalSymbolIndex); }
    void setLocalSymbolIndex(ParseNode pn, size_t idx) noexcept { setTaggedFlag(pn, idx, FlagTag::LocalSymbolIndex); }

    RationalConversionOption getRationalConversionOption(ParseNode pn) const noexcept {
        return static_cast<RationalConversionOption>(getTaggedFlag(pn, FlagTag::RationalConversion));
    }
    void setRationalConversionOption(ParseNode pn, RationalConversionOption opt) noexcept {
        setTaggedFlag(pn, static_cast<size_t>(opt), FlagTag::RationalConversion);
    }

    void setMathOptions(
            ParseNode pn,
            RationalConversionOption rat_opt,
            ComplexSupportOption complex_opt,
            ZeroToZeroPowerOption zero_pow_opt = ZeroToZeroPowerOption::UNDEFINED) noexcept {
        const size_t packed = static_cast<size_t>(static_cast<uint8_t>(rat_opt))
            | (static_cast<size_t>(static_cast<uint8_t>(complex_opt)) << 8)
            | (static_cast<size_t>(static_cast<uint8_t>(zero_pow_opt)) << 16);
        setTaggedFlag(pn, packed, FlagTag::MathOptions);
    }
    RationalConversionOption getMathRationalOption(ParseNode pn) const noexcept {
        return static_cast<RationalConversionOption>(getTaggedFlag(pn, FlagTag::MathOptions) & 0xFFu);
    }
    ComplexSupportOption getMathComplexOption(ParseNode pn) const noexcept {
        return static_cast<ComplexSupportOption>((getTaggedFlag(pn, FlagTag::MathOptions) >> 8) & 0xFFu);
    }
    ZeroToZeroPowerOption getMathZeroPowOption(ParseNode pn) const noexcept {
        return static_cast<ZeroToZeroPowerOption>((getTaggedFlag(pn, FlagTag::MathOptions) >> 16) & 0xFFu);
    }

    size_t getParserFlag(ParseNode pn) const noexcept { return getTaggedFlagOrNone(pn, FlagTag::ParserFlag); }
    void setParserFlag(ParseNode pn, size_t val) noexcept { setTaggedFlag(pn, val, FlagTag::ParserFlag); }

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

    ParseNode root = nullptr;

    size_t getNumSpacesForNewline(const Typeset::Marker& m) const noexcept;

    void writeType(std::string& src, ParseNode n) const;

private:
    void setTaggedFlag(ParseNode pn, size_t value, FlagTag tag) noexcept {
        AstNode* n = node(pn);
        n->flag = value;
        #ifndef NDEBUG
        n->flag_tag = tag;
        #else
        (void)tag;
        #endif
    }
    size_t getTaggedFlag(ParseNode pn, FlagTag expected) const noexcept {
        const AstNode* n = node(pn);
        #ifndef NDEBUG
        assert(n->flag_tag == expected);
        #else
        (void)expected;
        #endif
        return n->flag;
    }
    size_t getTaggedFlagOrNone(ParseNode pn, FlagTag expected) const noexcept {
        const AstNode* n = node(pn);
        #ifndef NDEBUG
        assert(n->flag_tag == expected || n->flag_tag == FlagTag::None);
        #else
        (void)expected;
        #endif
        return n->flag;
    }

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
