#include "forscape_parse_tree.h"

#include <code_parsenode_ops.h>
#include "forscape_common.h"
#include "typeset_line.h"
#include "typeset_selection.h"

#include "forscape_typesystem.h"

#ifndef NDEBUG
#include <code_parsenodegraphviz.h>
#include <iostream>
#endif

namespace Forscape {

namespace Code {

#ifndef NDEBUG
static std::unordered_set<ParseTree*> all_parse_trees;

ParseTree::ParseTree() {
    all_parse_trees.insert(this);
}

ParseTree::~ParseTree() {
    all_parse_trees.erase(this);
}

ParseTree::ParseTree(ParseTree&& other) noexcept
    : root(other.root),
      clone_heads(std::move(other.clone_heads)),
      arena(std::move(other.arena)),
      node_count(other.node_count),
      nary_construction_stack(std::move(other.nary_construction_stack)),
      nary_start(std::move(other.nary_start)),
      created(std::move(other.created)) {
    other.root = NONE;
    other.node_count = 0;
    all_parse_trees.insert(this);
}

ParseTree& ParseTree::operator=(ParseTree&& other) noexcept {
    if(this != &other){
        root = other.root;
        clone_heads = std::move(other.clone_heads);
        arena = std::move(other.arena);
        node_count = other.node_count;
        nary_construction_stack = std::move(other.nary_construction_stack);
        nary_start = std::move(other.nary_start);
        created = std::move(other.created);
        other.root = NONE;
        other.node_count = 0;
    }
    return *this;
}
#endif

void ParseTree::clear() noexcept {
    arena.reset();
    node_count = 0;
    root = NONE;
    nary_construction_stack.clear();
    nary_start.clear();

    clone_heads.clear();

    #ifndef NDEBUG
    created.clear();
    #endif
}

bool ParseTree::empty() const noexcept {
    return node_count == 0;
}

bool ParseTree::owns(ParseNode pn) const noexcept {
    if(pn == NONE) return false;
    return arena.owns(reinterpret_cast<const void*>(pn));
}

AstNode* ParseTree::allocateNode(size_t num_args, size_t prefix_bytes) {
    const size_t total_bytes = prefix_bytes + sizeof(AstNode) + num_args * sizeof(ParseNode);
    std::byte* raw = static_cast<std::byte*>(arena.allocate(total_bytes, alignof(AstNode)));
    ++node_count;
    return reinterpret_cast<AstNode*>(raw + prefix_bytes);
}

const Typeset::Marker& ParseTree::getLeft(ParseNode pn) const noexcept {
    const Typeset::Marker& m = node(pn)->left();
    assert(m.inValidState());
    return m;
}

void ParseTree::setLeft(ParseNode pn, const Typeset::Marker& m) noexcept {
    assert(m.inValidState());
    node(pn)->left() = m;
}

const Typeset::Marker& ParseTree::getRight(ParseNode pn) const noexcept {
    const Typeset::Marker& m = node(pn)->right();
    assert(m.inValidState());
    return m;
}

void ParseTree::setRight(ParseNode pn, const Typeset::Marker& m) noexcept {
    assert(m.inValidState());
    node(pn)->right() = m;
}

ParseNode ParseTree::arg(ParseNode pn, size_t index) const noexcept {
    return node(pn)->arg(index);
}

template<size_t index>
ParseNode ParseTree::arg(ParseNode pn) const noexcept {
    return node(pn)->arg(index);
}

void ParseTree::setArg(ParseNode pn, size_t index, ParseNode val) noexcept {
    node(pn)->setArg(index, val);
}

void ParseTree::reduceNumArgs(ParseNode pn, size_t sze) noexcept {
    assert(getNumArgs(pn) >= sze);
    setNumArgs(pn, sze);
}

template<size_t index> void ParseTree::setArg(ParseNode pn, ParseNode val) noexcept {
    node(pn)->setArg(index, val);
}

ParseNode ParseTree::lhs(ParseNode pn) const noexcept {
    assert(getNumArgs(pn) == 2);
    return arg<0>(pn);
}

ParseNode ParseTree::rhs(ParseNode pn) const noexcept {
    assert(getNumArgs(pn) == 2);
    return arg<1>(pn);
}

ParseNode ParseTree::child(ParseNode pn) const noexcept {
    assert(getNumArgs(pn) == 1);
    return arg<0>(pn);
}

ParseNode ParseTree::valCapList(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_ALGORITHM || getOp(pn) == OP_LAMBDA || getOp(pn) == OP_CLASS);
    return arg<0>(pn);
}

ParseNode ParseTree::refCapList(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_ALGORITHM || getOp(pn) == OP_LAMBDA || getOp(pn) == OP_CLASS);
    return arg<1>(pn);
}

