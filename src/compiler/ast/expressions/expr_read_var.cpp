#include "expr_read_var.h"

#include "forscape_program_data.h"
#include "forscape_symbol.h"
#include "forscape_thread_shared_resources.h"

namespace Forscape {

namespace Ast {

ReadVar::ReadVar(const Symbol* symbol) noexcept
    : symbol(symbol) {}

const Value* ReadVar::evaluate(ProgramData& runtime_env) {
    const size_t module_id = symbol->module_id;
    const size_t symbol_index = runtime_env.module_runtime_info[module_id].rsc->symbol_table.getIndex(symbol);

    return runtime_env.getSymbolInfo(module_id, symbol_index).value;
}

const Value*& ReadVar::getLValue(ProgramData& runtime_env) {
    const size_t module_id = symbol->module_id;
    const size_t symbol_index = runtime_env.module_runtime_info[module_id].rsc->symbol_table.getIndex(symbol);

    return runtime_env.getSymbolInfo(module_id, symbol_index).value;
}

}

}
