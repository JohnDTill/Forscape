#ifndef FORSCAPE_STMT_IMPORT_H
#define FORSCAPE_STMT_IMPORT_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Import : public Stmt {
private:
    const size_t module_id;

public:
    Import(size_t module_id);
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_IMPORT_H
