#ifndef FORSCAPE_AST_H
#define FORSCAPE_AST_H

#include "forscape_common.h"

#include "ki_cas_big_num_wrapper.h"

namespace Forscape {

// TODO: codegen this
enum AstOp : size_t {
    AST_ADD,
    AST_ADD_SCALAR,
    AST_BLOCK,
    AST_NATIVE_POS_INT,
    AST_PRINT,
};

enum TypeKind : size_t {
    TK_UNKNOWN,
    TK_INT,
};

inline void typeToString(TypeIndex type, std::string& out) {
    // TODO: this isn't right
    switch (type) {
        case TK_UNKNOWN: out += "unknown"; break;
        case TK_INT: out += "ℤ"; break;
        default: out += "Unhandled type"; break;
    }
}

struct AstNodeMemory {
    AstOp op;
    ParseNodePtr pn;
    TypeIndex inferred_type = TK_UNKNOWN;
    size_t nargs;
    AstNodeIndex* args;

    AstNodeMemory(AstOp op, ParseNodePtr pn) noexcept;
    AstNodeMemory(AstOp op, size_t nargs, AstNodeIndex* args) noexcept;

    size_t nativePosInt() const noexcept;
};

class AbstractSyntaxTree {
public:
    ~AbstractSyntaxTree() noexcept;

    AstNodeIndex root  DEBUG_INIT_NONE;

    AstNodeIndex addNode(const AstNodeMemory& mem);
    AstNodeIndex addInteger(size_t val, ParseNodePtr pn);
    const AstNodeMemory& node(AstNodeIndex index) const noexcept;
    AstNodeMemory& nodeMut(AstNodeIndex index) noexcept;
    AstOp getNodeType(AstNodeIndex index) const noexcept;
    size_t getNumArgs(AstNodeIndex index) const noexcept;
    void setNumArgs(AstNodeIndex index, size_t nargs) noexcept;
    AstNodeIndex getArg(AstNodeIndex node_index, size_t child_index) const noexcept;
    void setArg(AstNodeIndex node_index, size_t child_index, AstNodeIndex child) noexcept;
    TypeIndex getDataType(AstNodeIndex node_index) const noexcept;

    size_t nativePosInt(AstNodeIndex index) const noexcept;

private:
    std::vector<size_t> data;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_AST_H