void ParseTree::setSym(ParseNode pn, Symbol* sym) noexcept {
    assert(getOp(pn) == OP_IDENTIFIER || getOp(pn) == OP_ACCESSED_VAR ||
           getOp(pn) == OP_SYMBOLIC_VAR || getOp(pn) == OP_MAYBE_MEMBER ||
           getOp(pn) == OP_KEYWORD_ARG);
    setTaggedFlag(pn, reinterpret_cast<size_t>(sym), FlagTag::SymbolPtr);
}

Symbol* ParseTree::getSym(ParseNode pn) const noexcept {
    if(pn == NONE) return nullptr;
    const Op op = getOp(pn);
    if(op != OP_IDENTIFIER && op != OP_ACCESSED_VAR && op != OP_SYMBOLIC_VAR && op != OP_MAYBE_MEMBER) return nullptr;

    const AstNode* n = node(pn);
    #ifndef NDEBUG
    if(n->flag_tag == FlagTag::None || n->flag_tag == FlagTag::CommentNode) return nullptr;
    assert(n->flag_tag == FlagTag::SymbolPtr);
    #endif
    if(n->flag == NONE) return nullptr;
    return reinterpret_cast<Symbol*>(n->flag);
}

void ParseTree::setRefList(ParseNode pn, ParseNode list) noexcept {
    assert(getOp(pn) == OP_ALGORITHM || getOp(pn) == OP_LAMBDA);
    setArg<1>(pn, list);
}

ParseNode ParseTree::paramList(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_ALGORITHM || getOp(pn) == OP_LAMBDA);
    return arg<2>(pn);
}

ParseNode ParseTree::body(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_ALGORITHM || getOp(pn) == OP_LAMBDA);
    return arg<3>(pn);
}

void ParseTree::setBody(ParseNode pn, ParseNode body) noexcept {
    assert(getOp(pn) == OP_ALGORITHM || getOp(pn) == OP_LAMBDA);
    setArg<3>(pn, body);
}

ParseNode ParseTree::algRetType(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_ALGORITHM);
    return arg<4>(pn);
}

ParseNode ParseTree::algName(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_ALGORITHM);
    return arg<5>(pn);
}

ParseNode ParseTree::className(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_CLASS);
    return arg<2>(pn);
}

ParseNode ParseTree::parentList(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_CLASS);
    return arg<0>(pn);
}

ParseNode ParseTree::memberList(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_CLASS);
    return arg<1>(pn);
}

size_t ParseTree::valListSize(ParseNode pn) const noexcept {
    return pn == NONE ? 0 : getNumArgs(pn);
}

void ParseTree::takeSimplifications(ParseNode pn) {
    const size_t nargs = getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        ParseNode a = arg(pn, i);
        if(a == NONE) continue;
        ParseNode simplification = getSimplification(a);
        if(simplification == NONE) continue;
        setArg(pn, i, simplification);
    }
}

