#include "stmt_import.h"

#include <forscape_project.h>
#include "forscape_thread_shared_resources.h"

namespace Forscape {

namespace Ast {

Import::Import(size_t module_id)
    : module_id(module_id) {}

void Import::execute(ProgramData& runtime_env) {
    // Since ModuleSharedResources are a read-only resource potentially used by multiple
    // thread simultaneously, this resorts to a hash lookup to determine if the module
    // is initialised in this context.
    ModuleRuntimeInfo& info = runtime_env.module_runtime_info[module_id];
    if(info.is_init) return;

    info.is_init = true;
    info.rsc->ast_root->execute(runtime_env);
}

}

}
