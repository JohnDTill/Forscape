#ifndef FORSCAPE_STMT_ASSIGN_H
#define FORSCAPE_STMT_ASSIGN_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Assign : public Stmt {
public:
    Assign(AstNode* lvalue, AstNode* rvalue);
    virtual AstNode* compile() override;
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_BODY_H
