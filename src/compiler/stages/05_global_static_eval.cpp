#include "05_global_static_eval.h"

#include <chrono>
#include <thread>

#include <forscape_message.h>
#include <forscape_project.h>
#include <stmt_import.h>

namespace Forscape {

void GlobalStaticEvaluator::compile(
        const volatile size_t* parse_counter,
        std::shared_ptr<ProgramData> program_data,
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
    // for(RefCountedModuleSharedResources& resource : resources)
        // resource->abstract_syntax_tree.prepareToZipInstances();
        // Eventually: this can be parallel

    // ast_root = compile(entry_point_resources, entry_point_resources->ast_root));
    program_data->ast_root = new Ast::Import(entry_point_resources->module_id, nullptr);

    //for(;;) if(STOP_BECAUSE_PROGRAM_EDITED_EXTERNALLY) return;  // DO THIS: this is the early exit signal

    program_data->msg_queue.enqueue(Message(MT_CompilationCompleted));
}

}
