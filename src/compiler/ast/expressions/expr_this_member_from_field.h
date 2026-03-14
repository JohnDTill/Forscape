#ifndef FORSCAPE_EXPR_THIS_MEMBER_FROM_FIELD_H
#define FORSCAPE_EXPR_THIS_MEMBER_FROM_FIELD_H

#include <ast_template.h>

#include "typeset_selection.h"

namespace Forscape {

class Symbol;

namespace Ast {

class ReadThisMemberFromField : public Expr {
private:
    std::string_view field;
    Typeset::Selection sel;
    Expr* fallback;

public:
    ReadThisMemberFromField(
        std::string_view field, const Typeset::Selection& sel, Expr* fallback = nullptr) noexcept;
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
    virtual Value*& interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_THIS_MEMBER_FROM_FIELD_H
