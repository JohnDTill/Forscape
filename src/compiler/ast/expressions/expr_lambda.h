#ifndef FORSCAPE_EXPR_LAMBDA_H
#define FORSCAPE_EXPR_LAMBDA_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class Lambda : public Expr {
public:
    const size_t module_id;
    const std::vector<const Symbol*> scope_vars;
    const std::vector<const Symbol*> val_caps;
    const std::vector<const Symbol*> ref_creations;
    const std::vector<const Symbol*> ref_caps;
    const size_t parameter_source_offset;
    std::vector<Ast::Expr*> type_constraints;
    std::vector<Ast::Expr*> default_args;
    Stmt* body;
    const ParseNodePtr pn;

    Lambda(
        const size_t module_id,
        const std::vector<const Symbol*>& scope_vars,
        const std::vector<const Symbol*>& val_caps,
        const std::vector<const Symbol*> ref_creations,
        const std::vector<const Symbol*>& ref_caps,
        size_t parameter_source_offset,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body,
        ParseNodePtr pn);

    virtual Expr* compile(CompilerEnv& env) override;
    virtual Value* interpretValue(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_LAMBDA_H
