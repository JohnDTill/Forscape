#ifndef FORSCAPE_STMT_ASSIGN_H
#define FORSCAPE_STMT_ASSIGN_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Assign : public Stmt {
private:
    Expr* lvalue;
    Expr* rvalue;

public:
    Assign(Expr* lvalue, Expr* rvalue);
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_BODY_H
