#ifndef FORSCAPE_EXPR_READ_FIELD_H
#define FORSCAPE_EXPR_READ_FIELD_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class ReadField : public Expr {
public:
    virtual AstNode* compile() override;

    virtual const Value* evaluate(ProgramData& runtime_env) override;

    virtual const Type* getTypeConstraint(const ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_READ_FIELD_H
