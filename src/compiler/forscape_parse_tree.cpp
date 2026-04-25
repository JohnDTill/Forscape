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
#endif

void ParseTree::clear() noexcept {
    data.clear();
    all_nodes.clear();
    nary_construction_stack.clear();
    nary_start.clear();

    clone_heads.clear();

    #ifndef NDEBUG
    created.clear();
    is_finalised = false;
    #endif
}

bool ParseTree::empty() const noexcept {
    return data.empty();
}

const Typeset::Marker& ParseTree::getLeft(ParseNode pn) const noexcept {
    assert(isNode(pn));
    assert(reinterpret_cast<const Typeset::Marker*>(data.data()+pn+LEFT_MARKER_OFFSET)->inValidState());
    return *reinterpret_cast<const Typeset::Marker*>(data.data()+pn+LEFT_MARKER_OFFSET);
}

void ParseTree::setLeft(ParseNode pn, const Typeset::Marker& m) noexcept {
    assert(m.inValidState());
    assert(isNode(pn));
    *reinterpret_cast<Typeset::Marker*>(data.data()+pn+LEFT_MARKER_OFFSET) = m;
}

const Typeset::Marker& ParseTree::getRight(ParseNode pn) const noexcept {
    assert(isNode(pn));
    assert(reinterpret_cast<const Typeset::Marker*>(data.data()+pn+RIGHT_MARKER_OFFSET)->inValidState());
    return *reinterpret_cast<const Typeset::Marker*>(data.data()+pn+RIGHT_MARKER_OFFSET);
}

void ParseTree::setRight(ParseNode pn, const Typeset::Marker& m) noexcept {
    assert(m.inValidState());
    assert(isNode(pn));
    *reinterpret_cast<Typeset::Marker*>(data.data()+pn+RIGHT_MARKER_OFFSET) = m;
}

ParseNode ParseTree::arg(ParseNode pn, size_t index) const noexcept {
    assert(!is_finalised);
    assert(index < getNumArgs(pn));
    return data[pn+FIXED_FIELDS+index];
}

template<size_t index>
ParseNode ParseTree::arg(ParseNode pn) const noexcept {
    assert(!is_finalised);
    assert(index < getNumArgs(pn));
    return data[pn+FIXED_FIELDS+index];
}

void ParseTree::setArg(ParseNode pn, size_t index, ParseNode val) noexcept {
    assert(index < getNumArgs(pn));
    data[pn+FIXED_FIELDS+index] = val;
}

void ParseTree::reduceNumArgs(ParseNode pn, size_t sze) noexcept {
    assert(getNumArgs(pn) >= sze);
    setNumArgs(pn, sze);
}

