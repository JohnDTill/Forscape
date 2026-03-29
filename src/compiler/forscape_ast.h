#ifndef FORSCAPE_AST_H
#define FORSCAPE_AST_H

#include "forscape_common.h"

#include "forscape_typesystem.h"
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

struct AstNodeMemory {
    AstOp op;
    size_t flag = 0;
    ParseNodePtr pn;
    TypeIndex inferred_type = TypeSystem::UNKNOWN;
    size_t nargs;
    AstNodeIndex parent = NONE;  // TODO: does each node have one parent? Well it is called an AST, not an ASDAG...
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
