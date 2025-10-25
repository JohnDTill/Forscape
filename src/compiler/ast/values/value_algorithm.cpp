#include "value_algorithm.h"

#include "forscape_program_data.h"
#include "forscape_symbol_table.h"
#include <type_algorithm.h>

namespace Forscape {

namespace Ast {

Algorithm::Algorithm(
        const std::vector<const Value*> closure_values,
        const size_t module_id,
        const Code::SymbolTable& sym_table,
        const size_t last_scope_segment_index,
        const std::vector<std::string_view>& parameter_names,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body)
    : module_id(module_id),
      sym_table(sym_table),
      last_scope_segment_index(last_scope_segment_index),
      parameter_names(parameter_names),
      type_constraints(type_constraints),
      default_args(default_args),
      body(body) {
    closed_values.resize(closure_values.size());
    for(size_t i = 0; i < closure_values.size(); i++)
        closed_values[i] = std::make_shared<const Value*>(closure_values[i]);
}

Type* Algorithm::type() const noexcept {
    return ALGORITHM_TYPE;
}

void Algorithm::toString(std::string& out) const noexcept {
    // DO THIS
    out += "Alg";
}

const Value* Algorithm::call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args) const {
    const auto [stack_offset, first_sym_offset] = createStackFrame(runtime_env);
    activateClosure(runtime_env, first_sym_offset);
    resolveCallArgs(runtime_env, positional_args, named_args, first_sym_offset);
    body->execute(runtime_env);
    removeStackFrame(runtime_env, stack_offset);

    return runtime_env.ret_val;
}

void Algorithm::activateClosure(ProgramData& runtime_env, size_t first_sym_offset) const noexcept {
    // Set value captures
    const size_t value_cap_offset = runtime_env.module_runtime_info[module_id].symbol_offset + first_sym_offset;
    for(size_t i = 0; i < closed_values.size(); i++)
        runtime_env.symbol_runtime_info[value_cap_offset + i].value = *closed_values[i].get();

    // Set reference captures
    // DO THIS
}

void Algorithm::resolveCallArgs(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        size_t first_sym_offset) const {
    // DO THIS: minimise how often memoisation is done
    std::vector<size_t> parameter_ids;
    for(const std::string_view& parameter_name : parameter_names)
        parameter_ids.push_back(runtime_env.memoiseParameterOrArgumentId(parameter_name));

    const size_t num_positional_args = positional_args.size();
    const size_t num_parameters = parameter_ids.size();

    if(num_positional_args > num_parameters){
        // DO THIS: ERROR: too many arguments supplied
    }

    // Set positional arguments
    for(size_t i = 0; i < num_positional_args; i++)
        runtime_env.parameter_info[parameter_ids[i]].expr = positional_args[i];

    // Parameters not set by positional arguments are uninitialised
    for(size_t i = num_positional_args; i < num_parameters; i++)
        runtime_env.parameter_info[parameter_ids[i]].expr = nullptr;

    // Set parameters from keyword arguments
    for(const auto& [id, expr] : named_args){
        Expr*& dest = runtime_env.parameter_info[id].expr;
        if(dest != nullptr){
            // DO THIS: ERROR: overwritting parameter which is already set
        }
        dest = expr;

        // Note: `id` may not be in `parameter_ids` if a keyword argument is supplied
        // for a non-existant parameter. This is checked later in O(n) time.
    }

    // Set parameters from default arguments
    const size_t num_default_args = default_args.size();
    const size_t num_non_default_args = num_parameters - num_default_args;
    for(size_t i = 0; i < num_default_args; i++){
        Expr*& dest = runtime_env.parameter_info[parameter_ids[num_non_default_args + i]].expr;
        if(dest == nullptr) dest = default_args[i];
    }

    // Ensure every parameter has been set
    std::vector<Expr*> parameter_expressions;
    parameter_expressions.resize(num_parameters);
    size_t unset_index = NONE;  // An error for bad keyword args is more helpful than an error
                                // for unset parameters, so hold off on reporting.
    for(size_t i = num_parameters; i-->0;){
        Expr*& expr = runtime_env.parameter_info[parameter_ids[i]].expr;
        if(expr == nullptr) unset_index = i;
        parameter_expressions[i] = expr;
        expr = nullptr;
    }

    // Ensure every keyword arg corresponded to a parameter
    for(const auto& [id, expr] : named_args){
        Expr*& dest = runtime_env.parameter_info[id].expr;
        if(dest != nullptr){
            // DO THIS: ERROR: named argument does not exist in function signature
        }
    }

    // Evaluate arguments and set parameters
    const size_t parameter_offset = runtime_env.module_runtime_info[module_id].symbol_offset
        + first_sym_offset + closed_values.size();
    for(size_t i = 0; i < num_parameters; i++){
        const Value* val = parameter_expressions[i]->evaluate(runtime_env);
        runtime_env.symbol_runtime_info[parameter_offset + i].value = val;
    }
}

std::pair<size_t, size_t> Algorithm::createStackFrame(ProgramData& runtime_env) const {
    // While the typical pattern would be to map each symbol to a stack slot, this differs
    // by mapping each symbol to a persistent slot, and the outer lexical scopes are backed
    // up in the stack.
    const size_t stack_offset = runtime_env.stack.size();
    const size_t sym_map_offset = runtime_env.module_runtime_info[module_id].symbol_offset;
    size_t sym_begin DEBUG_INIT_NONE;
    for(size_t i = last_scope_segment_index; i != NONE;){

        const size_t sym_end = sym_table.scope_segments[i+1].first_sym_index;
        sym_begin = sym_table.scope_segments[i].first_sym_index;
        const auto& scope_segment = sym_table.scope_segments[i];
        for(size_t sym_index = sym_end; sym_index-->sym_begin;){
            const size_t symbol_slot = runtime_env.symbol_to_runtime_info_map[sym_map_offset + sym_index];
            const Value* val = runtime_env.symbol_runtime_info[symbol_slot].value;
            runtime_env.stack.push_back(val);

            #ifndef NDEBUG
            runtime_env.symbol_runtime_info[symbol_slot].value = nullptr;
            #endif
        }

        i = scope_segment.prev_lexical_segment_index;
    }

    return {stack_offset, sym_begin};
}

void Algorithm::removeStackFrame(ProgramData& runtime_env, size_t stack_offset) const noexcept {
    // Restore the values from the outer lexical scope
    const size_t sym_map_offset = runtime_env.module_runtime_info[module_id].symbol_offset;
    size_t moving_offset = 0;
    for(size_t i = last_scope_segment_index; i != NONE;){

        const size_t sym_end = sym_table.scope_segments[i+1].first_sym_index;
        const size_t sym_begin = sym_table.scope_segments[i].first_sym_index;
        const auto& scope_segment = sym_table.scope_segments[i];

        for(size_t sym_index = sym_end; sym_index-->sym_begin;){
            const size_t symbol_slot = runtime_env.symbol_to_runtime_info_map[sym_map_offset + sym_index];
            runtime_env.symbol_runtime_info[symbol_slot].value = runtime_env.stack[stack_offset + moving_offset++];
        }

        i = scope_segment.prev_lexical_segment_index;
    }
    runtime_env.stack.resize(stack_offset);
}

}

}
