#include "05_global_static_eval.h"

#include <chrono>
#include <thread>

namespace Forscape {

void GlobalStaticEvaluator::compile(
        const volatile size_t* parse_counter,
        std::shared_ptr<AbstractSyntaxTree> program_ast,
        const std::vector<RefCountedModuleSharedResources>&& resources) {
    const size_t entry_counter = *parse_counter;
    std::cout << "Global thread started at " << entry_counter << std::endl;

    // DO THIS: make this carry-on from the first worker thread, to prevent unnecessary thread creation

    #define STOP_BECAUSE_PROGRAM_EDITED_EXTERNALLY (*parse_counter != entry_counter)

    for(bool waiting_on_resources = true;
        waiting_on_resources;
        std::this_thread::sleep_for(std::chrono::milliseconds(1))){

        if(STOP_BECAUSE_PROGRAM_EDITED_EXTERNALLY) return;

        bool all_ready = true;
        for(const RefCountedModuleSharedResources& resource : resources)
            all_ready &= resource->is_final;
        waiting_on_resources = !all_ready;
    }

    std::cout << "Global thread really starting" << std::endl;

    while(*parse_counter == entry_counter) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    //for(;;) if(parse_counter != entry_counter) return;  // DO THIS: this is the early exit signal

    std::cout << "Global thread ended" << std::endl;
}

}
