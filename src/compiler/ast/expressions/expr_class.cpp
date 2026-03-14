#include "expr_class.h"

#include "forscape_program_data.h"
#include "value_class.h"

namespace Forscape {

namespace Ast {

ClassExpr::ClassExpr(
        const std::vector<Ast::Expr*>& parent_exprs,
        const std::vector<Typeset::Selection>& parent_selections,
        const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map)
    : parent_exprs(parent_exprs), parent_selections(parent_selections), member_map(member_map) {}

Expr* ClassExpr::compile(CompilerEnv& env) {
    return this;  // TODO
}

Value* ClassExpr::interpretValue(ProgramData& runtime_env){
    std::vector<Class*> parent_values;
    for(Expr* parent_expr : parent_exprs){
        Value* parent_value = parent_expr->interpretValue(runtime_env);
        // DO THIS: type checking of parents
        //if(parent_value->type() != TYPE_CLASS){
        //    runtime_env.terminateWithRuntimeError(...)
        //}
        // This probably shouldn't halt compilation for the sake of the code model

        parent_values.push_back(debug_cast<Class*>(parent_value));
    }

    Class* declared_class = new Class(member_map);
    declared_class->resolveInheritance(runtime_env, parent_values, parent_selections);

    return declared_class;
}

}

}
