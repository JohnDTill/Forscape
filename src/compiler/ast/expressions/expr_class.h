#ifndef FORSCAPE_EXPR_CLASS_H
#define FORSCAPE_EXPR_CLASS_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class ClassExpr : public Expr {
private:
    const std::vector<Expr*> member_initialisers;
    const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo> member_map;

public:
    ClassExpr(
        const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map);
    virtual Value* evaluate(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_CLASS_H
