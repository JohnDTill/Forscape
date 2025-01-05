#include "forscape_symbol.h"

#include "forscape_module.h"

namespace Forscape {

using namespace Code;

void Symbol::respondToFileAffectedByEdit() noexcept {
    invalidateLink();
    invalidateRuntimeData();
}

void Symbol::invalidateLink() noexcept {
    // Remove from list by attaching adjacent entries
    if(prev_module){
        Symbol& prev = prev_module->symbols[prev_module_index];
        prev.next_module = next_module;
        prev.next_module_index = next_module_index;
    }
    if(next_module){
        Symbol& next = next_module->symbols[next_module_index];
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
    // last_invocation_context_info = NONE;
}

Symbol::Symbol() noexcept
    : declaration_lexical_depth(0) {}

Symbol::Symbol(size_t pn, size_t lexical_depth, size_t closure_depth, size_t shadowed_var, bool is_const) noexcept
    : index_of_shadowed_var(shadowed_var),
      declaration_lexical_depth(lexical_depth),
      declaration_closure_depth(closure_depth),
      // DO THIS: settings
      //use_level(Program::instance()->settings.warningLevel<WARN_UNUSED_VARIABLE>()),
      flag(pn),
      is_const(is_const) {}

size_t Symbol::closureIndex() const noexcept {
    assert(declaration_closure_depth != 0);
    return declaration_closure_depth - 1;
}

const Typeset::Selection& Symbol::sel(const ParseTree& parse_tree) const noexcept {
    return parse_tree.getSelection(flag);
}

const Typeset::Selection& Symbol::firstOccurenceInFile() const noexcept {
    SymbolUsage* usage = lastUsage();
    while(SymbolUsage* prev = usage->prevUsage()) usage = prev;
    return usage->sel;
}

const Selection& Symbol::definition() const noexcept {
    const Symbol* s = this;
    while(s->prev_module) s = &s->prev_module->symbols[s->prev_module_index];
    return s->firstOccurenceInFile();
}

void Symbol::populateProjectOccurences(std::vector<Typeset::Selection>& occurences) const {
    populateLocalOccurences(occurences);
    for(const Symbol* s = this; s->prev_module;){
        s = &s->prev_module->symbols[s->prev_module_index];
        s->populateLocalOccurences(occurences);
    }
    for(const Symbol* s = this; s->next_module;){
        s = &s->next_module->symbols[s->next_module_index];
        s->populateLocalOccurences(occurences);
    }
}

void Symbol::populateLocalOccurences(std::vector<Typeset::Selection>& occurences) const {
    SymbolUsage* usage = lastUsage();
    occurences.push_back(usage->sel);
    while(SymbolUsage* prev = usage->prevUsage()){
        usage = prev;
        occurences.push_back(usage->sel);
    }
}

const Typeset::Selection& Symbol::sel() const noexcept {
    return lastUsage()->sel;
}

std::string Symbol::str() const noexcept {
    return sel().str();
}

}
