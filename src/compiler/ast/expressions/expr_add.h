#ifndef FORSCAPE_EXPR_ADD_H
#define FORSCAPE_EXPR_ADD_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Add : public Expr {
public:
    std::vector<Expr*> args;
    Add(const std::vector<Expr*>& args) noexcept : args(args) {}
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;

private:
    static void foldConstants(std::vector<Expr*>& args);
    static Value* foldConstants(Value* lhs, Value* rhs);
};

}

}

#endif  // #define FORSCAPE_EXPR_ADD_H
