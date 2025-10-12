#include "expr_call.h"

#include "forscape_project.h"

namespace Forscape {

namespace Ast {

Call::Call(Expr* l_value, const std::vector<Expr*> arguments)
    : l_value(l_value), arguments(arguments){}

const Value* Call::evaluate(ProgramData& runtime_env) {
    const Value*& called_value = l_value->getLValue(runtime_env);

    std::vector<const Value*> arg_vals;
    for(Expr* arg_expr : arguments)
        arg_vals.push_back(arg_expr->evaluate(runtime_env));

    // DO THIS: default arguments
    // DO THIS: keyword arguments

    return called_value->call(arg_vals);
}

}

}
