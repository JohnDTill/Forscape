#ifndef FORSCAPE_EXPR_READ_FIELD_H
#define FORSCAPE_EXPR_READ_FIELD_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class ReadField : public Expr {
private:
    Expr* lhs;
    const ParseNodePtr accessor;
    const std::string_view field_name;
    const Typeset::Selection& selection;

public:
    ReadField(
        Expr* lhs,
        ParseNodePtr accessor,
        const std::string_view& field_name,
        const Typeset::Selection& selection) noexcept;
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
    virtual Value*& interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_READ_FIELD_H
