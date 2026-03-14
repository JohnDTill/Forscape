#ifndef FORSCAPE_STMT_ASSIGN_H
#define FORSCAPE_STMT_ASSIGN_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Assign : public Stmt {
private:
    ParseNodePtr lhs_pn;
    Expr* lvalue;
    Expr* rvalue;

public:
    Assign(ParseNodePtr lhs_pn, Expr* lvalue, Expr* rvalue);
    Stmt* compile(CompilerEnv& env) override;
    virtual void interpreterExecute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_BODY_H