size_t ParseTree::getNumSpacesForNewline(const Typeset::Marker& m) const noexcept {
    // DO THIS: this approach is not great. You could link child parse nodes to their parents
    // to go directly to the bottom nodes and iterate up rather than searching.
    //
    // You can't manually write reams of code to deal with each scope/breakpoint indentation.
    // This needs to be declaratively structured somehow to support many rules.

    size_t spaces = 0;
    ParseNode node = root;
    for(;;){
        switch(getOp(node)){
            case OP_ALGORITHM: {
                spaces = getLeft(node).countSpacesLeft();
                const ParseNode val_captures = arg(node, 0);
                const ParseNode params = arg(node, 2);
                const ParseNode body = arg(node, 3);
                const ParseNode id = arg(node, 4);

                if(m.precedesInclusive(getLeft(id))) return spaces;
                if(getRight(body).precedesInclusive(m)) return spaces;
                if(getOp(body) == OP_BLOCK){
                    const size_t body_nargs = getNumArgs(body);
                    if(body_nargs){
                        ParseNode last = arg(body, body_nargs-1);
                        if(getRight(last).precedesInclusive(m) &&
                           getRight(body).text == m.text){
                            return spaces - (getRight(body).index - m.index - 1);
                        }
                    }else{
                        return spaces + 4;
                    }
                }else{
                    return spaces + (getLeft(body).precedesInclusive(m) ? 4 : 0) - m.countSpacesRight();
                }
                if(m.precedesInclusive(getLeft(body)) && getRight(params).precedesInclusive(m)) return spaces;

                spaces += 4;
                const size_t spaces_right = m.countSpacesRight();
                spaces -= std::min(spaces_right, spaces);
                break;
            }

            case OP_PRINT:
                if(getSelection(arg(node, 0)).containsInclusive(m)) spaces += 4;
                break;

            default: break;
        }

        const size_t nargs = getNumArgs(node);
        if(nargs == 0) return spaces;

        ParseNode found_node = NONE;
        for(size_t i = nargs; i-->0;){
            ParseNode child = arg(node, i);
            if(child == NONE || !getSelection(child).containsInclusive(m)) continue;
            found_node = child;
            break;
        }

        if(found_node == NONE) return spaces;
        else node = found_node;
    }
}

std::string ParseTree::str(ParseNode pn) const alloc_except {
    return getSelection(pn).str();
}

std::string_view ParseTree::strView(ParseNode pn) const noexcept {
    return getSelection(pn).strView();
}

ParseNode ParseTree::addError(const Typeset::Selection& sel) alloc_except {
    AstNode* n = allocateNode(2);
    ParseNode pn = reinterpret_cast<ParseNode>(n);
    #ifndef NDEBUG
    created.insert(pn);
    #endif
    n->op = OP_ERROR;
    n->flag = pn;
    #ifndef NDEBUG
    n->flag_tag = FlagTag::ErrorSelf;
    #endif
    assert(sel.inValidState(false));
    n->selection = sel;
    n->inferred_type = TypeSystem::UNKNOWN;
    n->simplification = pn;
    n->num_args = 0;
    n->args()[0] = pn;
    n->args()[1] = pn;

    return pn;
}

template<typename T> ParseNode ParseTree::addNode(Op type, const Selection& sel, const T& children) alloc_except {
    assert(type != OP_ERROR); //There is a specific method to create errors, not the general ones
    assert(sel.inValidState());

    #ifndef NDEBUG
    for(ParseNode child : children) assert(child == NONE || isNode(child));
    #endif

    AstNode* n = allocateNode(children.size());
    ParseNode pn = reinterpret_cast<ParseNode>(n);
    #ifndef NDEBUG
    created.insert(pn);
    #endif
    n->op = static_cast<uint32_t>(type);
    n->num_args = static_cast<uint32_t>(children.size());
    n->flag = NONE;
    #ifndef NDEBUG
    n->flag_tag = FlagTag::None;
    #endif
    n->simplification = pn;
    n->inferred_type = TypeSystem::UNKNOWN;
    n->selection = sel;

    ParseNode* dst = n->args();
    size_t i = 0;
    for(ParseNode child : children) dst[i++] = child;

    return pn;
}

template<typename T> ParseNode ParseTree::addNode(Op type, const T& children) alloc_except {
    return addNode<T>(type, Selection(getLeft(children[0]), getRight(children.back())), children);
}

template<size_t N>
ParseNode ParseTree::addNode(Op type, const Selection& sel, const std::array<ParseNode, N>& children) alloc_except {
    return addNode<std::array<ParseNode, N>>(type, sel, children);
}

template<size_t N> ParseNode ParseTree::addNode(Op type, const std::array<ParseNode, N>& children) alloc_except {
    return addNode<std::array<ParseNode, N>>(type, children);
}

ParseNode ParseTree::addTerminal(Op type, const Selection& c) alloc_except {
    return addNode<0>(type, c, {});
}

ParseNode ParseTree::addUnary(Op type, const Selection& c, ParseNode child) alloc_except {
    return addNode<1>(type, c, {child});
}

ParseNode ParseTree::addUnary(Op type, size_t child) alloc_except {
    return addNode<1>(type, {child});
}

