#include "value_algorithm.h"

#include "forscape_project.h"
#include <type_algorithm.h>

namespace Forscape {

namespace Ast {

Algorithm::Algorithm(
        const std::vector<const Value*> closure_values,
        const size_t module_id,
        const Code::SymbolTable& sym_table,
        const size_t last_scope_segment_index,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body)
    : module_id(module_id),
      sym_table(sym_table),
      last_scope_segment_index(last_scope_segment_index),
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
        const std::vector<const Value*>& positional_args,
        const std::vector<std::pair<size_t, const Value*>>& named_args) const {
    const size_t stack_offset = createStackFrame(runtime_env);

    // DO THIS: activate closures

    // DO THIS: verify the arguments, supplement args with default args, parse keyword args

    // There are n non-default parameters, m default parameters,
    // p positional parameters, and k named_args.

    // For the p positional parameters, set values
    // For the k named_args, set values and colour nodes as 1
    // For the n non-default parameters, confirm values are set, colour as 0
    // For the m default parameters, do default if value unset, colour as 0
    // For the k named_args, confirm all 0

    // Except you want to verify signature before any evaluation...

    body->execute(runtime_env);

    removeStackFrame(runtime_env, stack_offset);

    return runtime_env.ret_val;
}

size_t Algorithm::createStackFrame(ProgramData& runtime_env) const {
    const size_t stack_offset = runtime_env.stack.size();
    const size_t sym_map_offset = runtime_env.module_runtime_info[module_id].symbol_offset;
    for(size_t i = last_scope_segment_index; i != NONE;){

        const size_t sym_end = sym_table.scope_segments[i+1].first_sym_index;
        const size_t sym_begin = sym_table.scope_segments[i].first_sym_index;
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

    return stack_offset;
}

void Algorithm::removeStackFrame(ProgramData& runtime_env, size_t stack_offset) const noexcept {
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
