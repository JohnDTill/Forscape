#include "forscape_abstract_syntax_tree.h"

#include "forscape_parse_tree.h"

#include "../../../KiCAS2/src/ki_cas_2.h"

namespace Forscape {

void AbstractSyntaxTree::clear() noexcept {
    node_data.clear();
    value_data.clear();
}

AstNode AbstractSyntaxTree::addNode(Code::Op op, ParseNode* parse_node, Value value, size_t num_children) {
    const AstNode node = node_data.size();
    node_data.resize(node + 4 + num_children);
    Node& n = getStruct(node);
    n.op = op;
    n.parse_node = parse_node;
    n.value_index = value;
    n.num_children = num_children;

    return node;
}

void AbstractSyntaxTree::setChild(AstNode parent, AstNode child) noexcept {
    node_data[parent] = child;
}

void AbstractSyntaxTree::updateParseTree() noexcept {
    KiCAS2::moveStore(value_data);
    updateParseTree(root);
}

Value AbstractSyntaxTree::integer(std::string_view str) {
    return KiCAS2::str2int(str);
}

Value AbstractSyntaxTree::decimal(std::string_view str, size_t decimal_index) {
    // DO THIS: the numerator and denominator should not be memoised separately.
    // A str2decimal function belongs in the CAS.

    assert(str[decimal_index] == '.');
    const std::string numerator =
        std::string(str.substr(0, decimal_index)) + std::string(str.substr(decimal_index+1));
    const size_t deniminator_zeros = str.size() - decimal_index - 1;
    const std::string denominator = '1' + std::string('0', deniminator_zeros);

    return KiCAS2::DIV(KiCAS2::str2int(numerator), KiCAS2::str2int(denominator));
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

}
