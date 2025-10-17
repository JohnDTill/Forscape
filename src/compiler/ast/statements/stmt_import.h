#ifndef FORSCAPE_STMT_IMPORT_H
#define FORSCAPE_STMT_IMPORT_H

#include "forscape_thread_shared_resources.h"
#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Import : public Stmt {
private:
    const ModuleSharedResources* module_rsc;

public:
    Import(const ModuleSharedResources* module_rsc);
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_IMPORT_H
