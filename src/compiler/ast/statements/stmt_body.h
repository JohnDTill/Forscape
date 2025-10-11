#ifndef FORSCAPE_STMT_BODY_H
#define FORSCAPE_STMT_BODY_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Body : public Stmt {
public:
    virtual AstNode* compile() override;
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_BODY_H
