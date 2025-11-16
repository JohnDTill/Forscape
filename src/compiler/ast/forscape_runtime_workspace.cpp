#include "forscape_runtime_workspace.h"

namespace Forscape {

Workspace::Workspace(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id) noexcept : rsc_map(rsc_map) {
    // The asynchronous thread scheduling philosophy means multiple interpreter instances may simultaneously
    // access the same Module. Therefore, Modules must be read-only during compilation and execution.
    // We need a way to map Module + Symbol => SymbolRuntimeInfo.
    //
    // One obvious way is a dictionary, which would work, but have a large constant cost.
    // Instead, we can use two layers of indexing to map ModuleIndex + SymbolIndex => GlobalIndex which does not
    // follow Symbol aliases, then a second map GlobalIndex => UniqueIndex which does account for aliasing.
    //
    // The first layer is necessary because the inter-module linking of aliased symbols is allowed to change
    // asynchronously within the lifetime of a ModuleRuntimeInfo, so the UniqueIndex cannot be written
    // on the Symbol. However, the ModuleIndex will never change in the Module lifetime, and
    // the ModuleRuntimeInfo is finished populating the symbol table, so
    // ModuleIndex + SymbolIndex => GlobalIndex is possible.

    // Create a mapping from module symbol indices to a global index
    // This is just the module accumulated symbol offset plus the local symbol offset

    module_global_index_start.resize(max_module_id+1);
    size_t num_program_symbols = 0;
    for(const auto& module : modules){
        module_global_index_start[module->module_id] = num_program_symbols;
        num_program_symbols += module->symbols().size();
    }
    std::vector<size_t> map_from_original_symbols_to_runtime_info_slots;
    map_from_original_symbols_to_runtime_info_slots.resize(num_program_symbols, NONE);

    // Create a mapping from symbol global index to a single slot shared for all aliases
    #ifndef NDEBUG
    FORSCAPE_UNORDERED_MAP<const Symbol*, size_t> debug_map;
    #endif

    symbol_global_index_to_unique_index_map.resize(num_program_symbols);
    size_t num_unique_symbols = 0;
    for(const auto& aliased_module : modules){
        const size_t aliased_module_offset = module_global_index_start[aliased_module->module_id];
        for(size_t aliased_symbol_index = 0;
            aliased_symbol_index < aliased_module->symbols().size();
            aliased_symbol_index++){
            const Symbol* aliased_symbol = &aliased_module->symbols()[aliased_symbol_index];
            if(aliased_symbol->module_id != aliased_module->module_id)
                continue;  // References to modules aren't included
            const size_t aliased_global_index = aliased_module_offset + aliased_symbol_index;

            const Symbol* original_symbol = aliased_symbol->getOriginalSymbol();
            const size_t original_module_index = original_symbol->module_id;
            const ModuleSharedResources* original_module = rsc_map[original_module_index];
            const size_t original_module_offset = module_global_index_start[original_module_index];
            const size_t original_symbol_index = original_module->symbol_table.getIndex(original_symbol);
            const size_t original_global_index = original_module_offset + original_symbol_index;

            if(map_from_original_symbols_to_runtime_info_slots[original_global_index] == NONE){
                assert(debug_map.find(original_symbol) == debug_map.end());
                assert(debug_map.insert({original_symbol, num_unique_symbols}).second);
                assert(debug_map[original_symbol] == num_unique_symbols);

                map_from_original_symbols_to_runtime_info_slots[original_global_index] =
                    num_unique_symbols++;

                #ifndef NDEBUG
                symbol_runtime_info.push_back(SymbolRuntimeInfo());
                symbol_runtime_info.back().debug_symbol = original_symbol;
                #endif
            }

            const size_t unique_index = map_from_original_symbols_to_runtime_info_slots[original_global_index];
            symbol_global_index_to_unique_index_map[aliased_global_index] = unique_index;

            assert(unique_index < symbol_runtime_info.size());
            assert(symbol_runtime_info[unique_index].debug_symbol == original_symbol);
            assert(debug_map[original_symbol] == unique_index);
            assert(aliased_symbol == original_symbol
                   || debug_map.insert({aliased_symbol, unique_index}).second);
        }
    }
    symbol_runtime_info.resize(num_unique_symbols);
}

Ast::Value* Workspace::getValue(const Symbol& sym) {
    const SymbolRuntimeInfo& info = getSymbolRuntimeInfo(sym);

    if(sym.is_closure_nested){
        const size_t upvalue_index = info.data.upvalue_index;
        return heap.getUpvalue(upvalue_index  DEBUG_ARG(&sym));
    }else{
        return info.data.value;
    }
}

Ast::Value*& Workspace::getLValue(const Symbol& sym) {
    SymbolRuntimeInfo& info = getSymbolRuntimeInfo(sym);

    if(sym.is_closure_nested){
        const size_t upvalue_index = info.data.upvalue_index;
        return heap.getLUpvalue(upvalue_index  DEBUG_ARG(&sym));
    }else{
        return info.data.value;
    }
}

void Workspace::setValue(const Symbol& sym, Ast::Value* value){
    SymbolRuntimeInfo& info = getSymbolRuntimeInfo(sym);

    if(sym.is_closure_nested){
        const size_t upvalue_index = info.data.upvalue_index;
        heap.setUpvalue(upvalue_index, value  DEBUG_ARG(&sym));
    }else{
        info.data.value = value;
    }
}

UpvalueIndex Workspace::createUpvalue(const Symbol& sym, Ast::Value* value) {
    assert(sym.is_closure_nested);
    SymbolRuntimeInfo& info = getSymbolRuntimeInfo(sym);
    const size_t upvalue_index = heap.createUpvalue(value  DEBUG_ARG(&sym));
    info.data.upvalue_index = upvalue_index;

    return upvalue_index;
}

UpvalueIndex Workspace::getUpvalueCountedReference(const Symbol& sym) noexcept {
    assert(sym.is_closure_nested);
    const SymbolRuntimeInfo& info = getSymbolRuntimeInfo(sym);
    const UpvalueIndex index = info.data.upvalue_index;
    heap.increaseRefCount(index  DEBUG_ARG(&sym));

    return index;
}

KeywordId Workspace::memoiseKeyword(std::string_view str) {
    return keyword_matcher.memoiseKeyword(str);
}

void Workspace::setParameter(KeywordId param_id, Ast::Expr* expr) noexcept {
    keyword_matcher.setParameter(param_id, expr);
}

void Workspace::clearParameter(KeywordId param_id) noexcept {
    keyword_matcher.clearParameter(param_id);
}

bool Workspace::initialiseParameter(KeywordId param_id, Ast::Expr* expr) noexcept {
    return keyword_matcher.initialiseParameter(param_id, expr);
}

bool Workspace::removeParameter(KeywordId param_id, Ast::Expr*& expr_removed) noexcept {
    return keyword_matcher.removeParameter(param_id, expr_removed);
}

bool Workspace::hasValue(KeywordId param_id) const noexcept {
    return keyword_matcher.hasValue(param_id);
}

Workspace::SymbolRuntimeInfo& Workspace::getSymbolRuntimeInfo(const Symbol& symbol) noexcept {
    assert(symbol.module_id < rsc_map.size());
    const ModuleSharedResources* module = rsc_map[symbol.module_id];
    const size_t symbol_global_index =
        module_global_index_start[module->module_id] + module->symbol_table.getIndex(&symbol);
    const size_t unique_index = symbol_global_index_to_unique_index_map[symbol_global_index];
    SymbolRuntimeInfo& info = symbol_runtime_info[unique_index];

    // EVENTUALLY: delete this
    #ifndef NDEBUG
    if(symbol.getOriginalSymbol() != info.debug_symbol){
        std::cout
            << "Slot was written with "
            << (info.debug_symbol ? info.debug_symbol->identifier : "nullptr")
            << " ("
            << info.debug_symbol
            << ") but accessed with "
            << (symbol.getOriginalSymbol() ? symbol.getOriginalSymbol()->identifier : "nullptr")
            << " ("
            << symbol.getOriginalSymbol()
            << ")"
            << std::endl;

        std::cout << "Module ID: " << symbol.module_id
                  << "\nSymbol ID: " << module->symbol_table.getIndex(&symbol)
                  << "\nUnique index: " << unique_index << std::endl;
    }
    #endif
    assert(symbol.getOriginalSymbol() == info.debug_symbol);

    return info;
}

const Workspace::SymbolRuntimeInfo& Workspace::getSymbolRuntimeInfo(const Symbol& symbol) const noexcept {
    const ModuleSharedResources* module = rsc_map[symbol.module_id];
    const size_t symbol_global_index =
        module_global_index_start[module->module_id] + module->symbol_table.getIndex(&symbol);
    const size_t unique_index = symbol_global_index_to_unique_index_map[symbol_global_index];
    const SymbolRuntimeInfo& info = symbol_runtime_info[unique_index];
    assert(symbol.getOriginalSymbol() == info.debug_symbol);

    return info;
}

void Workspace::backupScopeValues(const std::vector<const Symbol*>& scope_vars) {
    for(const Symbol* scope_var : scope_vars)
        if(scope_var->is_closure_nested){}  // DO THIS: what here?
        else stack.push_back(getValue(*scope_var));
}

void Workspace::restoreScopeValues(const std::vector<const Symbol*>& scope_vars) noexcept {
    for(auto it = scope_vars.crbegin(); it < scope_vars.crend(); it++){
        const Symbol* scope_var = *it;
        if(scope_var->is_closure_nested){
            // DO THIS: what here?
        }else{
            setValue(*scope_var, stack.back());
            stack.pop_back();
        }
    }
}

}
