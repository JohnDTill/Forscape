#ifndef GLOBAL_STATIC_EVAL_H
#define GLOBAL_STATIC_EVAL_H

#include "forscape_thread_shared_resources.h"
#include <vector>

namespace Forscape {

namespace GlobalStaticEvaluator {

void compile(
        const volatile size_t* parse_counter,
        std::shared_ptr<AbstractSyntaxTree> program_ast,
        ModuleSharedResources* entry_point_resources,
        const std::vector<RefCountedModuleSharedResources>&& resources);

}

}

#endif  // #ifndef GLOBAL_STATIC_EVAL_H
