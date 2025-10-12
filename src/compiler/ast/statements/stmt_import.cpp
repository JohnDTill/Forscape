#include "stmt_import.h"

#include <forscape_project.h>

namespace Forscape {

namespace Ast {

Import::Import(const Module* module)
    : module(module) {}

void Import::execute(ProgramData& runtime_env) {
    // Since ModuleSharedResources are a read-only resource potentially used by multiple
    // thread simultaneously, this resorts to a hash lookup to determine if the module
    // is initialised in this context.
    const auto it = runtime_env.module_runtime_info.find(module);
    if(it == runtime_env.module_runtime_info.cend()) return;
    if(it->second.is_init) return;

    it->second.is_init = true;
    it->second.rsc->ast_root->execute(runtime_env);
}

}

}
