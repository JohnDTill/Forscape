#ifndef FORSCAPE_EXPR_READ_VAR_H
#define FORSCAPE_EXPR_READ_VAR_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class ReadVar : public Expr {
private:
    const Symbol* symbol;

public:
    ReadVar(const Symbol* symbol) noexcept;
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
    virtual Value*& interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_READ_VAR_H
