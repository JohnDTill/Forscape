#include "expr_call.h"

#include "forscape_project.h"

namespace Forscape {

namespace Ast {

Call::Call(Expr* l_value, const std::vector<Expr*> arguments)
    : l_value(l_value), arguments(arguments){}

AstNode* Call::compile() {
    return this;  // DO THIS
}

const Value* Call::evaluate(ProgramData& runtime_env) {
    const size_t value_index = l_value->getLValue(runtime_env);
    const Value* called_value = runtime_env.symbol_instances[value_index].value;

    // DO THIS: this should really be a list of values, but fundamentally I need
    // a clearer picture of the design.
    return called_value->call(arguments);
}

const Type* Call::getTypeConstraint(const ProgramData& runtime_env) {
    // DO THIS - what?
}

}

}
