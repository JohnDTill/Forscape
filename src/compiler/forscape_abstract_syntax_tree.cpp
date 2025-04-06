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

AstNode AbstractSyntaxTree::addNode(
        Code::Op op, ParseNode* parse_node, size_t value_payload, size_t num_children) {
    const AstNode node = node_data.size();
    node_data.resize(node + 4 + num_children);
    Node& n = getStruct(node);
    n.op = op;
    n.parse_node = parse_node;
    n.value_payload = value_payload;
    n.num_children = num_children;

    return node;
}

void AbstractSyntaxTree::setChild(AstNode parent, size_t index, AstNode child) noexcept {
    node_data[parent + 4 + index] = child;
}

AstNode AbstractSyntaxTree::integer(ParseNodePtr parse_node, std::string_view str) {
    KiCAS2::NodeIndex value_index = KiCAS2::str2int(cas_ctx, str);
    cas_nodes.push_back(value_index);

    return addNode(Code::OP_INTEGER_LITERAL, parse_node, value_index, 0);
}

AstNode AbstractSyntaxTree::decimal(ParseNodePtr parse_node, std::string_view str) {
    KiCAS2::NodeIndex value_index = KiCAS2::str2decimalNumber(cas_ctx, str);
    cas_nodes.push_back(value_index);

    return addNode(Code::OP_DECIMAL_LITERAL, parse_node, value_index, 0);
}

AstNode AbstractSyntaxTree::scientific(ParseNodePtr parse_node, std::string_view str) {
    KiCAS2::NodeIndex value_index = KiCAS2::str2scientificNumber(cas_ctx, str);
    cas_nodes.push_back(value_index);

    return addNode(Code::OP_SCIENTIFIC_LITERAL, parse_node, value_index, 0);
}

AstNode AbstractSyntaxTree::string(ParseNodePtr parse_node, StringViewWrapper* str_view) {
    return addNode(Code::OP_STRING, parse_node, reinterpret_cast<size_t>(str_view), 0);
}

Node& AbstractSyntaxTree::getStruct(AstNode node) noexcept {
    return *reinterpret_cast<Node*>(&node_data[node]);
}

const Node& AbstractSyntaxTree::getConstStruct(AstNode node) const noexcept {
    return *reinterpret_cast<const Node*>(&node_data[node]);
}

void AbstractSyntaxTree::prepareToZipInstances() {
    KiCAS2::resetInstanceMap(cas_ctx, cas_nodes);
}

size_t AbstractSyntaxTree::copyData(const AbstractSyntaxTree& source, AstNode source_node) {
    const Node& node = source.getConstStruct(source_node);

    switch (node.op) {
        case Code::OP_DECIMAL_LITERAL:
        case Code::OP_INTEGER_LITERAL:
        case Code::OP_SCIENTIFIC_LITERAL:
            return KiCAS2::copyNode(source.cas_ctx, cas_ctx, node.value_payload);

        case Code::OP_STRING:
            return node.value_payload;

        default:
            return NONE;
    }
}

}
