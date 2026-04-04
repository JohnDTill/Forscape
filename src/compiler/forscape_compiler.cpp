#include "forscape_compiler.h"

#include "forscape_thread_shared_resources.h"
#include "forscape_typesystem.h"

namespace Forscape {

Compiler::Compiler(ModuleSharedResources& rsc) noexcept
    : rsc(rsc), ast(rsc.ast), ts(rsc.ts) {}

void Compiler::compile() {
    while(!worklist.empty()){
        const std::vector<AstNodeIndex> working = worklist;
        worklist.clear();

        for(AstNodeIndex node : working){
            inferType(node);
            ast.nodeMut(node).flag = 0;
        }
    }
}

void Compiler::queueNode(AstNodeIndex node_index) {
    auto& node = ast.nodeMut(node_index);
    if(node.flag) return;
    node.flag = 1;
    worklist.push_back(node_index);
}

void Compiler::inferType(AstNodeIndex node_index) {
    auto& data = ast.nodeMut(node_index);

    switch (data.op) {
        case AST_NATIVE_POS_INT: data.inferred_type = TypeSystem::INT; break;
        case AST_ADD: inferTypeAdd(node_index); break;
        default: break;
    }
}

void Compiler::inferTypeAdd(AstNodeIndex node_index) {
    auto& data = ast.nodeMut(node_index);
    assert(data.op == AST_ADD);

    for(size_t i = 0; i < data.nargs; i++){
        AstNodeIndex child = data.args[i];
        const auto& child_data = ast.node(child);
        if(!ts.supportsAddOperator(child_data.inferred_type)){
            assert(false);  // TODO: error
        }
    }

    assert(data.nargs >= 2);
    TypeIndex result_type = ast.node(data.args[0]).inferred_type;
    for(size_t i = 1; i < data.nargs; i++){
        TypeIndex rhs_type = ast.node(data.args[1]).inferred_type;
        result_type = ts.commonParent(result_type, rhs_type);

        assert(result_type != TypeSystem::ERROR);  // TODO: error
    }

    if(result_type == data.inferred_type) return;

    data.inferred_type = result_type;
    queueNode(data.parent);
}

}  // namespace Forscape
