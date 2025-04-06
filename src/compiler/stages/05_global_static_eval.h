#ifndef GLOBAL_STATIC_EVAL_H
#define GLOBAL_STATIC_EVAL_H

#include "forscape_thread_shared_resources.h"
#include <vector>

namespace Forscape {

struct ProgramData;

namespace GlobalStaticEvaluator {

void compile(
        const volatile size_t* parse_counter,
        std::shared_ptr<ProgramData> program_data,
        ModuleSharedResources* entry_point_resources,
        std::vector<RefCountedModuleSharedResources>&& resources);

}

}

#endif  // #ifndef GLOBAL_STATIC_EVAL_H
