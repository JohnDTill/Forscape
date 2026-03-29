#include "forscape_compiler.h"

#include "forscape_thread_shared_resources.h"

namespace Forscape {

Compiler::Compiler(ModuleSharedResources& rsc) noexcept
    : rsc(rsc), ast(rsc.ast) {}

void Compiler::compile() {
    // TODO
}

void Compiler::queueNode(AstNodeIndex node_index) {
    auto& node = ast.nodeMut(node_index);
    if(node.flag) return;
    node.flag = 1;
    worklist.push_back(node_index);
}

}  // namespace Forscape
