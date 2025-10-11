#ifndef FORSCAPE_EXPR_LITERAL_H
#define FORSCAPE_EXPR_LITERAL_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Literal : public Expr {
public:
    const Value* const value;
    Literal(const Value* value) noexcept : value(value) {}

    virtual AstNode* compile() override;

    virtual const Value* evaluate(const ProgramData& runtime_env) override;

    virtual const Type* getTypeConstraint(const ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_LITERAL_H
