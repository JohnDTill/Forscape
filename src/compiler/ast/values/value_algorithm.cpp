#include "value_algorithm.h"

#include "forscape_program_data.h"
#include "forscape_symbol_table.h"
#include <type_algorithm.h>

namespace Forscape {

namespace Ast {

Algorithm::Algorithm(
        const std::vector<std::pair<const Symbol*, UpvalueIndex>>& closure,
        size_t num_val_cap,
        const size_t module_id,
        const std::vector<const Symbol*>& scope_vars,
        const std::vector<std::string_view>& parameter_names,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body,
        ParseNodePtr pn)
    : closure(closure),
      num_val_cap(num_val_cap),
      module_id(module_id),
      scope_vars(scope_vars),
      parameter_names(parameter_names),
      type_constraints(type_constraints),
      default_args(default_args),
      body(body),
      pn(pn) {}

Type* Algorithm::type() const noexcept {
    return ALGORITHM_TYPE;
}

void Algorithm::toString(std::string& out) const noexcept {
    // DO THIS
    out += "Alg";
}

Value* Algorithm::call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const {
    runtime_env.workspace.backupScopeValues(scope_vars);
    resolveCallArgs(runtime_env, positional_args, named_args);

    runtime_env.pushCallFrame(call_site_pn, pn);
    if(owning_object) runtime_env.pushObject(*owning_object);
    body->interpreterExecute(runtime_env);
    runtime_env.workspace.restoreScopeValues(scope_vars);
    runtime_env.popCallFrame(DEBUG_ONLY(call_site_pn)  DEBUG_ARG(pn));
    if(owning_object) runtime_env.popObject();

    return runtime_env.ret_val;
}

void Algorithm::resolveCallArgs(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<KeywordId, Expr*>>& named_args) const {
    // DO THIS: are parameters as upvalues handled correctly?

    // DO THIS: minimise how often memoisation is done
    std::vector<KeywordId> parameter_ids;
    for(const std::string_view& parameter_name : parameter_names)
        parameter_ids.push_back(runtime_env.workspace.memoiseKeyword(parameter_name));

    const size_t num_positional_args = positional_args.size();
    const size_t num_parameters = parameter_ids.size();

    if(num_positional_args > num_parameters){
        // DO THIS: ERROR: too many arguments supplied
    }

    // Set positional arguments
    for(size_t i = 0; i < num_positional_args; i++)
        runtime_env.workspace.setParameter(parameter_ids[i], positional_args[i]);

    // Parameters not set by positional arguments are uninitialised
    for(size_t i = num_positional_args; i < num_parameters; i++)
        runtime_env.workspace.clearParameter(parameter_ids[i]);

    // Set parameters from keyword arguments
    for(const auto& [id, expr] : named_args)
        if(!runtime_env.workspace.initialiseParameter(id, expr)){
            // DO THIS: ERROR: overwritting parameter which is already set
        }
        // Note: `id` may not be in `parameter_ids` if a keyword argument is supplied
        // for a non-existant parameter. This is checked later in O(n) time.

    // Set parameters from default arguments
    const size_t num_default_args = default_args.size();
    const size_t num_non_default_args = num_parameters - num_default_args;
    for(size_t i = 0; i < num_default_args; i++){
        const KeywordId parameter_id = parameter_ids[num_non_default_args + i];
        runtime_env.workspace.initialiseParameter(parameter_id, default_args[i]);
    }

    // Ensure every parameter has been set
    std::vector<Expr*> parameter_expressions;
    parameter_expressions.resize(num_parameters);
    KeywordId unset_index = NONE;  // An error for bad keyword args is more helpful than an error
                                // for unset parameters, so hold off on reporting.
    for(size_t i = num_parameters; i-->0;)
        if(!runtime_env.workspace.removeParameter(parameter_ids[i], parameter_expressions[i]))
            unset_index = i;

    // Ensure every keyword arg corresponded to a parameter
    for(const auto& [id, expr] : named_args)
        if(runtime_env.workspace.hasValue(id)){
            // DO THIS: ERROR: named argument does not exist in function signature
        }

    // Evaluate arguments and set parameters
    for(size_t i = 0; i < num_parameters; i++){
        Value* val = parameter_expressions[i]->interpretValue(runtime_env);
        runtime_env.workspace.setValue(*scope_vars[i + num_val_cap], val);
    }
}

}

}
