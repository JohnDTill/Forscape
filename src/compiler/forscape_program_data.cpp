#include "forscape_program_data.h"

namespace Forscape {

size_t ProgramData::getSymbolUniqueIndex(size_t module_id, size_t symbol_id) const noexcept {
    const size_t global_index = module_runtime_info[module_id].symbol_offset + symbol_id;
    const size_t unique_index = symbol_to_runtime_info_map[global_index];
    assert(unique_index < symbol_runtime_info.size());

    return unique_index;
}

SymbolRuntimeInfo& ProgramData::getSymbolInfo(size_t module_id, size_t symbol_id) noexcept {
    return symbol_runtime_info[getSymbolUniqueIndex(module_id, symbol_id)];
}

const Ast::Value* ProgramData::getValue(size_t module_id, size_t symbol_id) const noexcept {
    const SymbolRuntimeInfo& info = symbol_runtime_info[getSymbolUniqueIndex(module_id, symbol_id)];
    assert(!info.is_upvalue);

    return info.data.value;
}

size_t ProgramData::getHeapIndex(size_t module_id, size_t symbol_id) const noexcept {
    const SymbolRuntimeInfo& info = symbol_runtime_info[getSymbolUniqueIndex(module_id, symbol_id)];
    assert(info.is_upvalue);

    return info.data.upvalue_index;
}

size_t ProgramData::createUpvalue(size_t module_id, size_t symbol_id, const Ast::Value* value) {
    const size_t symbol_index = getSymbolUniqueIndex(module_id, symbol_id);
    SymbolRuntimeInfo& symbol_info = symbol_runtime_info[symbol_index];
    assert(symbol_info.is_upvalue);

    size_t heap_index;
    if(available_upvalue_indices.empty()){
        heap_index = upvalues.size();
        upvalues.push_back(UpvalueInfo());
    }else{
        heap_index = available_upvalue_indices.back();
        available_upvalue_indices.pop_back();
    }
    symbol_info.data.upvalue_index = heap_index;

    UpvalueInfo& entry = upvalues[symbol_info.data.upvalue_index];
    entry.value = value;
    entry.unique_symbol_index = symbol_index;

    return heap_index;
}

size_t ProgramData::memoiseParameterOrArgumentId(std::string_view str) {
    const auto [it, success] = memoised_identifiers.insert({str, parameter_info.size()});
    if(success) parameter_info.push_back(ParameterInfo());

    return it->second;
}

}
