#ifndef FORSCAPE_VALUE_ALGORITHM_H
#define FORSCAPE_VALUE_ALGORITHM_H

#include <ast_template.h>

namespace Forscape {

namespace Code {
struct ScopeSegment;
}

class Symbol;
typedef size_t KeywordId;
typedef size_t UpvalueIndex;

namespace Ast {

class Object;

class Algorithm : public Value {
public:
    std::vector<std::pair<const Symbol*, UpvalueIndex>> closure;
    const size_t num_val_cap;

    const size_t module_id;
    const std::vector<const Symbol*> scope_vars;

    std::vector<std::string_view> parameter_names;
    std::vector<Ast::Expr*> type_constraints;
    std::vector<Ast::Expr*> default_args;
    Stmt* body;
    const ParseNodePtr pn;

    Object* owning_object = nullptr;

    Algorithm(
        const std::vector<std::pair<const Symbol*, UpvalueIndex>>& closure,
        size_t num_val_cap,
        const size_t module_id,
        const std::vector<const Symbol*>& scope_vars,
        const std::vector<std::string_view>& parameter_names,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body,
        ParseNodePtr pn);

    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;

    virtual Value* call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const override;

private:
    void resolveCallArgs(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args) const;
};

}

}

#endif  // #define FORSCAPE_VALUE_ALGORITHM_H
