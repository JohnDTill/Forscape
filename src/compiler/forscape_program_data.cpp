#include "forscape_program_data.h"

namespace Forscape {

SymbolRuntimeInfo& ProgramData::getSymbolInfo(size_t module_id, size_t symbol_id) noexcept {
    const size_t global_index = module_runtime_info[module_id].symbol_offset + symbol_id;
    const size_t unique_index = symbol_to_runtime_info_map[global_index];
    assert(unique_index < symbol_runtime_info.size());

    return symbol_runtime_info[unique_index];
}

size_t ProgramData::memoiseParameterOrArgumentId(std::string_view str) {
    const auto [it, success] = memoised_identifiers.insert({str, parameter_info.size()});
    if(success) parameter_info.push_back(ParameterInfo());

    return it->second;
}

}
