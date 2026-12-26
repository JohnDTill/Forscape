#include "forscape_symbol.h"

#include "forscape_module.h"
#include <cstring>

namespace Forscape {

using namespace Code;

#ifndef NDEBUG
void Symbol::setDebugIdentifier(std::string_view name) noexcept {
    constexpr size_t max_len = sizeof(identifier) - 1;
    size_t len = name.size();
    if(len > max_len){
        len = max_len;
        // Back up to avoid splitting a multi-byte UTF-8 codepoint
        while(len > 0 && (static_cast<unsigned char>(name[len]) & 0xC0) == 0x80) --len;
    }
    if(len > 0) std::memcpy(identifier, name.data(), len);
    identifier[len] = '\0';
}
#endif

void Symbol::respondToFileAffectedByEdit() noexcept {
    invalidateLink();
    invalidateRuntimeData();
}

const Symbol* Symbol::getOriginalSymbol() const noexcept {
    const Symbol* original = this;
    while(const Symbol* prev = original->prev_from_import_including_alias) original = prev;
    return original;
}

Symbol* Symbol::getOriginalSymbol() noexcept {
    Symbol* original = this;
    while(Symbol* prev = original->prev_from_import_including_alias) original = prev;
    return original;
}

void Symbol::invalidateLink() noexcept {
    // Remove from list by attaching adjacent entries
    if(prev_from_import) prev_from_import->next_from_import = next_from_import;
    if(next_from_import) next_from_import->prev_from_import = prev_from_import;

    // Invalidate links (this is not strictly necessary- it would be a bug to access them before they are set)
    prev_from_import = nullptr;
    next_from_import = nullptr;
    prev_from_import_including_alias = nullptr;
}

void Symbol::invalidateRuntimeData() noexcept {
    // last_invocation_context_info = NONE;
}

Symbol::Symbol() noexcept
    : declaration_lexical_depth(0) {}

Symbol::Symbol(
        size_t module_id,
        size_t local_index,
        size_t pn,
        size_t lexical_depth,
        size_t closure_depth,
        Symbol* shadowed_var,
        bool is_const) noexcept
    : shadowed_var(shadowed_var),
      declaration_lexical_depth(static_cast<uint16_t>(lexical_depth)),
      declaration_closure_depth(static_cast<uint8_t>(closure_depth)),
      // DO THIS: settings
      //use_level(Program::instance()->settings.warningLevel<WARN_UNUSED_VARIABLE>()),
      local_index(local_index),
      parse_node(pn),
      module_id(module_id),
      is_const(is_const) {}

const Selection* Symbol::getComment() const noexcept {
    const Symbol* s = this;
    while(s->prev_from_import) s = s->prev_from_import;
    return reinterpret_cast<const Selection*>(s->comment);
}

size_t Symbol::closureIndex() const noexcept {
    assert(declaration_closure_depth != 0);
    return declaration_closure_depth - 1;
}

const Typeset::Selection& Symbol::sel(const ParseTree& parse_tree) const noexcept {
    return parse_tree.getSelection(parse_node);
}

const Typeset::Selection& Symbol::firstOccurenceInFile() const noexcept {
    SymbolLocalUsage* usage = lastUsage();
    while(SymbolLocalUsage* prev = usage->prevUsage()) usage = prev;
    return usage->sel;
}

const Selection& Symbol::definition() const noexcept {
    const Symbol* s = this;
    while(s->prev_from_import) s = s->prev_from_import;
    return s->firstOccurenceInFile();
}

void Symbol::populateProjectOccurences(std::vector<Typeset::Selection>& occurences) const {
    populateProjectOccurencesWithoutAlias(occurences);
    for(const Symbol* s = this; s->prev_from_import;){
        s = s->prev_from_import;
        s->populateProjectOccurencesWithoutAlias(occurences);
    }
    for(const Symbol* s = this; s->next_from_import;){
        s = s->next_from_import;
        s->populateProjectOccurencesWithoutAlias(occurences);
    }
}

void Symbol::populateProjectOccurencesWithoutAlias(std::vector<Typeset::Selection>& occurences) const {
    for(SymbolLocalUsage* usage = lastUsage(); usage; usage = usage->prevUsage())
        occurences.push_back(usage->sel);

    for(const SymbolExternalUsage* usage = first_external_usage; usage; usage = usage->next_usage)
        occurences.push_back(usage->sel);
}

const Typeset::Selection& Symbol::sel() const noexcept {
    return lastUsage()->sel;
}

const Selection& Symbol::firstSel(const Code::ParseTree& parse_tree) const noexcept {
    return sel(parse_tree);
}

std::string Symbol::str() const noexcept {
    return sel().str();
}

}
