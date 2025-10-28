#include "expr_lambda.h"

#include "forscape_program_data.h"
#include "forscape_thread_shared_resources.h"
#include "value_algorithm.h"

namespace Forscape {

namespace Ast {

Lambda::Lambda(
        const size_t module_id,
        const Code::SymbolTable& sym_table,
        const size_t last_scope_segment_index,
        const std::vector<const Symbol*>& val_caps,
        const std::vector<const Symbol*>& ref_caps,
        size_t parameter_source_offset,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body)
    : module_id(module_id),
      sym_table(sym_table),
      last_scope_segment_index(last_scope_segment_index),
      val_caps(val_caps),
      ref_caps(ref_caps),
      parameter_source_offset(parameter_source_offset),
      type_constraints(type_constraints),
      default_args(default_args),
      body(body) {}

const Value* Lambda::evaluate(ProgramData& runtime_env) {
    // Create heap variables for value capture
    const auto& symbol_table = runtime_env.module_runtime_info[module_id].rsc->symbol_table;
    std::vector<size_t> closed_values;
    for(size_t i = 0; i < val_caps.size(); i++){
        const Symbol* sym_dest = val_caps[i];
        const Symbol* sym_src = sym_dest->shadowedVar();
        const auto& symbol_table = runtime_env.module_runtime_info[module_id].rsc->symbol_table;
        const size_t index_src = symbol_table.getIndex(sym_src);
        std::cout << "Capturing value of " << index_src << std::endl;
        const Value* symbol_value = runtime_env.getValue(module_id, index_src);

        std::cout << "Moving value to " << (i + parameter_source_offset) << std::endl;
        const size_t index_dest = symbol_table.getIndex(sym_dest);
        const size_t heap_index = runtime_env.createUpvalue(module_id, index_dest, symbol_value);
        closed_values.push_back(heap_index);
    }

    // Reference captures...
    for(size_t i = 0; i < ref_caps.size(); i++){
        const Symbol* captured_sym = ref_caps[i];
        const size_t sym_id = symbol_table.getIndex(captured_sym);
        size_t heap_index = runtime_env.getHeapIndex(module_id, sym_id);
        // DO THIS: this doesn't work!
        if(heap_index == NONE){
            heap_index = runtime_env.createUpvalue(module_id, sym_id, nullptr);
        }else{
            runtime_env.upvalues[heap_index].reference_count++;
        }
        closed_values.push_back(heap_index);
    }

    // Take parameter names
    std::vector<std::string_view> parameter_names;
    const auto& strings = runtime_env.module_runtime_info[module_id].rsc->lifted_source_str_view;
    for(size_t i = 0; i < type_constraints.size(); i++)
        parameter_names.push_back(strings[i + parameter_source_offset].toStrView());

    return new Algorithm(
        closed_values,
        module_id,
        sym_table,
        last_scope_segment_index,
        parameter_names,
        type_constraints,
        default_args,
        body);
}

}

}
