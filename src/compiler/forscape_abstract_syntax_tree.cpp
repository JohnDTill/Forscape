#include "forscape_abstract_syntax_tree.h"

#include "forscape_parse_tree.h"

namespace Forscape {

AbstractSyntaxTree::AbstractSyntaxTree() {
    cas_ctx = KiCAS2::createContext();
}

AbstractSyntaxTree::~AbstractSyntaxTree() noexcept {
    KiCAS2::freeContext(cas_ctx);
}

void AbstractSyntaxTree::clear() noexcept {
    node_data.clear();
    KiCAS2::clear(cas_ctx);
    cas_nodes.clear();
}

AstNode AbstractSyntaxTree::addNode(Code::Op op, ParseNode* parse_node, Value value, size_t num_children) {
    const AstNode node = node_data.size();
    node_data.resize(node + 4 + num_children);
    Node& n = getStruct(node);
    n.op = op;
    n.parse_node = parse_node;
    n.value_index = value;
    n.num_children = num_children;

    if(value != NONE) cas_nodes.push_back(value);

    return node;
}

void AbstractSyntaxTree::setChild(AstNode parent, size_t index, AstNode child) noexcept {
    node_data[parent + 4 + index] = child;
}

void AbstractSyntaxTree::updateParseTree() noexcept {
    updateParseTree(root);
}

Value AbstractSyntaxTree::integer(std::string_view str) {
    return addNode(Code::OP_INTEGER_LITERAL, nullptr, KiCAS2::str2int(cas_ctx, str), 0);
}

Value AbstractSyntaxTree::decimal(std::string_view str) {
    return addNode(Code::OP_DECIMAL_LITERAL, nullptr, KiCAS2::str2decimalNumber(cas_ctx, str), 0);
}

Value AbstractSyntaxTree::scientific(std::string_view str) {
    return addNode(Code::OP_SCIENTIFIC_LITERAL, nullptr, KiCAS2::str2scientificNumber(cas_ctx, str), 0);
}

void AbstractSyntaxTree::updateParseTree(AstNode node) const noexcept {
    // DO THIS: this sucks, you don't supply the IDE with values for things which are optimised out

    const Node& n = getConstStruct(node);
    // DO THIS: get this working
    // if(n.value_index != NONE) Code::ParseTree::setValue(n.parse_node, &value_data[n.value_index]);
    // for(size_t i = n.num_children; i-->0;) updateParseTree(n.children[i]);
}

Node& AbstractSyntaxTree::getStruct(AstNode node) noexcept {
    return *reinterpret_cast<Node*>(&node_data[node]);
}

const Node& AbstractSyntaxTree::getConstStruct(AstNode node) const noexcept {
    return *reinterpret_cast<const Node*>(&node_data[node]);
}

void AbstractSyntaxTree::finalise() {
    KiCAS2::resetInstanceMap(cas_ctx, cas_nodes);
}

}
