#ifndef FORSCAPE_EXPR_CLASS_H
#define FORSCAPE_EXPR_CLASS_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class ClassExpr : public Expr {
private:
    std::vector<Stmt*> members;

public:
    ClassExpr(const std::vector<Stmt*>& members);
    virtual const Value* evaluate(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_CLASS_H
