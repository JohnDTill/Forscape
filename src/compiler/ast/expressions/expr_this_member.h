#ifndef FORSCAPE_EXPR_THIS_MEMBER_H
#define FORSCAPE_EXPR_THIS_MEMBER_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class ReadThisMember : public Expr {
private:
    std::string_view identifier;

public:
    ReadThisMember(std::string_view identifier) noexcept;
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
    virtual Value*& interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_THIS_MEMBER_H
