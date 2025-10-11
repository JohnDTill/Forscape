#include "expr_read_var.h"

#include "forscape_project.h"
#include "forscape_symbol.h"

namespace Forscape {

namespace Ast {

ReadVar::ReadVar(Symbol* symbol) noexcept
    : symbol(symbol) {}

AstNode* ReadVar::compile() {
    return this;
}

const Value* ReadVar::evaluate(const ProgramData& runtime_env) {
    const size_t instance_index = symbol->flag;
    return runtime_env.symbol_instances[instance_index].value;
}

size_t ReadVar::getLValue(ProgramData& runtime_env) {
    if(symbol->flag == NONE){
        // DO THIS: WRONG! This is so wrong it hurts. How are symbols "instantiated"?
        symbol->flag = runtime_env.symbol_instances.size();
        runtime_env.symbol_instances.resize(runtime_env.symbol_instances.size()+1);
    }

    const size_t instance_index = symbol->flag;
    return instance_index;
}

const Type* ReadVar::getTypeConstraint(const ProgramData& runtime_env) {
    const size_t instance_index = symbol->flag;
    return runtime_env.symbol_instances[instance_index].highest_type;
}

}

}
