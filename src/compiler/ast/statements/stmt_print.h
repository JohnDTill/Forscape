#ifndef FORSCAPE_STMT_PRINT_H
#define FORSCAPE_STMT_PRINT_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Print : public Stmt {
private:
    std::vector<Expr*> children;

public:
    Print(const std::vector<Expr*>& children);
    virtual void execute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_PRINT_H
