#ifndef FORSCAPE_ABSTRACT_SYNTAX_TREE_H
#define FORSCAPE_ABSTRACT_SYNTAX_TREE_H

#include "code_parsenode_ops.h"
#include <forscape_common.h>

#include <ki_cas_2.h>

namespace Forscape {

struct Node {
    Code::Op op;
    ParseNode* parse_node;
    size_t value_index;
    size_t num_children;

    #define DUMMY_SIZE_SINCE_NUM_CHILDREN_IS_DYNAMIC (1)
    size_t children[DUMMY_SIZE_SINCE_NUM_CHILDREN_IS_DYNAMIC];
    #undef DUMMY_SIZE_SINCE_NUM_CHILDREN_IS_DYNAMIC
};

class AbstractSyntaxTree {
private:
    std::vector<size_t> node_data;
    KiCAS2::Context* cas_ctx;
    size_t root;

public:
    void clear() noexcept;
    AstNode addNode(Code::Op op, ParseNode* parse_node, Value value, size_t num_children);
    void setChild(AstNode parent, AstNode child) noexcept;
    void updateParseTree() noexcept;
    Value integer(std::string_view str);
    Value decimal(std::string_view str, size_t decimal_index);

private:
    void updateParseTree(AstNode node) const noexcept;
    Node& getStruct(AstNode node) noexcept;
    const Node& getConstStruct(AstNode node) const noexcept;
};

}

#endif  // #define FORSCAPE_ABSTRACT_SYNTAX_TREE_H
