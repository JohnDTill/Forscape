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
    Code::ParseTree* parse_tree;
    Code::SymbolTable* symbol_table;

    std::vector<size_t> node_data;
    KiCAS2::Context* cas_ctx;
    size_t root;

    std::vector<KiCAS2::NodeIndex> cas_nodes;

public:
    AbstractSyntaxTree();
    ~AbstractSyntaxTree() noexcept;

    void clear() noexcept;
    AstNode addNode(Code::Op op, ParseNode* parse_node, Value value, size_t num_children);
    void setChild(AstNode parent, size_t index, AstNode child) noexcept;
    void updateParseTree() noexcept;
    Value integer(std::string_view str);
    Value decimal(std::string_view str);
    Value scientific(std::string_view str);

    Node& getStruct(AstNode node) noexcept;
    const Node& getConstStruct(AstNode node) const noexcept;

    void finalise();

private:
    void updateParseTree(AstNode node) const noexcept;
};

}

#endif  // #define FORSCAPE_ABSTRACT_SYNTAX_TREE_H
