#ifndef FORSCAPE_EXPR_CLASS_H
#define FORSCAPE_EXPR_CLASS_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class ClassExpr : public Expr {
private:
    std::vector<Ast::Expr*> parent_exprs;
    std::vector<Typeset::Selection> parent_selections;
    const std::vector<Expr*> member_initialisers;
    const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo> member_map;

public:
    ClassExpr(
        const std::vector<Ast::Expr*>& parent_exprs,
        const std::vector<Typeset::Selection>& parent_selections,
        const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map);
    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_CLASS_H
