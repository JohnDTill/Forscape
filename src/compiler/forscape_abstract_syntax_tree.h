#ifndef FORSCAPE_ABSTRACT_SYNTAX_TREE_H
#define FORSCAPE_ABSTRACT_SYNTAX_TREE_H

#include "code_parsenode_ops.h"
#include <forscape_common.h>

#include <ki_cas_2.h>

namespace Forscape {

struct StringViewWrapper;

typedef size_t ValuePayload;

enum VType {
    VT_None,
    VT_KiCAS,
    VT_String,
};

struct Value {
    VType type = VT_None;
    ValuePayload payload = 0;
};

inline constexpr Value VALUE_NONE = Value();

std::string_view valueToString(const Value& value);

struct Node {
    Code::Op op;
    ParseNode* parse_node;
    Value value;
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
    size_t root DEBUG_INIT_NONE;

    std::vector<KiCAS2::NodeIndex> cas_nodes;

public:
    AbstractSyntaxTree();
    ~AbstractSyntaxTree() noexcept;

    AstNode getRoot() const noexcept { return root; }
    void setRoot(AstNode node) noexcept { root = node; }

    void clear() noexcept;
    AstNode addNode(Code::Op op, ParseNode* parse_node, Value value, size_t num_children);
    void setChild(AstNode parent, size_t index, AstNode child) noexcept;
    AstNode integer(ParseNodePtr parse_node, std::string_view str);
    AstNode decimal(ParseNodePtr parse_node, std::string_view str);
    AstNode scientific(ParseNodePtr parse_node, std::string_view str);
    AstNode string(ParseNodePtr parse_node, StringViewWrapper* str_view);

    Node& getStruct(AstNode node) noexcept;
    const Node& getConstStruct(AstNode node) const noexcept;

    void prepareToZipInstances();
    Value copyData(const AbstractSyntaxTree& source, AstNode source_node);
};

}

#endif  // #define FORSCAPE_ABSTRACT_SYNTAX_TREE_H
