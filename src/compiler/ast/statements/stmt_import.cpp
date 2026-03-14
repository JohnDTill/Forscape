#include "stmt_import.h"

#include <forscape_project.h>
#include "forscape_thread_shared_resources.h"

namespace Forscape {

namespace Ast {

Import::Import(size_t module_id, ParseNodePtr pn)
    : module_id(module_id), pn(pn) {}

Stmt* Import::compile(CompilerEnv& env) {
    return this;  // TODO: how does module initialisation work?
}

void Import::interpreterExecute(ProgramData& runtime_env) {
    // Since ModuleSharedResources are a read-only resource potentially used by multiple
    // thread simultaneously, this resorts to a hash lookup to determine if the module
    // is initialised in this context.
    if(runtime_env.isModuleInitialised(module_id)) return;
    runtime_env.setModuleInitialised(module_id);

    const ModuleSharedResources* rsc = runtime_env.getModuleResources(module_id);
    ParseNodePtr dest_root_pn = rsc->parse_tree.getRootPtr();
    runtime_env.pushCallFrame(pn, dest_root_pn);

    if(rsc->first_error != nullptr){
        runtime_env.terminateWithRuntimeError(*rsc->first_error);
    }else{
        rsc->ast_root->interpreterExecute(runtime_env);
    }

    runtime_env.popCallFrame(DEBUG_ONLY(pn)  DEBUG_ARG(dest_root_pn));
}

}

}
