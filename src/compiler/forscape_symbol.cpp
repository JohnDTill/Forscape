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
    if(prev_import_alias) prev_import_alias->next_import_alias = next_import_alias;
    if(next_import_alias) next_import_alias->prev_import_alias = prev_import_alias;

    // Invalidate links (this is not strictly necessary- it would be a bug to access them before they are set)
    prev_import_alias = nullptr;
    next_import_alias = nullptr;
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
      parse_node(pn),
      is_const(is_const) {}

const Selection* Symbol::getComment() const noexcept {
    const Symbol* s = this;
    while(s->prev_import_alias) s = s->prev_import_alias;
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
    while(s->prev_import_alias) s = s->prev_import_alias;
    return s->firstOccurenceInFile();
}

void Symbol::populateProjectOccurences(std::vector<Typeset::Selection>& occurences) const {
    populateProjectOccurencesWithoutAlias(occurences);
    for(const Symbol* s = this; s->prev_import_alias;){
        s = s->prev_import_alias;
        s->populateProjectOccurencesWithoutAlias(occurences);
    }
    for(const Symbol* s = this; s->next_import_alias;){
        s = s->next_import_alias;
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
