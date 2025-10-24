#include "expr_call.h"

#include "forscape_project.h"

namespace Forscape {

namespace Ast {

Call::Call(
        Expr* l_value,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<std::string_view,Expr*>>& named_args)
    : l_value(l_value), positional_args(positional_args), named_args(named_args) {}

const Value* Call::evaluate(ProgramData& runtime_env) {
    // Eventually: named args should be memoised, required to resolve during compilation,
    // and traversed by colouring

    // DO THIS: do this once per program!
    // How do you map from Module + AST node to a unique program entry?
    std::vector<size_t> named_arg_ids;
    named_arg_ids.reserve(named_args.size());
    for(const auto &[name, expr] : named_args){
        const size_t id_index = runtime_env.memoiseIdentifier(name);
        named_arg_ids.push_back(id_index);
    }

    std::vector<const Value*> positional_vals;
    positional_vals.reserve(positional_args.size());
    for(Expr* const & expr : positional_args)
        positional_vals.push_back(expr->evaluate(runtime_env));

    std::vector<std::pair<size_t, const Value*>> named_vals;
    named_vals.resize(named_args.size());
    for(size_t i = 0; i < named_args.size(); i++)
        named_vals[i] = std::make_pair(named_arg_ids[i], named_args[i].second->evaluate(runtime_env));

    const Value* called_value = l_value->evaluate(runtime_env);

    return called_value->call(runtime_env, positional_vals, named_vals);
}

}

}