ParseNode ParseTree::addLeftUnary(Op type, const Typeset::Marker& left, ParseNode child) alloc_except {
    return addNode<1>(type, Selection(left, getRight(child)), {child});
}

ParseNode ParseTree::addRightUnary(Op type, const Typeset::Marker& right, ParseNode child) alloc_except {
    return addNode<1>(type, Selection(getLeft(child), right), {child});
}

void ParseTree::prepareNary() alloc_except {
    nary_start.push_back(nary_construction_stack.size());
}

void ParseTree::addNaryChild(ParseNode pn) alloc_except {
    assert(isNode(pn) || pn == NONE);
    nary_construction_stack.push_back(pn);
}

void ParseTree::addNaryChildIfNotNone(ParseNode pn) noexcept {
    if(pn == NONE) return;
    addNaryChild(pn);
}

ParseNode ParseTree::popNaryChild() noexcept {
    ParseNode pn = nary_construction_stack.back();
    nary_construction_stack.pop_back();
    return pn;
}

ParseNode ParseTree::finishNary(Op type, const Selection& sel) alloc_except {
    assert(!nary_start.empty());
    size_t N = nary_construction_stack.size() - nary_start.back();

    AstNode* n = allocateNode(N);
    ParseNode pn = reinterpret_cast<ParseNode>(n);
    #ifndef NDEBUG
    created.insert(pn);
    #endif
    n->op = static_cast<uint32_t>(type);
    n->num_args = static_cast<uint32_t>(N);
    n->flag = NONE;
    #ifndef NDEBUG
    n->flag_tag = FlagTag::None;
    #endif
    n->simplification = pn;
    n->inferred_type = TypeSystem::UNKNOWN;
    assert(sel.inValidState(false));
    n->selection = sel;

    ParseNode* dst = n->args();
    const size_t start = nary_start.back();
    for(size_t i = 0; i < N; ++i) dst[i] = nary_construction_stack[start + i];

    nary_construction_stack.resize(start);
    nary_start.pop_back();

    return pn;
}

ParseNode ParseTree::finishNary(Op type) alloc_except {
    assert(!nary_start.empty());
    return finishNary(type, Selection(
        getLeft(nary_construction_stack[nary_start.back()]), getRight(nary_construction_stack.back())));
}

void ParseTree::cancelNary() noexcept {
    assert(!nary_start.empty());
    nary_construction_stack.resize(nary_start.back());
    nary_start.pop_back();
}

ParseNode ParseTree::finishMatrix(size_t rows, size_t cols, const Selection& sel) alloc_except {
    assert(!nary_start.empty());
    size_t N = nary_construction_stack.size() - nary_start.back();

    AstNode* n = allocateNode(N, sizeof(MatrixMeta));
    MatrixNode* m = static_cast<MatrixNode*>(n);
    m->meta() = MatrixMeta{NONE, NONE, rows, cols};

    ParseNode pn = reinterpret_cast<ParseNode>(n);
    #ifndef NDEBUG
    created.insert(pn);
    #endif
    n->op = OP_MATRIX;
    n->num_args = static_cast<uint32_t>(N);
    n->flag = NONE;
    #ifndef NDEBUG
    n->flag_tag = FlagTag::None;
    #endif
    n->simplification = pn;
    n->inferred_type = TypeSystem::UNKNOWN;
    assert(sel.inValidState(false));
    n->selection = sel;

    ParseNode* dst = n->args();
    const size_t start = nary_start.back();
    for(size_t i = 0; i < N; ++i) dst[i] = nary_construction_stack[start + i];

    nary_construction_stack.resize(start);
    nary_start.pop_back();

    return pn;
}

void ParseTree::setMatrixFrames(ParseNode pn, size_t row_frame, size_t col_frame) noexcept {
    assert(getOp(pn) == OP_MATRIX);
    nodeAs<MatrixNode>(pn)->setFrames(row_frame, col_frame);
}

size_t ParseTree::matrixRowFrame(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return nodeAs<MatrixNode>(pn)->rowFrame();
}

size_t ParseTree::matrixColFrame(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return nodeAs<MatrixNode>(pn)->colFrame();
}

size_t ParseTree::matrixRows(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return nodeAs<MatrixNode>(pn)->rows();
}

