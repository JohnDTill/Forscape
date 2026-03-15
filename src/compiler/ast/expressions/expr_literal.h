#ifndef FORSCAPE_EXPR_LITERAL_H
#define FORSCAPE_EXPR_LITERAL_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Literal : public Expr {
public:
    Value* value;
    Literal(Value* value) noexcept : value(value) {}
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
    virtual Value* constantValue() const override { return value; }
};

}

}

#endif  // #define FORSCAPE_EXPR_LITERAL_H
