#ifndef FORSCAPE_EXPR_READ_VAR_H
#define FORSCAPE_EXPR_READ_VAR_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class ReadVar : public Expr {
private:
    Symbol* symbol;

public:
    ReadVar(Symbol* symbol) noexcept;

    virtual AstNode* compile() override;

    virtual const Value* evaluate(const ProgramData& runtime_env) override;

    virtual size_t getLValue(ProgramData& runtime_env) override;

    virtual const Type* getTypeConstraint(const ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_READ_VAR_H
