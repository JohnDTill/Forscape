#include "expr_read_var.h"

#include "forscape_project.h"
#include "forscape_symbol.h"

namespace Forscape {

namespace Ast {

ReadVar::ReadVar(Symbol* symbol) noexcept
    : symbol(symbol) {}

const Value* ReadVar::evaluate(ProgramData& runtime_env) {
    return reinterpret_cast<const Value*>(symbol->flag);
}

const Value*& ReadVar::getLValue(ProgramData& runtime_env) {
    return *reinterpret_cast<const Value**>(&symbol->flag);
}

}

}
