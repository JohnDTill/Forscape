#ifndef FORSCAPE_STMT_IMPORT_H
#define FORSCAPE_STMT_IMPORT_H

#include "forscape_thread_shared_resources.h"
#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Import : public Stmt {
private:
    const Module* module;  // Note it is unsafe to access this directly!

public:
    Import(const Module* module);
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_IMPORT_H