template<size_t index> void ParseTree::setArg(ParseNode pn, ParseNode val) noexcept {
    assert(index < getNumArgs(pn) || (getOp(pn) == OP_ERROR) && index < 2);
    data[pn+FIXED_FIELDS+index] = val;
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

void ParseTree::setSymId(ParseNode pn, size_t sym_id) noexcept {
    assert(isNode(pn));
    assert(getOp(pn) == OP_IDENTIFIER || getOp(pn) == OP_MAYBE_MEMBER);
    setFlag(pn, sym_id);
}

size_t ParseTree::getSymId(ParseNode pn) const noexcept {
    assert(isNode(pn));
    assert(getOp(pn) == OP_IDENTIFIER || getOp(pn) == OP_READ_UPVALUE);
    return getFlag(pn);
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
    ParseNodePtr node = getRootPtr();
    for(;;){
        switch(getOp(node)){
            case OP_ALGORITHM: {
                spaces = getLeft(node).countSpacesLeft();
                const ParseNodePtr val_captures = arg(node, 0);
                const ParseNodePtr params = arg(node, 2);
                const ParseNodePtr body = arg(node, 3);
                const ParseNodePtr id = arg(node, 4);

                if(m.precedesInclusive(getLeft(id))) return spaces;
                if(getRight(body).precedesInclusive(m)) return spaces;
                if(getOp(body) == OP_BLOCK){
                    const size_t body_nargs = numArgs(body);
                    if(body_nargs){
                        ParseNodePtr last = arg(body, body_nargs-1);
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

        const size_t nargs = numArgs(node);
        if(nargs == 0) return spaces;

        ParseNodePtr found_node = nullptr;
        for(size_t i = nargs; i-->0;){
            ParseNodePtr child = arg(node, i);
            if(!getSelection(child).containsInclusive(m)) continue;
            found_node = child;
            break;
        }

        if(found_node == nullptr) return spaces;
        else node = found_node;
    }
}

#ifndef NDEBUG
bool ParseTree::parseNodeExists(ParseNodePtr pn) noexcept {
    for(ParseTree* parse_tree : all_parse_trees){
        if(pn < parse_tree->data.data() || pn >= parse_tree->data.data() + parse_tree->data.size())
            continue;
        assert(parse_tree->is_finalised);
        ParseNode node = (pn - parse_tree->data.data());
        return parse_tree->isNode(node);
    }

    return false;
}
#endif

ParseNodePtr ParseTree::getRootPtr() const noexcept {
    assert(is_finalised);
    return reinterpret_cast<ParseNodePtr>(root);
}

ParseNodePtr ParseTree::getPtr(ParseNode pn) noexcept {
    return &data[pn];
}

Op ParseTree::getOp(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return pn[OP_OFFSET];
}

void ParseTree::setOp(ParseNodePtr pn, Op op) noexcept {
    assert(parseNodeExists(pn));
    pn[OP_OFFSET] = op;
}

const Typeset::Marker& ParseTree::getLeft(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return *reinterpret_cast<Typeset::Marker*>(&pn[LEFT_MARKER_OFFSET]);
}

const Typeset::Marker& ParseTree::getRight(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return *reinterpret_cast<Typeset::Marker*>(&pn[RIGHT_MARKER_OFFSET]);
}

const Typeset::Selection& ParseTree::getSelection(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return *reinterpret_cast<Typeset::Selection*>(&pn[SELECTION_OFFSET]);
}

std::string_view ParseTree::strView(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return getSelection(pn).strView();
}

size_t ParseTree::getFlag(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return pn[FLAG_OFFSET];
}

void ParseTree::setFlag(ParseNodePtr pn, size_t val) noexcept {
    assert(parseNodeExists(pn));
    pn[FLAG_OFFSET] = val;
}

size_t ParseTree::getInferredType(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return pn[INFERRED_TYPE_OFFSET];
}

size_t ParseTree::numArgs(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return pn[NUM_ARGS_OFFSET];
}

ParseNodePtr ParseTree::arg(ParseNodePtr pn, size_t index) noexcept {
    assert(parseNodeExists(pn));
    return reinterpret_cast<ParseNodePtr>(pn[FIXED_FIELDS + index]);
}

ParseNodePtr* ParseTree::beginArgs(ParseNodePtr pn) noexcept {
    assert(parseNodeExists(pn));
    return reinterpret_cast<ParseNodePtr*>(pn + FIXED_FIELDS);
}

ParseNodePtr* ParseTree::endArgs(ParseNodePtr pn) noexcept {
    return reinterpret_cast<ParseNodePtr*>(pn + (FIXED_FIELDS) + numArgs(pn));
}

ParseNodePtr* ParseTree::rbeginArgs(ParseNodePtr pn) noexcept {
    return reinterpret_cast<ParseNodePtr*>(pn + (FIXED_FIELDS-1) + numArgs(pn));
}

ParseNodePtr* ParseTree::rendArgs(ParseNodePtr pn) noexcept {
    return reinterpret_cast<ParseNodePtr*>(pn + (FIXED_FIELDS - 1));
}

void ParseTree::finalise() noexcept {
    assert(!is_finalised);
    for(ParseNode node : all_nodes) finalise(node);
    root = reinterpret_cast<size_t>(data.data() + root);
    #ifndef NDEBUG
    is_finalised = true;
    #endif
}

ParseNodePtr ParseTree::finalise(ParseNode pn) noexcept {
    assert(pn != NONE);

    const size_t start = pn + FIXED_FIELDS;
    const size_t end = start + getNumArgs(pn);
    for(size_t i = start; i < end; i++)
        data[i] = reinterpret_cast<size_t>(data.data() + data[i]);
        // data[i] = reinterpret_cast<size_t>(finalise(data[i]));

    return &data[pn];
}

std::string ParseTree::str(ParseNode pn) const alloc_except {
    return getSelection(pn).str();
}

std::string_view ParseTree::strView(ParseNode pn) const noexcept {
    return getSelection(pn).strView();
}

ParseNode ParseTree::addError(const Typeset::Selection& sel) alloc_except {
    assert(notAccessingDataWhileModifying(sel));

    ParseNode pn = data.size();
    #ifndef NDEBUG
    created.insert(pn);
    #endif
    all_nodes.push_back(pn);
    data.resize(data.size() + FIXED_FIELDS + 2);
    setOp(pn, OP_ERROR);
    setSelection(pn, sel);
    setFlag(pn, pn);
    setInferredType(pn, TypeSystem::UNKNOWN);
    setNumArgs(pn, 0);
    setArg<0>(pn, pn);
    setArg<1>(pn, pn);

    return pn;
}

template<typename T> ParseNode ParseTree::addNode(Op type, const Selection& sel, const T& children) alloc_except {
    assert(type != OP_ERROR); //There is a specific method to create errors, not the general ones
    assert(notAccessingDataWhileModifying(sel));
    assert(notAccessingDataWhileModifying(children));
    assert(sel.inValidState(false));

    ParseNode pn = data.size();
    #ifndef NDEBUG
    for(ParseNode child : children) assert(child == NONE || isNode(child));
    created.insert(pn);
    #endif
    all_nodes.push_back(pn);
    data.resize(data.size() + FIXED_FIELDS);
    setOp(pn, type);
    setFlag(pn, NONE);
    setSelection(pn, sel);
    setInferredType(pn, TypeSystem::UNKNOWN);
    setSimplification(pn, pn);
    setNumArgs(pn, children.size());

    data.insert(data.end(), children.begin(), children.end());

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

ParseNode ParseTree::popNaryChild() noexcept {
    ParseNode pn = nary_construction_stack.back();
    nary_construction_stack.pop_back();
    return pn;
}

ParseNode ParseTree::finishNary(Op type, const Selection& sel) alloc_except {
    assert(!nary_start.empty());
    assert(notAccessingDataWhileModifying(sel));
    size_t N = nary_construction_stack.size()-nary_start.back();

    ParseNode pn = data.size();
    #ifndef NDEBUG
    created.insert(pn);
    #endif
    all_nodes.push_back(pn);
    data.resize(data.size() + FIXED_FIELDS);
    setOp(pn, type);
    setFlag(pn, NONE);
    setSelection(pn, sel);
    setInferredType(pn, TypeSystem::UNKNOWN);
    setSimplification(pn, pn);
    setNumArgs(pn, N);
    data.insert(data.end(), nary_construction_stack.end()-N, nary_construction_stack.end());

    nary_construction_stack.resize(nary_start.back());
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

void ParseTree::pushMatrixDims(size_t rows, size_t cols) {
    data.push_back(NONE);
    data.push_back(NONE);
    data.push_back(rows);
    data.push_back(cols);
}

void ParseTree::setMatrixFrames(ParseNode pn, size_t row_frame, size_t col_frame) noexcept {
    assert(getOp(pn) == OP_MATRIX);
    data[pn-4] = row_frame;
    data[pn-3] = col_frame;
}

size_t ParseTree::matrixRowFrame(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return data[pn-4];
}

size_t ParseTree::matrixColFrame(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return data[pn-3];
}

size_t ParseTree::matrixRows(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return data[pn-2];
}

size_t ParseTree::matrixCols(ParseNode pn) const noexcept {
    assert(getOp(pn) == OP_MATRIX);
    return data[pn-1];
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
                Typeset::Selection(getSelection(pn)),
                {
                    cloneSubtreeHelper(valCapList(pn)),
                    cloneSubtreeHelper(refCapList(pn)),
                    cloneSubtreeHelper(paramList(pn)),
                    cloneSubtreeHelper(body(pn)),
                    cloneSubtreeHelper(algRetType(pn)),
                    cloneSubtreeHelper(algName(pn))
                }
            );

            setFlag(clone, getFlag(pn));

            return clone;
        }

        case OP_MATRIX: {
            prepareNary();
            for(size_t i = 0; i < getNumArgs(pn); i++)
                addNaryChild(cloneSubtreeHelper(arg(pn, i)));
            pushMatrixDims(matrixRows(pn), matrixCols(pn));
            ParseNode clone = finishNary(op, Typeset::Selection(getSelection(pn)));
            setFlag(clone, getFlag(pn));
            setInferredType(clone, getInferredType(pn));

            return clone;
        }

        default:
            prepareNary();
            for(size_t i = 0; i < getNumArgs(pn); i++)
                addNaryChild(cloneSubtreeHelper(arg(pn, i)));
            ParseNode clone = finishNary(op, Typeset::Selection(getSelection(pn)));
            setFlag(clone, getFlag(pn));
            setInferredType(clone, getInferredType(pn));

            return clone;
    }
}

#ifndef NDEBUG
bool ParseTree::isNode(ParseNode pn) const noexcept {
    return created.find(pn) != created.end();
}

bool ParseTree::isLastAllocatedNode(ParseNode pn) const noexcept {
    return pn + FIXED_FIELDS + getNumArgs(pn) == data.size();
}

bool ParseTree::inFinalState() const noexcept {
    return nary_construction_stack.empty() && nary_start.empty();
}

template<typename T> bool ParseTree::notAccessingDataWhileModifying(const T& obj) const noexcept {
    if(data.empty()) return true;

    const auto potential_index = reinterpret_cast<const size_t*>(&obj) - &data[0];
    return potential_index < 0 || static_cast<size_t>(potential_index) >= data.size();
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
