#include "expr_read_var.h"

#include "forscape_project.h"
#include "forscape_symbol.h"

namespace Forscape {

namespace Ast {

ReadVar::ReadVar(size_t module_id, size_t symbol_id) noexcept
    : module_id(module_id), symbol_id(symbol_id) {}

const Value* ReadVar::evaluate(ProgramData& runtime_env) {
    return runtime_env.symbol_runtime_info[symbol_id].value;
}

const Value*& ReadVar::getLValue(ProgramData& runtime_env) {
    return runtime_env.symbol_runtime_info[symbol_id].value;
}

}

}
