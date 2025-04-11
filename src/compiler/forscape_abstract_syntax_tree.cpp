#include "forscape_abstract_syntax_tree.h"

#include "forscape_parse_tree.h"
#include "forscape_thread_shared_resources.h"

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

static constexpr size_t NODE_FIXED_SIZE = (sizeof(Node) - sizeof(Node::children)) / sizeof(size_t);

AstNode AbstractSyntaxTree::addNode(
        Code::Op op, ParseNode* parse_node, Value value, size_t num_children) {
    const AstNode node = node_data.size();
    node_data.resize(node + NODE_FIXED_SIZE + num_children);
    Node& n = getStruct(node);
    n.op = op;
    n.parse_node = parse_node;
    n.value = value;
    n.num_children = num_children;

    return node;
}

void AbstractSyntaxTree::setChild(AstNode parent, size_t index, AstNode child) noexcept {
    node_data[parent + NODE_FIXED_SIZE + index] = child;
}

AstNode AbstractSyntaxTree::integer(ParseNodePtr parse_node, std::string_view str) {
    KiCAS2::NodeIndex value_index = KiCAS2::str2int(cas_ctx, str);
    cas_nodes.push_back(value_index);

    Value v;
    v.type = VT_KiCAS;
    v.payload = value_index;

    return addNode(Code::OP_INTEGER_LITERAL, parse_node, v, 0);
}

AstNode AbstractSyntaxTree::decimal(ParseNodePtr parse_node, std::string_view str) {
    KiCAS2::NodeIndex value_index = KiCAS2::str2decimalNumber(cas_ctx, str);
    cas_nodes.push_back(value_index);

    Value v;
    v.type = VT_KiCAS;
    v.payload = value_index;

    return addNode(Code::OP_DECIMAL_LITERAL, parse_node, v, 0);
}

AstNode AbstractSyntaxTree::scientific(ParseNodePtr parse_node, std::string_view str) {
    KiCAS2::NodeIndex value_index = KiCAS2::str2scientificNumber(cas_ctx, str);
    cas_nodes.push_back(value_index);

    Value v;
    v.type = VT_KiCAS;
    v.payload = value_index;

    return addNode(Code::OP_SCIENTIFIC_LITERAL, parse_node, v, 0);
}

AstNode AbstractSyntaxTree::string(ParseNodePtr parse_node, StringViewWrapper* str_view) {
    Value v;
    v.type = VT_String;
    v.payload = reinterpret_cast<size_t>(str_view);

    return addNode(Code::OP_STRING, parse_node, v, 0);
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

Value AbstractSyntaxTree::copyData(const AbstractSyntaxTree& source, AstNode source_node) {
    const Node& node = source.getConstStruct(source_node);

    switch (node.op) {
        case Code::OP_DECIMAL_LITERAL:
        case Code::OP_INTEGER_LITERAL:
        case Code::OP_SCIENTIFIC_LITERAL: {
            Value v;
            v.type = VT_KiCAS;
            v.payload = KiCAS2::copyNode(source.cas_ctx, cas_ctx, node.value.payload);
            return v;
        }

        case Code::OP_STRING:
        default:
            return node.value;
    }
}

std::string_view valueToString(const Value& value) {
    switch(value.type){
        //case VT_KiCAS:

        case VT_String:
            return reinterpret_cast<StringViewWrapper*>(value.payload)->toStrView();

        default:
            assert(false);
    }
}

}
