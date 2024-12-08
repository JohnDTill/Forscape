#include "forscape_code_item_symbol.h"

#include "forscape_module.h"

namespace Forscape {

void Symbol::respondToFileAffectedByEdit() noexcept {
    invalidateLink();
    invalidateRuntimeData();
}

void Symbol::invalidateLink() noexcept {
    // Remove from list by attaching adjacent entries
    if(prev_module){
        Symbol& prev = prev_module->getCodeElement<Symbol>(prev_module_index);
        prev.next_module = next_module;
        prev.next_module_index = next_module_index;
    }
    if(next_module){
        Symbol& next = next_module->getCodeElement<Symbol>(next_module_index);
        next.prev_module = prev_module;
        next.prev_module_index = prev_module_index;
    }

    // Invalidate links (this is not strictly necessary- it would be a bug to access them before they are set)
    prev_module = nullptr;
    next_module = nullptr;
    prev_module_index = NONE;
    next_module_index = NONE;
}

void Symbol::invalidateRuntimeData() noexcept {
    last_invocation_context_info = NONE;
}

}
