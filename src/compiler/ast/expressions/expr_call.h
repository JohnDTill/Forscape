#ifndef FORSCAPE_EXPR_CALL_H
#define FORSCAPE_EXPR_CALL_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Call : public Expr {
public:
    Expr* l_value;
    const std::vector<Expr*> positional_args;
    const std::vector<std::pair<std::string_view,Expr*>> named_args;
    const ParseNodePtr pn;

    Call(
        Expr* l_value,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<std::string_view,Expr*>>& named_args,
        const ParseNodePtr pn);
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_CALL_H
