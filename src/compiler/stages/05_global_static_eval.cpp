#include "05_global_static_eval.h"

#include <chrono>
#include <thread>

namespace Forscape {

static AstNode compile(AbstractSyntaxTree& program_ast, ModuleSharedResources* active_model, AstNode node){
    const auto& data = active_model->abstract_syntax_tree.getConstStruct(node);

    switch (data.op) {
        default:
            const size_t num_children = data.num_children;

            Value value = NONE;  // DO THIS: copy the CAS values!

            AstNode node = program_ast.addNode(
                data.op, data.parse_node, value, num_children);

            for(size_t i = 0; i < num_children; i++){
                AstNode module_child = data.children[i];
                if(module_child == NONE) continue;
                AstNode child_ast_node = compile(program_ast, active_model, module_child);
                program_ast.setChild(node, i, child_ast_node);
            }

            return node;
    }
}

void GlobalStaticEvaluator::compile(
        const volatile size_t* parse_counter,
        std::shared_ptr<AbstractSyntaxTree> program_ast,
        ModuleSharedResources* entry_point_resources,
        std::vector<RefCountedModuleSharedResources>&& resources) {
    const size_t entry_counter = *parse_counter;

    // DO THIS: make this carry-on from the first worker thread, to prevent unnecessary thread creation

    #define STOP_BECAUSE_PROGRAM_EDITED_EXTERNALLY (*parse_counter != entry_counter)

    // Wait on the individual modules to complete
    for(bool waiting_on_resources = true;
        waiting_on_resources;
        std::this_thread::sleep_for(std::chrono::milliseconds(1))){

        if(STOP_BECAUSE_PROGRAM_EDITED_EXTERNALLY) return;

        bool all_ready = true;
        for(const RefCountedModuleSharedResources& resource : resources)
            all_ready &= resource->is_final;
        waiting_on_resources = !all_ready;
    }

    // Prepare to combine the module ASTs into the program master AST
    for(RefCountedModuleSharedResources& resource : resources)
        resource->abstract_syntax_tree.finalise();

    // DO THIS: create the whole program AST from the module ASTs

    while(*parse_counter == entry_counter) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    //for(;;) if(parse_counter != entry_counter) return;  // DO THIS: this is the early exit signal
}

}
