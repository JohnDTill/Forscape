#ifndef FORSCAPE_STMT_NO_OP_H
#define FORSCAPE_STMT_NO_OP_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class NoOp : public Stmt {
public:
    Stmt* compile(CompilerEnv& env) override;
    virtual void interpreterExecute(ProgramData& runtime_env) override;
};

extern NoOp* NO_OP;

}

}

#endif  // #define FORSCAPE_STMT_NO_OP_H
