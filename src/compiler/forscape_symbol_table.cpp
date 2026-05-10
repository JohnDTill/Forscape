#include "forscape_symbol_table.h"

#include "forscape_settings.h"
#include "forscape_module.h"
#include "forscape_parse_tree.h"
#include <algorithm>
#include <cassert>
#include <unordered_set>

#ifndef NDEBUG
#include <iostream>
#endif

namespace Forscape {

namespace Code {

#ifndef NDEBUG
std::unordered_set<const Symbol*> SymbolTable::all_symbols;

bool SymbolTable::isValidSymbolPtr(const Symbol* const ptr) noexcept {
    return all_symbols.find(ptr) != all_symbols.cend() || ptr == nullptr;
}

SymbolTable::~SymbolTable() noexcept {
    for(Symbol& sym : symbols) all_symbols.erase(&sym);
}
#endif

void SymbolTable::registerClassMember(SymbolIndex class_index, ParseNode field, MemberVisibility visibility) {
    class_member_map.insert({{class_index, parse_tree.getSelection(field).str()}, class_members.size()});
    class_members.push_back(MemberInfo(symbols.size()-1, class_index, visibility));
}

void SymbolTable::populateVariablesInScope(std::vector<std::string>& names, const Typeset::Marker& loc) const {
    //Add matching words in scope
    for(size_t i = containingScope(loc); i != NONE; i = scope_segments[i].parent_lexical_segment_index){
        for(size_t j = i; j != NONE; j = scope_segments[j].prev_lexical_segment_index){
            const ScopeSegment& seg = scope_segments[j];
            const size_t end = (&seg == &scope_segments.back()) ? symbols.size() : scope_segments[j+1].first_sym_index;
            for(size_t k = seg.first_sym_index; k < end; k++){
                const Typeset::Selection& candidate = symbols[k].firstSel(parse_tree);
                if(candidate.right.precedesInclusive(loc) && candidate.right != loc)
                    names.push_back(candidate.str());
            }
        }
    }
}

void SymbolTable::backupTypes(ParseNode pn) {
    assert(parse_tree.getOp(pn) == OP_ALGORITHM || parse_tree.getOp(pn) == OP_LAMBDA);
    size_t last_scope_index = parse_tree.getFlag(pn);
    const auto end = (last_scope_index+1 == scope_segments.size())
        ? symbols.cend()
        : symbols.cbegin() + scope_segments[last_scope_index+1].first_sym_index;

    const size_t first_scope_index = lexicalScopeHeadIndexNonglobal(last_scope_index);
    const auto begin = symbols.cbegin() + scope_segments[first_scope_index].first_sym_index;

    backup_frames.push_back(pn);

    // Backup function type
    if(parse_tree.getOp(pn) == OP_ALGORITHM)
        scope_backup.push_back(symbols[parse_tree.getFlag(parse_tree.algName(pn))].type);

    // Backup types in scope
    for(auto it = begin; it < end; it++){
        scope_backup.push_back(it->type);
    }

    // Back ref cap types
    const size_t ref_cap_frame = parse_tree.getFlag(parse_tree.refCapList(pn));
    for(size_t i = closed_var_frames[ref_cap_frame-1]; i < closed_var_frames[ref_cap_frame]; i++)
        scope_backup.push_back(symbols[closed_vars[i]].type);
}

void SymbolTable::restoreTypes(DEBUG_ONLY(ParseNode debug_pn)) {
    assert(debug_pn == backup_frames.back());
    ParseNode pn = backup_frames.back();
    backup_frames.pop_back();

    // Restore ref cap types
    const size_t ref_cap_frame = parse_tree.getFlag(parse_tree.refCapList(pn));
    for(size_t i = closed_var_frames[ref_cap_frame]; i-->closed_var_frames[ref_cap_frame-1];){
        symbols[closed_vars[i]].type = scope_backup.back();
        scope_backup.pop_back();
    }

    // Restore types in scope
    size_t last_scope_index = parse_tree.getFlag(pn);
    const size_t end = (last_scope_index+1 == scope_segments.size())
                         ? symbols.size()
                         : scope_segments[last_scope_index+1].first_sym_index;

    const size_t first_scope_index = lexicalScopeHeadIndexNonglobal(last_scope_index);
    const size_t begin = scope_segments[first_scope_index].first_sym_index;
    const size_t size = end - begin;
    const size_t backup_begin = scope_backup.size() - size;
    for(size_t i = 0; i < size; i++){
        symbols[begin + i].type = scope_backup[backup_begin + i];
    }
    scope_backup.resize(scope_backup.size() - size);

    // Restore function type
    if(parse_tree.getOp(pn) == OP_ALGORITHM){
        symbols[parse_tree.getFlag(parse_tree.algName(pn))].type = scope_backup.back();
        scope_backup.pop_back();
    }
}

void SymbolTable::beginClosure(ParseNode fn) {}

void SymbolTable::finishClosure(ParseNode fn, size_t closure_depth) {
    const size_t closing_segment_index = parse_tree.getFlag(fn);
    const size_t open_segment_index = lexicalScopeHeadIndexNonglobal(closing_segment_index);
    const size_t usage_begin = scope_segments[open_segment_index].usage_begin;
    const size_t usage_end = symbol_usages.size();

    std::cout << "RESOLVING " << usage_begin << " to " << usage_end << std::endl;

    for(size_t i = usage_begin; i < usage_end; i++){
        size_t sym_index = symbol_usages[i].symbol_index;
        if(sym_index == NONE) continue;
        auto& sym = symbols[sym_index];
        std::cout << "Considering sym " << getSel(sym_index).str() << " nested " << sym.is_closure_nested
                  << ", depth " << size_t(sym.declaration_closure_depth) << " against current depth " << closure_depth << std::endl;
        if(sym.is_closure_nested && (sym.declaration_closure_depth < closure_depth)){
            sym.is_closure_nested = false;
            closed_vars.push_back(sym_index);
        }
    }

    for(size_t i = closed_var_frames.back(); i < closed_vars.size(); i++)
        symbols[closed_vars[i]].is_closure_nested = true;

    // TODO: you need to account for the fact that unlike parameters, closed variables are unordered
    // I think the fact that there is one closure definition is adequate.
    // std::sort(closed_vars.cbegin() + closed_var_frames.back(), closed_vars.cend());

    parse_tree.setFlag(parse_tree.refCapList(fn), closed_var_frames.size());
    closed_var_frames.push_back(closed_vars.size());
}

void SymbolTable::formatMatrix(const Symbol& sym) {
    // SemanticType sem_type = sym.is_const ? SEM_ID_MAT : SEM_ID_MAT_IMPURE;
    SemanticType sem_type = SEM_PREDEFINEDMAT;

    SymbolLocalUsage* usage = sym.lastUsage();
    while(usage){
        usage->sel.format(sem_type);
        usage = usage->prevUsage();
    }
}

SymbolLocalUsage::SymbolLocalUsage() noexcept
    : prev_usage_index(NONE), symbol_index(NONE) {}

SymbolLocalUsage::SymbolLocalUsage(SymbolUsageIndex prev_usage_index,
        SymbolIndex symbol_index,
        const Typeset::Selection& sel,
        ParseNode parse_node) noexcept
    : sel(sel), prev_usage_index(prev_usage_index), symbol_index(symbol_index), parse_node(parse_node) {}

ScopeSegment::ScopeSegment(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        size_t name_start, size_t name_size,
        #endif
        const Typeset::Marker& start, ParseNode closure, ScopeSegmentIndex parent, ScopeSegmentIndex prev, SymbolIndex sym_begin, size_t usage_begin) noexcept
    :
      #ifdef FORSCAPE_USE_SCOPE_NAME
      name_start(name_start), name_size(name_size),
      #endif
      start_of_selection(start), fn(closure), parent_lexical_segment_index(parent), prev_lexical_segment_index(prev), first_sym_index(sym_begin), usage_begin(usage_begin) {}

bool ScopeSegment::isStartOfScope() const noexcept {
    return prev_lexical_segment_index == NONE;
}

void SymbolTable::addSymbol(size_t pn, size_t lexical_depth, size_t closure_depth, size_t shadowed, bool is_const) alloc_except {
    const size_t comment = parse_tree.getFlag(pn);
    parse_tree.setSymId(pn, symbols.size());
    symbols.push_back(Symbol(rsc.module_id, pn, lexical_depth, closure_depth, shadowed, is_const));
    symbols.back().comment = comment;
    symbols.back().last_local_usage = symbol_usages.size();

    #ifndef NDEBUG
    symbols.back().identifier = parse_tree.str(pn);
    #endif

    symbol_usages.push_back(SymbolLocalUsage(NONE, symbols.size()-1, parse_tree.getSelection(pn), pn));

    // EVENTUALLY: it is not neccessary to lift the source of all variables, but doing it selectively
    // is tedious and would require an extensive working test suite.
    symbols.back().lifted_source_index = rsc.liftSource(parse_tree.getSelection(pn));
}

size_t SymbolTable::containingScope(const Typeset::Marker& m) const noexcept {
    auto search_fn = [](const ScopeSegment& scope, const Typeset::Marker& m){
        return scope.start_of_selection.precedesInclusive(m);
    };
    auto lookup = std::lower_bound(scope_segments.begin(), scope_segments.end(), m, search_fn);
    return lookup - scope_segments.begin() - (lookup != scope_segments.begin());
}

const Typeset::Selection& SymbolTable::getSel(size_t sym_index) const noexcept {
    return symbols[sym_index].sel(parse_tree);
}

void SymbolTable::getLocalUsages(
        const Symbol* symbol, std::vector<Typeset::Selection>& occurences) const {
    getLocalUsagesWithoutAlias(symbol, occurences);
    for(const Symbol* s = symbol; s->prev_from_import != nullptr;){
        s = s->prev_from_import;
        assert(s != symbol);
        getLocalUsagesWithoutAlias(s, occurences);
    }
    for(const Symbol* s = symbol; s->next_from_import != nullptr;){
        s = s->next_from_import;
        assert(s != symbol);
        getLocalUsagesWithoutAlias(s, occurences);
    }
}

void SymbolTable::getLocalUsagesWithoutAlias(
        const Symbol* symbol, std::vector<Typeset::Selection>& occurences) const {
    if(isLocal(symbol)){
        SymbolLocalUsage* usage = symbol->lastUsage();
        occurences.push_back(usage->sel);
        while(SymbolLocalUsage* prev = usage->prevUsage()){
            usage = prev;
            occurences.push_back(usage->sel);
        }
    }

    for(const SymbolExternalUsage* usage = symbol->first_external_usage; usage; usage = usage->next_usage)
        if(isLocal(usage)) occurences.push_back(usage->sel);
}

bool SymbolTable::isLocal(const Symbol* const sym) const noexcept {
    return sym >= symbols.data() && sym < &*symbols.cend();
}

bool SymbolTable::isLocal(const SymbolExternalUsage* const usage) const noexcept {
    return (usage >= aliased_from_imports.data() && usage < &*aliased_from_imports.cend())
            || (usage >= scope_lookups.data() && usage < &*scope_lookups.cend());
}

size_t SymbolTable::getIndex(const Symbol* const sym) const noexcept {
    assert(isLocal(sym));
    return sym - symbols.data();
}

void SymbolTable::getScopeSymbols(ParseNode closure_pn, std::vector<const Symbol*>& scope_vars) const {
    assert(parse_tree.getOp(closure_pn) == OP_LAMBDA || parse_tree.getOp(closure_pn) == OP_ALGORITHM);
    size_t scope_segment_index = parse_tree.getFlag(closure_pn);

    do {
        const ScopeSegment& segment = scope_segments[scope_segment_index];
        assert(segment.fn == closure_pn);

        const size_t start = segment.first_sym_index;
        assert(scope_segment_index+1 < scope_segments.size());
        const size_t end = scope_segments[scope_segment_index+1].first_sym_index;
        for(size_t i = end; i-->start;) scope_vars.push_back(&symbols[i]);

        scope_segment_index = segment.prev_lexical_segment_index;
    } while (scope_segment_index != NONE);

    std::reverse(scope_vars.begin(), scope_vars.end());
}

void SymbolTable::getClassMembers(size_t class_index, std::vector<std::string>& members) const {
    const size_t frame_index = symbols[class_index].flag;
    const size_t frame_start = class_frames[frame_index];
    const size_t frame_end = class_frames[frame_index+1];

    for(size_t i = frame_start; i < frame_end; i++){
        const auto& info = class_members[i];
        if(info.visibility == PRIVATE) continue;
        members.push_back(getSel(info.sym_index).str());
    }
}

size_t SymbolTable::lexicalScopeHeadIndex(size_t lexical_scope_index) const noexcept {
    const ScopeSegment& segment = scope_segments[lexical_scope_index];
    const bool is_global = (segment.parent_lexical_segment_index == NONE);
    return is_global ? 0 : segment.parent_lexical_segment_index + 1;
}

size_t SymbolTable::lexicalScopeHeadIndexNonglobal(size_t lexical_scope_index) const noexcept {
    const ScopeSegment& segment = scope_segments[lexical_scope_index];
    assert(segment.parent_lexical_segment_index != NONE);
    return segment.parent_lexical_segment_index + 1;
}

void SymbolTable::reset() noexcept {
    #ifndef NDEBUG
    for(Symbol& sym : symbols) all_symbols.erase(&sym);
    #endif

    scope_segments.clear();
    symbols.clear();
    symbol_usages.clear();
    aliased_from_imports.clear();
    scope_lookups.clear();
    module_references.clear();
    keyword_args.clear();

    class_members.clear();
    class_member_map.clear();
    class_frames.clear();
    class_frames.push_back(0);
}

void SymbolTable::init(const Typeset::Marker& doc_start) {
    #if !defined(NDEBUG) && !defined(FORSCAPE_TYPESET_HEADLESS)
    scope_names = "Global";
    #endif

    scope_segments.push_back(ScopeSegment(SCOPE_NAME(0) SCOPE_NAME(scope_names.size()) doc_start, NONE, NONE, NONE, symbols.size(), symbol_usages.size()));
}

void SymbolTable::addScope(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& start, ParseNode closure) alloc_except {
    ScopeSegment& active_scope = scope_segments.back();
    active_scope.usage_end = symbol_usages.size();
    scope_segments.push_back(ScopeSegment(SCOPE_NAME(scope_names.size()) SCOPE_NAME(name.size()) start, closure, scope_segments.size()-1, NONE, symbols.size(), symbol_usages.size()));
    #ifdef FORSCAPE_USE_SCOPE_NAME
    scope_names += name;
    #endif
}

void SymbolTable::closeScope(const Typeset::Marker& stop) alloc_except {
    ScopeSegment& closed_scope = scope_segments.back();
    closed_scope.usage_end = symbol_usages.size();

    size_t prev_index = closed_scope.parent_lexical_segment_index;
    ScopeSegment& prev_scope = scope_segments[prev_index];

    scope_segments.push_back(ScopeSegment(SCOPE_NAME(prev_scope.name_start) SCOPE_NAME(prev_scope.name_size) stop, prev_scope.fn, prev_scope.parent_lexical_segment_index, prev_index, symbols.size(), symbol_usages.size()));
}

void SymbolTable::finalize() noexcept {
    ScopeSegment& scope = scope_segments.back();
    scope.usage_end = symbol_usages.size();

    #ifndef NDEBUG
    for(Symbol& sym : symbols) all_symbols.insert(&sym);
    #endif

    // Now that the vectors use fixed memory, use pointers instead of indices to make access easier.
    const Symbol* const symbol_offset = symbols.data();
    const SymbolLocalUsage* const usage_offset = symbol_usages.data();
    for(Symbol& sym : symbols){
        sym.last_local_usage = reinterpret_cast<SymbolUsageIndex>(usage_offset + sym.last_local_usage);
        sym.index_of_shadowed_var = reinterpret_cast<SymbolIndex>(symbol_offset + sym.index_of_shadowed_var);
        sym.comment = reinterpret_cast<ParseNode>(
            (sym.comment != NONE) ? &parse_tree.getSelection(sym.comment) : nullptr);
    }
    for(SymbolLocalUsage& usage : symbol_usages){
        if(usage.prev_usage_index == NONE) usage.prev_usage_index = reinterpret_cast<SymbolUsageIndex>(nullptr);
        else usage.prev_usage_index = reinterpret_cast<SymbolUsageIndex>(usage_offset + usage.prev_usage_index);

        assert(usage.symbol_index != NONE);
        usage.symbol_index = reinterpret_cast<SymbolIndex>(symbol_offset + usage.symbol_index);
        parse_tree.setFlag(usage.parse_node, usage.symbol_index);

        if(usage.symbol()->is_closure_nested) usage.sel.format(SEM_LINK);
    }
    for(auto& entry : lexical_map) entry.second = reinterpret_cast<SymbolIndex>(symbol_offset + entry.second);
}

void SymbolTable::resolveReference(ParseNode pn, size_t sym_id, size_t closure_depth) alloc_except {
    assert(sym_id != NONE);

    assert(parse_tree.getOp(pn) == OP_IDENTIFIER || parse_tree.getOp(pn) == OP_MAYBE_MEMBER);
    Symbol& sym = symbols[sym_id];
    parse_tree.setSymId(pn, sym_id);
    sym.is_used = true;

    sym.is_closure_nested |= (
        sym.declaration_closure_depth
        && (closure_depth != sym.declaration_closure_depth)
        && (sym.declaration_closure_depth != CLASS_CLOSURE_DEPTH)
    );

    symbol_usages.push_back(SymbolLocalUsage(sym.last_local_usage, sym_id, parse_tree.getSelection(pn), pn));
    sym.last_local_usage = symbol_usages.size()-1;
}

void SymbolTable::resolveMemberReference(ParseNode pn, size_t sym_id, size_t ref_id) {
    assert(sym_id != NONE);
    assert(parse_tree.getOp(pn) == OP_ACCESSED_VAR);
    parse_tree.setFlag(pn, reinterpret_cast<size_t>(symbols.data() + sym_id));

    Symbol& sym = symbols[sym_id];
    sym.is_used = true;

    SymbolLocalUsage& usage = keyword_args[ref_id];
    usage.prev_usage_index = sym.last_local_usage;
    sym.last_local_usage = reinterpret_cast<size_t>(&usage);

    usage.symbol_index = reinterpret_cast<size_t>(&sym);
}

void SymbolTable::resolveKeywordReference(ParseNode pn, size_t sym_id, size_t ref_id) {
    assert(sym_id != NONE);
    assert(parse_tree.getOp(pn) == OP_KEYWORD_ARG);

    parse_tree.setOp(pn, OP_IDENTIFIER);
    parse_tree.setFlag(pn, sym_id);

    Symbol& sym = symbols[sym_id];
    SymbolLocalUsage& usage = keyword_args[ref_id];
    usage.prev_usage_index = sym.last_local_usage;
    sym.last_local_usage = reinterpret_cast<size_t>(&usage);

    usage.symbol_index = reinterpret_cast<size_t>(&sym);
}

SymbolExternalUsage::SymbolExternalUsage(
        const Typeset::Selection& sel, ParseNode field, ParseNode access_pn) noexcept
    : sel(sel), field(field), access_pn(access_pn) {}

SymbolExternalUsage::SymbolExternalUsage(const Typeset::Selection& sel, Module* module, ParseNode field) noexcept
    : sel(sel), module(module), field(field) {}

SymbolExternalUsage::SymbolExternalUsage(
        const Typeset::Selection& sel, Module* module, ParseNode field, ParseNode access_pn) noexcept
    : sel(sel), module(module), field(field), access_pn(access_pn) {}

void SymbolExternalUsage::linkToParseNode(ParseTree& parse_tree) noexcept {
    parse_tree.setFlag(field, reinterpret_cast<size_t>(symbol));
}

}

}
