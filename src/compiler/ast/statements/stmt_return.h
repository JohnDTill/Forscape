#ifndef FORSCAPE_STMT_RETURN_H
#define FORSCAPE_STMT_RETURN_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Return : public Stmt {
private:
    Expr* expr;

public:
    Return(Expr* expr);
    Stmt* compile(CompilerEnv& env) override;
    virtual void interpreterExecute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_RETURN_H
