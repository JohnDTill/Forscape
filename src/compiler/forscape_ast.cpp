#include "forscape_ast.h"

namespace Forscape {

#ifndef NDEBUG
#define DEBUG_ARG(x) , x
#else
#define DEBUG_ARG(x)
#endif

static constexpr size_t STATIC_SIZE = sizeof(AstNodeMemory) - sizeof(AstNodeMemory::args);

AstNodeMemory::AstNodeMemory(AstOp op, ParseNodePtr pn) noexcept
    : op(op), pn(pn), nargs(0)  DEBUG_ARG(args(nullptr)) {}

AstNodeMemory::AstNodeMemory(AstOp op, size_t nargs, AstNodeIndex* args) noexcept
    : op(op), nargs(nargs), args(args) {}

size_t AstNodeMemory::nativePosInt() const noexcept {
    assert(op == AST_NATIVE_POS_INT);

    return reinterpret_cast<size_t>(args);
}

AbstractSyntaxTree::~AbstractSyntaxTree() noexcept {
    // TODO: any free operations
}

AstNodeIndex AbstractSyntaxTree::addNode(const AstNodeMemory& mem){
    const AstNodeIndex index = data.size();

    for(size_t i = 0; i < mem.nargs; i++)
        nodeMut(mem.args[i]).parent = index;

    const size_t node_size = STATIC_SIZE + mem.nargs * sizeof(AstNodeIndex);
    data.resize(data.size() + node_size);
    std::memcpy(&data[index], &mem, node_size);

    return index;
}

AstNodeIndex AbstractSyntaxTree::addInteger(size_t val, ParseNodePtr pn) {
    AstNodeIndex ast_node = addNode(AstNodeMemory(AST_NATIVE_POS_INT, pn));
    auto& n = nodeMut(ast_node);
    n.args = reinterpret_cast<AstNodeIndex*>(val);

    return ast_node;
}

const AstNodeMemory& AbstractSyntaxTree::node(AstNodeIndex index) const noexcept {
    return *std::launder(reinterpret_cast<const AstNodeMemory*>(&data[index]));
}

AstNodeMemory& AbstractSyntaxTree::nodeMut(AstNodeIndex index) noexcept {
    return *std::launder(reinterpret_cast<AstNodeMemory*>(&data[index]));
}

AstOp AbstractSyntaxTree::getNodeType(AstNodeIndex index) const noexcept {
    return node(index).op;
}

size_t AbstractSyntaxTree::getNumArgs(AstNodeIndex index) const noexcept {
    return node(index).nargs;
}

void AbstractSyntaxTree::setNumArgs(AstNodeIndex index, size_t nargs) noexcept {
    nodeMut(index).nargs = nargs;
}

AstNodeIndex AbstractSyntaxTree::getArg(AstNodeIndex node_index, size_t child_index) const noexcept {
    assert(child_index < getNumArgs(node_index));
    return node(node_index).args[child_index];
}

void AbstractSyntaxTree::setArg(AstNodeIndex node_index, size_t child_index, AstNodeIndex child) noexcept {
    assert(child_index < getNumArgs(node_index));
    nodeMut(node_index).args[child_index] = child;
}

TypeIndex AbstractSyntaxTree::getDataType(AstNodeIndex node_index) const noexcept {
    return node(node_index).inferred_type;
}

size_t AbstractSyntaxTree::nativePosInt(AstNodeIndex index) const noexcept {
    return node(index).nativePosInt();
}

}  // namespace Forscape