size_t ParseTree::matrixCols(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return nodeAs<MatrixNode>(pn)->cols();
}

ParseNode ParseTree::cloneSubtree(ParseNode pn) {
    ParseNode cloned = cloneSubtreeHelper(pn);
    clone_heads.push_back(cloned);
    return cloned;
}

ParseNode ParseTree::cloneSubtreeHelper(ParseNode pn) {
    if(pn == NONE) return NONE;

    const Op op = getOp(pn);
    switch (op) {
        case OP_ALGORITHM:{
            ParseNode clone = addNode<6>(
                OP_ALGORITHM,
                getSelection(pn),
                {
                    cloneSubtreeHelper(valCapList(pn)),
                    cloneSubtreeHelper(refCapList(pn)),
                    cloneSubtreeHelper(paramList(pn)),
                    cloneSubtreeHelper(body(pn)),
                    cloneSubtreeHelper(algRetType(pn)),
                    cloneSubtreeHelper(algName(pn))
                }
            );

            copyFlag(clone, pn);

            return clone;
        }

        case OP_MATRIX: {
            prepareNary();
            for(size_t i = 0; i < getNumArgs(pn); i++)
                addNaryChild(cloneSubtreeHelper(arg(pn, i)));
            ParseNode clone = finishMatrix(matrixRows(pn), matrixCols(pn), getSelection(pn));
            copyFlag(clone, pn);
            setInferredType(clone, getInferredType(pn));

            return clone;
        }

        default:
            prepareNary();
            for(size_t i = 0; i < getNumArgs(pn); i++)
                addNaryChild(cloneSubtreeHelper(arg(pn, i)));
            ParseNode clone = finishNary(op, getSelection(pn));
            copyFlag(clone, pn);
            setInferredType(clone, getInferredType(pn));

            return clone;
    }
}

#ifndef NDEBUG
bool ParseTree::isNode(ParseNode pn) const noexcept {
    return created.find(pn) != created.end();
}

bool ParseTree::inFinalState() const noexcept {
    return nary_construction_stack.empty() && nary_start.empty();
}

std::string ParseTree::toGraphviz() const {
    std::string src = "digraph {\n\trankdir=TB\n\n";
    size_t sze = 0;
    graphvizHelper(src, root, sze);
    src += "}\n";

    return src;
}

std::string ParseTree::toGraphviz(ParseNode pn) const {
    std::string src = "digraph {\n\trankdir=TB\n\n";
    size_t sze = 0;
    graphvizHelper(src, pn, sze);
    src += "}\n";

    return src;
}

void ParseTree::graphvizHelper(std::string& src, ParseNode n, size_t& size) const {
    std::string id = std::to_string(size++);
    src += "\tn" + id + " [label=";
    writeType(src, n);
    src += "]\n";
    for(size_t i = 0; i < getNumArgs(n); i++){
        size_t child = arg(n, i);
        if(child != NONE){
            std::string child_id = std::to_string(size);
            graphvizHelper(src, child, size);
            src += "\tn" + id + "->n" + child_id + "\n";
        }
    }
}
#endif

template ParseNode ParseTree::arg<0>(ParseNode) const noexcept;
template ParseNode ParseTree::arg<1>(ParseNode) const noexcept;
template ParseNode ParseTree::arg<2>(ParseNode) const noexcept;
template ParseNode ParseTree::arg<3>(ParseNode) const noexcept;
template ParseNode ParseTree::arg<4>(ParseNode) const noexcept;
template void ParseTree::setArg<0>(ParseNode, ParseNode) noexcept;
template void ParseTree::setArg<1>(ParseNode, ParseNode) noexcept;
template void ParseTree::setArg<2>(ParseNode, ParseNode) noexcept;
template void ParseTree::setArg<3>(ParseNode, ParseNode) noexcept;
template void ParseTree::setArg<4>(ParseNode, ParseNode) noexcept;
template ParseNode ParseTree::addNode(Op, const Selection&, const std::vector<ParseNode>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const std::vector<ParseNode>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 2>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 3>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 4>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 5>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const Selection&, const std::array<ParseNode, 6>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 2>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 3>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 5>&) alloc_except;
template ParseNode ParseTree::addNode(Op, const std::array<ParseNode, 6>&) alloc_except;

}

}
