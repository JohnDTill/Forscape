#ifndef FORSCAPE_STMT_NO_OP_H
#define FORSCAPE_STMT_NO_OP_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class NoOp : public Stmt {
public:
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_NO_OP_H
