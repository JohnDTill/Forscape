#include "expr_lambda.h"

#include "forscape_program_data.h"
#include "forscape_thread_shared_resources.h"
#include "value_algorithm.h"

namespace Forscape {

namespace Ast {

Lambda::Lambda(
        const size_t module_id,
        const std::vector<const Symbol*>& scope_vars,
        const std::vector<const Symbol*>& val_caps,
        const std::vector<const Symbol*> ref_creations,
        const std::vector<const Symbol*>& ref_caps,
        size_t parameter_source_offset,
        const std::vector<Ast::Expr*>& type_constraints,
        const std::vector<Ast::Expr*>& default_args,
        Stmt* body,
        ParseNodePtr pn)
    : module_id(module_id),
      scope_vars(scope_vars),
      val_caps(val_caps),
      ref_creations(ref_creations),
      ref_caps(ref_caps),
      parameter_source_offset(parameter_source_offset),
      type_constraints(type_constraints),
      default_args(default_args),
      body(body),
      pn(pn) {}

Expr* Lambda::compile(CompilerEnv& env) {
    return this;  // TODO
}

Value* Lambda::interpretValue(ProgramData& runtime_env) {
    // Create heap variables for value capture
    std::vector<std::pair<const Symbol*, UpvalueIndex>> closure;
    for(size_t i = 0; i < val_caps.size(); i++){
        const Symbol* sym_dest = val_caps[i];
        const Symbol* sym_src = sym_dest->shadowedVar();

        Value* symbol_value = runtime_env.workspace.getValue(*sym_src);
        const UpvalueIndex upvalue_index = runtime_env.workspace.createUpvalue(*sym_dest, symbol_value);
        closure.push_back({sym_dest, upvalue_index});
    }

    // Create heap variables for local upvalues
    for(const Symbol* sym : ref_creations){
        const UpvalueIndex upvalue_index = runtime_env.workspace.createUpvalue(*sym, nullptr);
        closure.push_back({sym, upvalue_index});
    }

    // Increase reference count for existing upvalues
    for(const Symbol* sym : ref_caps){
        const UpvalueIndex upvalue_index = runtime_env.workspace.getUpvalueCountedReference(*sym);
        closure.push_back({sym, upvalue_index});
    }

    // Take parameter names
    std::vector<std::string_view> parameter_names;
    const ModuleSharedResources* rsc = runtime_env.getModuleResources(module_id);
    const auto& strings = rsc->lifted_source_str_view;
    for(size_t i = 0; i < type_constraints.size(); i++)
        parameter_names.push_back(strings[i + parameter_source_offset].toStrView());

    return new Algorithm(
        closure,
        val_caps.size(),
        module_id,
        scope_vars,
        parameter_names,
        type_constraints,
        default_args,
        body,
        pn);
}

}

}
