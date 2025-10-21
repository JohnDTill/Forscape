#include "expr_lambda.h"

#include "value_algorithm.h"

namespace Forscape {

namespace Ast {

Lambda::Lambda(
        const size_t module_id,
        const Code::SymbolTable& sym_table,
        const size_t last_scope_segment_index,
        const std::vector<const Symbol*>& val_caps,
        const std::vector<const Symbol*>& ref_caps,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body)
    : module_id(module_id),
      sym_table(sym_table),
      last_scope_segment_index(last_scope_segment_index),
      val_caps(val_caps),
      ref_caps(ref_caps),
      type_constraints(type_constraints),
      default_args(default_args),
      body(body) {}

const Value* Lambda::evaluate(ProgramData& runtime_env) {
    // DO THIS: create closure (need to manage symbol slot lifetimes)
    std::vector<const Value*> closed_values;

    return new Algorithm(
        closed_values,
        module_id,
        sym_table,
        last_scope_segment_index,
        type_constraints,
        default_args,
        body);
}

}

}
