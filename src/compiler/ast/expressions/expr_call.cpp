#include "expr_call.h"

#include "forscape_project.h"

namespace Forscape {

namespace Ast {

Call::Call(
        Expr* l_value,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<ParseNodePtr,Expr*>>& named_args)
    : l_value(l_value), positional_args(positional_args), named_args(named_args) {}

const Value* Call::evaluate(ProgramData& runtime_env) {
    // Eventually: named args should be memoised, required to resolve during compilation,
    // and traversed by colouring

    const Value* called_value = l_value->evaluate(runtime_env);

    return called_value->call(runtime_env, positional_args, named_args);
}

}

}
