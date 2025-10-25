#ifndef FORSCAPE_VALUE_ALGORITHM_H
#define FORSCAPE_VALUE_ALGORITHM_H

#include <ast_template.h>

namespace Forscape {

namespace Code {
struct ScopeSegment;
}

class Symbol;

namespace Ast {

class Algorithm : public Value {
public:
    std::vector<std::shared_ptr<const Value*>> closed_values;

    const size_t module_id;
    const Code::SymbolTable& sym_table;
    const size_t last_scope_segment_index;

    std::vector<std::string_view> parameter_names;
    std::vector<Ast::Expr*> type_constraints;
    std::vector<Ast::Expr*> default_args;
    Stmt* body;

    Algorithm(
        const std::vector<const Value*> closure_values,
        const size_t module_id,
        const Code::SymbolTable& sym_table,
        const size_t last_scope_segment_index,
        const std::vector<std::string_view>& parameter_names,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body);

    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;

    virtual const Value* call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args) const override;

private:
    void activateClosure(ProgramData& runtime_env, size_t first_sym_offset) const noexcept;
    void resolveCallArgs(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        size_t first_sym_offset) const;
    std::pair<size_t, size_t> createStackFrame(ProgramData& runtime_env) const;
    void removeStackFrame(ProgramData& runtime_env, size_t stack_offset) const noexcept;
};

}

}

#endif  // #define FORSCAPE_VALUE_ALGORITHM_H
