#include "stmt_import.h"

#include <forscape_project.h>

namespace Forscape {

namespace Ast {

Import::Import(const ModuleSharedResources* module_rsc)
    : module_rsc(module_rsc) {}

void Import::execute(ProgramData& runtime_env) {
    // Since ModuleSharedResources are a read-only resource potentially used by multiple
    // thread simultaneously, this resorts to a hash lookup to determine if the module
    // is initialised in this context.
    ModuleRuntimeInfo& info = runtime_env.module_runtime_info[module_rsc->module_id];
    if(info.is_init) return;

    info.is_init = true;
    module_rsc->ast_root->execute(runtime_env);
}

}

}
