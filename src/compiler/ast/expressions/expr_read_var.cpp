#include "expr_read_var.h"

#include "forscape_program_data.h"
#include "forscape_symbol.h"
#include "forscape_thread_shared_resources.h"

namespace Forscape {

namespace Ast {

ReadVar::ReadVar(const Symbol* symbol) noexcept
    : symbol(symbol) {}

Expr* ReadVar::compile(CompilerEnv& env) {
    // if(symbol->is_const)  // TODO: constant propogation

    return this;
}

Value* ReadVar::interpretValue(ProgramData& runtime_env) {
    return runtime_env.workspace.getValue(*symbol);
}

Value*& ReadVar::interpretLValue(ProgramData& runtime_env, ParseNodePtr) {
    // DO THIS: how much do you need l-values?
    return runtime_env.workspace.getLValue(*symbol);
}

}

}
