#include "04_local_static_eval.h"

namespace Forscape {

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    // DO THIS - this depends on sorting out the compiler environment
    // resources->ast_root = resources->ast_root->compile();

    resources->is_final = true;  // Indicate local compilation has completed
}

}
