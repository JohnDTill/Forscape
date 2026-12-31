#include "02_03_symbol_lexical_resolver.h"

#include "forscape_code_model.h"
#include "typeset_construct.h"
#include "typeset_settings.h"

namespace Forscape {

using namespace Code;

SymbolLexicalResolver::SymbolLexicalResolver(CodeModel& code_model) noexcept
    : code_model(code_model) {}

void SymbolLexicalResolver::resolveLocal(Code::ParseTree& pt, Code::SymbolTable& sym_table) {
    parse_tree = &pt;
    symbol_table = &sym_table;

    symbols = &sym_table.symbols;
    lexical_map = &sym_table.lexical_map;
    scope_segments = &sym_table.scope_segments;
    symbol_usages = &sym_table.symbol_usages;

    // Reset
    symbol_table->init(parse_tree->getLeft(parse_tree->root));
    //assert(map.empty()); //Not necessarily empty due to errors
    from_imports.clear();
    assert(refs.empty());
    processed_refs.clear();
    assert(ref_frames.empty());
    lexical_depth = GLOBAL_DEPTH;
    closure_depth = 0;
    active_scope_id = 0;
    code_model.shared_resources->settings.reset();

    classes_with_external_parents.clear();
    failed_lookup_maybe_member_refs.clear();
    successful_lookup_maybe_member_refs.clear();

    // Note: symbol resolution runs DESPITE parse errors, because the editor needs it
    if(!parse_tree->empty()){
        resolveBlock(parse_tree->root);
        attachComments();
    }
}

void SymbolLexicalResolver::resolveGlobal() noexcept {
    resolveExternalFromImports();
    resolveExternalFromAliases();
    resolveExternalAccessors();
    resolveModuleReferences();
}

void SymbolLexicalResolver::resetOnAffected() noexcept {
    if(symbol_table == nullptr) return;
    for(Symbol* sym : symbol_table->symbols) sym->respondToFileAffectedByEdit();
    for(Code::SymbolExternalUsage* usage : symbol_table->aliased_from_imports) usage->removeFromSymbol();
    for(Code::SymbolExternalUsage* usage : symbol_table->scope_lookups) usage->removeFromSymbol();
    for(Code::SymbolExternalUsage* usage : symbol_table->module_references) usage->removeFromSymbol();
}

size_t SymbolLexicalResolver::getModuleId(ParseNode pn) const noexcept {
    if(pn == nullptr || parse_tree->getOp(pn) != OP_SCOPE_ACCESS) return NONE;

    // Get the module from the LHS
    ParseNode lhs = parse_tree->arg<0>(pn);
    const Symbol* sym = nullptr;
    switch (parse_tree->getOp(lhs)) {
        case OP_IDENTIFIER: {
            sym = parse_tree->getSym(lhs);
            if(sym == nullptr) return NONE;
            break;
        }
        case OP_SCOPE_ACCESS: {
            // Check if a cached scope var exists from a previous lookup
            const ParseNode lhs_simplification = parse_tree->getSimplification(lhs);
            if(lhs_simplification == nullptr || parse_tree->getOp(lhs_simplification) != OP_ACCESSED_VAR) return NONE;
            sym = parse_tree->getSym(lhs_simplification);
            if(sym == nullptr) return NONE;
            break;
        }
        default: return NONE;
    }

    return (sym->type == TypeSystem::MODULE) ? sym->module_id : NONE;
}

void SymbolLexicalResolver::resolveExternalFromImports() noexcept {
    for(const FromImport& usage : from_imports){
        const auto& ext_sym_table = usage.module->symbol_lexical_resolver.symbol_table->lexical_map;
        const Typeset::Selection& sel = parse_tree->getSelection(usage.id);
        const auto it = ext_sym_table.find(sel);
        if(it == ext_sym_table.cend()){
            error(sel, Code::MODULE_FIELD_NOT_FOUND);
        }else{
            Symbol* external_symbol = it->second;
            Symbol* local_symbol = usage.local_symbol;
            assert(external_symbol != local_symbol);
            for(Symbol* next = external_symbol->next_from_import; next != nullptr; next = next->next_from_import)
                if(next == local_symbol) return;

            // To insert this symbol in the double-linked list, first adopt the next item
            Symbol* next = external_symbol->next_from_import;
            assert(next != local_symbol);
            local_symbol->next_from_import = next;
            if(next) next->prev_from_import = local_symbol;
            // Now link the earlier symbol to this alias
            external_symbol->next_from_import = local_symbol;
            local_symbol->prev_from_import = external_symbol;
            local_symbol->prev_from_import_including_alias = external_symbol;
        }
    }
}

void SymbolLexicalResolver::resolveExternalFromAliases() noexcept {
    for(Code::SymbolExternalUsage* usage : symbol_table->aliased_from_imports){
        const auto& ext_sym_table = usage->module->symbol_lexical_resolver.symbol_table->lexical_map;
        const auto it = ext_sym_table.find(usage->sel);
        if(it == ext_sym_table.cend()){
            error(usage->sel, Code::MODULE_FIELD_NOT_FOUND);
        }else{
            Symbol* imported_symbol = it->second;
            usage->linkToSymbol(imported_symbol);

            ParseNode alias_node = usage->access_pn;
            if(Symbol* alias_symbol = parse_tree->getSym(alias_node))
                alias_symbol->prev_from_import_including_alias = imported_symbol;
        }

        usage->linkToParseNode(*parse_tree);
    }
}

void SymbolLexicalResolver::resolveExternalAccessors() noexcept {
    for(Code::SymbolExternalUsage* usage : symbol_table->scope_lookups){
        ParseNode access = usage->access_pn;
        ParseNode rhs = parse_tree->arg<1>(access);
        parse_tree->setOp(rhs, OP_KEYWORD_ARG);  // EVENTUALLY: for lack of a better substitute
        parse_tree->clearFlag(access);  // Initialise cached scope var to none
        usage->module = nullptr;

        // Get the module from the LHS
        ParseNode lhs = parse_tree->arg<0>(access);
        const Symbol* sym = nullptr;
        switch (parse_tree->getOp(lhs)) {
            case OP_IDENTIFIER:
                sym = parse_tree->getSym(lhs);
                if(sym == nullptr) continue;
                break;
            case OP_SCOPE_ACCESS: {
                // Check if a cached scope var exists from a previous lookup
                const ParseNode lhs_simplification = parse_tree->getSimplification(lhs);
                if(lhs_simplification == nullptr || parse_tree->getOp(lhs_simplification) != OP_ACCESSED_VAR) continue;
                sym = parse_tree->getSym(lhs_simplification);
                if(sym == nullptr) continue;
                break;
            }
            default:
                error(parse_tree->getSelection(lhs), Code::NOT_A_SCOPE);
                continue;
        }

        // Non-module types are not an error, as this lookup likely depends on later type-system
        // passes, e.g. a class field. Wait for typing pass to evaluate errors.
        if(sym->type != TypeSystem::MODULE) continue;

        usage->module = code_model.getModule(sym->module_id);
        const auto& ext_sym_table = usage->module->symbol_lexical_resolver.symbol_table->lexical_map;
        const auto it = ext_sym_table.find(usage->sel);
        if(it == ext_sym_table.cend()){
            parse_tree->setSimplification(access, nullptr);
            error(usage->sel, Code::MODULE_FIELD_NOT_FOUND);
        }else{
            Symbol* sym = it->second;
            usage->linkToSymbol(sym);

            // EVENTUALLY: this doesn't update well
            if(!parse_tree->getSelection(rhs).isTextSelection()){
                code_model.fixSubIdDocMap(rhs);
            }

            // Cache the variable in case there is another lookup
            parse_tree->setSimplification(access, rhs);
            parse_tree->setOp(rhs, OP_ACCESSED_VAR);
        }

        usage->linkToParseNode(*parse_tree);
    }
}

void SymbolLexicalResolver::resolveModuleReferences() noexcept {
    for(Code::SymbolExternalUsage* usage : symbol_table->module_references){
        Symbol& referenced_module = usage->module->symbol_lexical_resolver.symbol_table->file_entry;
        usage->linkToSymbol(&referenced_module);
    }
}

FORSCAPE_STATIC_MAP<std::string_view, Op> SymbolLexicalResolver::predef {
    {"π", OP_PI},
    {"e", OP_EULERS_NUMBER},
    {"φ", OP_GOLDEN_RATIO},
    {"c", OP_SPEED_OF_LIGHT},
    {"ℎ", OP_PLANCK_CONSTANT},
    {"ℏ", OP_REDUCED_PLANCK_CONSTANT},
    {"σ", OP_STEFAN_BOLTZMANN_CONSTANT},
    {"I", OP_IDENTITY_AUTOSIZE},
    {"i", OP_IMAGINARY},
    {"g", OP_GRAVITY},
    {"Γ", OP_GAMMA_FUNCTION},

    //EVENTUALLY: how do units work? conversions? Do you need a construct to make it a unit,
    // regardless of symbol resolution?
    // g for grams versius g for gravity is already a collision.
    // Then several are rife for confusion, like 'm' for meters or mass, 's', 'l'
    // It seems you will have to differentiate units from symbols to avoid collisions.
//    {"m", OP_METERS},
//    {"meters", OP_METERS},
//    {"metres", OP_METERS},
//    {"km", OP_KILOMETERS},
//    {"kilometers", OP_KILOMETERS},
//    {"kilometres", OP_KILOMETERS},
//    {"cm", OP_CENTIMETERS},
//    {"centimeters", OP_CENTIMETERS},
//    {"centimetres", OP_CENTIMETERS},
//    {"mm", OP_MILLIMETERS},
//    {"millimeters", OP_MILLIMETERS},
//    {"millimetres", OP_MILLIMETERS},
//    {"μm", OP_MICROMETERS},
//    {"micrometers", OP_MICROMETERS},
//    {"micrometres", OP_MICROMETERS},
//    {"nm", OP_NANOMETERS},
//    {"nanometers", OP_NANOMETERS},
//    {"nanometres", OP_NANOMETERS},
//    {"in", OP_INCHES},
//    {"inch", OP_INCHES},
//    {"inches", OP_INCHES},
//    {"ft", OP_FEET},
//    {"feet", OP_FEET},
//    {"mi", OP_MILES},
//    {"miles", OP_MILES},
//    {"mph", OP_MILES_PER_HOUR},
    //{"s", OP_SECONDS},
    //{"kg", OP_KILOGRAMS},
    //{"N", OP_NEWTONS},
    //{"Pa", OP_PASCALS},
    //{"Hz", OP_HERTZ},
    //{"l", OP_LITERS},
    //{"rad", OP_RADIANS},
    //{"deg", OP_DEGREES},

    //{"ft", OP_FEET},
    //{"in", OP_INCHES},
    //{"lb", OP_POUND_MASS},
    //{"lbf", OP_POUND_FORCE},

    {"T", OP_TRANSPOSE},
};

ScopeSegment& SymbolLexicalResolver::activeScope() noexcept {
    return (*scope_segments)[active_scope_id];
}

void SymbolLexicalResolver::addScope(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& begin, ParseNode closure) alloc_except {
    symbol_table->addScope(SCOPE_NAME(name) begin);

    size_t sze = symbols->size();
    size_t n_usages = symbol_usages->size();
    (*scope_segments)[active_scope_id].usage_end = n_usages;
    active_scope_id++;
    ScopeSegment& added_segment = scope_segments->back();
    added_segment.first_sym_index = sze;
    added_segment.usage_begin = n_usages;
    added_segment.fn = closure;
}

void SymbolLexicalResolver::closeScope(const Typeset::Marker& end) noexcept {
    symbol_table->closeScope(end);

    size_t sze = symbols->size();
    size_t n_usages = symbol_usages->size();
    (*scope_segments)[active_scope_id].usage_end = n_usages;
    active_scope_id++;
    assert(active_scope_id < scope_segments->size());
    ScopeSegment& added_segment = scope_segments->back();
    added_segment.first_sym_index = sze;
    added_segment.usage_begin = n_usages;
}

Symbol& SymbolLexicalResolver::lastDefinedSymbol() noexcept {
    return *symbols->back();
}

Symbol* SymbolLexicalResolver::symbolFromSelection(const Typeset::Selection& sel) const noexcept {
    auto lookup = lexical_map->find(sel);
    return lookup == lexical_map->end() ? nullptr : lookup->second;
}

void SymbolLexicalResolver::resolveStmt(ParseNode pn) alloc_except {
    switch (parse_tree->getOp(pn)) {
        case OP_ALGORITHM: resolveAlgorithm<false>(pn); break;
        case OP_ASSIGN: resolveAssignment(pn); break;
        case OP_BLOCK: resolveBlock(pn); break;
        case OP_CLASS: resolveClass(pn); break;
        case OP_EQUAL: resolveImmutableDeclaration(pn); break;
        case OP_FOR: resolveFor(pn); break;
        case OP_FROM_IMPORT: resolveFromImport(pn); break;
        case OP_IF: resolveConditional1(SCOPE_NAME("-if-")  pn); break;
        case OP_IF_ELSE: resolveConditional2(pn); break;
        case OP_IMPORT: resolveImport(pn); break;
        case OP_LET: resolveMutableDeclaration(pn); break;
        case OP_LEXICAL_SCOPE: resolveLexicalScope(pn); break;
        case OP_RANGED_FOR: resolveRangedFor(pn); break;
        case OP_RETURN:
        case OP_RETURN_EMPTY:
            if(closure_depth == 0) error(pn, RETURN_OUTSIDE_FUNCTION);
            resolveDefault(pn);
            break;
        case OP_SETTINGS_UPDATE: resolveSettingsUpdate(pn); break;
        case OP_SWITCH: resolveSwitch(pn); break;
        case OP_SYM: resolveSymbolicDeclaration(pn); break;
        case OP_UNKNOWN_LIST: resolveUnknownDeclaration(pn); break;
        case OP_WHILE: resolveConditional1(SCOPE_NAME("-while-")  pn); break;
        default: resolveDefault(pn);
    }
}

void SymbolLexicalResolver::resolveExpr(ParseNode pn) alloc_except {
    switch (parse_tree->getOp(pn)) {
        case OP_AMBIGUOUS_PARENTHETICAL:
            resolveExpr(parse_tree->arg<0>(pn));
            resolveExpr(parse_tree->arg<1>(pn));
            reassociateSingleCharMult(pn);
            break;
        case OP_FACTORIAL:
        case OP_MAYBE_TRANSPOSE:
        case OP_POWER:
        case OP_PSEUDO_INVERSE:
        case OP_TRANSPOSE:
            resolveDefault(pn);
            reassociateSingleCharMult(pn);
            break;
        case OP_IDENTIFIER: resolveReference<true>(pn); break;
        case OP_LAMBDA: resolveAlgorithm<true>(pn); break;
        case OP_SUBSCRIPT_ACCESS: resolveSubscript(pn); break;
        case OP_LIMIT: resolveLimit(pn); break;
        case OP_INTEGRAL: resolveIndefiniteIntegral(pn); break;
        case OP_DEFINITE_INTEGRAL: resolveDefiniteIntegral(pn); break;
        case OP_CALL: resolveCall(pn); break;

        case OP_SUMMATION:
        case OP_PRODUCT:
            resolveBig(pn);
            break;

        case OP_DERIVATIVE:
        case OP_PARTIAL:
            resolveDerivative(pn);
            break;

        case OP_SCOPE_ACCESS:
            resolveScopeAccess(pn);
            break;

        case OP_DECIMAL_LITERAL: {
            const Typeset::Selection sel = parse_tree->getSelection(pn);
            // Numbers with a leading decimal are not preferred, e.g. ".5" instead of "0.5"
            if(sel.left.charRight() == '.')
                code_model.dispatchCompilerWarning(
                    sel, SettingId::LeadingDecimalPlace, ErrorCode::LEADING_DECIMAL);
            // Numbers with a trailing decimal are not preferred, e.g. "2." instead of "2.0"
            if(sel.right.charLeft() == '.')
                code_model.dispatchCompilerWarning(
                    sel, SettingId::TrailingDecimalPlace, ErrorCode::TRAILING_DECIMAL);
            break;
        }

        case OP_INTEGER_LITERAL: {
            const Typeset::Selection sel = parse_tree->getSelection(pn);
            const std::string_view sv = sel.strView();
            if(sv.size() > 1 && sv[0] == '0')
                code_model.dispatchCompilerWarning(
                    sel, SettingId::LeadingZeros, ErrorCode::LEADING_ZEROS);
            break;
        }

        default: resolveDefault(pn);
    }
}

void SymbolLexicalResolver::resolveImmutableDeclaration(ParseNode pn) alloc_except {
    if(parse_tree->getNumArgs(pn) != 2){
        error(pn, ErrorCode::TYPE_ERROR);
    }else{
        resolveExpr(parse_tree->rhs(pn));
        const bool success = defineLocalScope(parse_tree->lhs(pn));
        if(success) symbols->back()->defining_stmt = pn;
    }
}

void SymbolLexicalResolver::resolveMutableDeclaration(ParseNode pn) noexcept {
    assert(parse_tree->getNumArgs(pn) == 3);
    ParseNode type = parse_tree->arg<1>(pn);
    if(type != nullptr) resolveType(type);

    resolveExpr(parse_tree->arg<2>(pn));

    const bool success = defineLocalScope(parse_tree->arg<0>(pn), false);
    if(success) symbols->back()->defining_stmt = pn;
}

void SymbolLexicalResolver::resolveSymbolicDeclaration(ParseNode pn) {
    assert(parse_tree->getOp(pn) == OP_SYM);
    assert(parse_tree->getNumArgs(pn) == 2);

    ParseNode type_specifier = parse_tree->rhs(pn);
    if(type_specifier != nullptr) resolveType(type_specifier);

    defineLocalScope(parse_tree->lhs(pn));
}

void SymbolLexicalResolver::resolveAssignment(ParseNode pn) alloc_except {
    assert(parse_tree->getNumArgs(pn) == 2);

    ParseNode lhs = parse_tree->lhs(pn);
    ParseNode rhs = parse_tree->rhs(pn);

    switch(parse_tree->getOp( lhs )){
        case OP_SCOPE_ACCESS:
            resolveScopeAccess(lhs);
            parse_tree->setOp(pn, OP_REASSIGN);
            break;

        case OP_IDENTIFIER:
            resolveAssignmentId(pn);
            resolveExpr(rhs);
            break;

        case OP_SUBSCRIPT_ACCESS:
            if(lexical_map->find(parse_tree->getSelection(lhs)) != lexical_map->end()){
                resolvePotentialIdSub(lhs);
                resolveAssignmentId(pn);
                resolveExpr(rhs);
            }else{
                parse_tree->setOp(pn, OP_REASSIGN);
                resolveAssignmentSubscript(pn, lhs, rhs);
            }
            break;

        default:
            error(lhs, ASSIGN_EXPRESSION);
    }
}

void SymbolLexicalResolver::resolveAssignmentId(ParseNode pn) alloc_except {
    ParseNode id = parse_tree->lhs(pn);
    Typeset::Selection c = parse_tree->getSelection(id);
    if(parse_tree->getOp(id) != OP_IDENTIFIER){
        error(c, NON_LVALUE);
        return;
    }

    auto result = lexical_map->find(c);
    if(result == lexical_map->end()){
        handleUndeclaredSymbol(id, false);
    }else{
        Symbol* sym = result->second;
        if(sym->is_const){
            error(c, REASSIGN_CONSTANT);
        }else{
            sym->is_reassigned = true;
            parse_tree->setOp(pn, OP_REASSIGN);
            resolveReference(id, sym);
        }
    }
}

void SymbolLexicalResolver::resolveAssignmentSubscript(ParseNode pn, ParseNode lhs, ParseNode rhs) alloc_except {
    ParseNode id = parse_tree->arg<0>(lhs);
    Typeset::Selection c = parse_tree->getSelection(id);

    if(parse_tree->getOp(id) == OP_SCOPE_ACCESS){
        resolveScopeAccess(id);
    }else if(parse_tree->getOp(id) != OP_IDENTIFIER){
        error(c, NON_LVALUE);
        return;
    }else{
        Symbol* sym = symbolFromSelection(c);
        if(sym != nullptr){
            sym->is_reassigned = true;
            resolveReference(id, sym);
        }else{
            handleUndeclaredSymbol(id);
        }
    }

    bool only_trivial_slice = true;
    assert(potential_loop_vars.empty()); //Should be non-recursive, should be cleared after use
    size_t num_subscripts = parse_tree->getNumArgs(lhs) - 1;
    for(size_t i = 0; i < num_subscripts; i++){
        ParseNode sub = parse_tree->arg(lhs, i+1);
        Op type = parse_tree->getOp(sub);
        if(type == OP_IDENTIFIER && !declared(sub)){
            potential_loop_vars.push_back(sub);
        }else{
            only_trivial_slice &= (type == OP_SLICE) && parse_tree->getNumArgs(sub) == 1;
            resolveExpr(sub);
        }
    }

    if(!potential_loop_vars.empty() & only_trivial_slice){
        if(num_subscripts > 2){
            error(parse_tree->arg<3>(lhs), INDEX_OUT_OF_RANGE);
            potential_loop_vars.clear();
            return;
        }

        parse_tree->setOp(pn, OP_ELEMENTWISE_ASSIGNMENT);
        increaseLexicalDepth(SCOPE_NAME("-ewise assign-")  parse_tree->getLeft(pn));
        size_t vars_start = symbols->size();
        for(ParseNode pn : potential_loop_vars){
            bool success = defineLocalScope(pn, false);
            (void)success;
            assert(success);
        }
        resolveExpr(rhs);

        for(size_t i = 0; i < potential_loop_vars.size(); i++){
            Symbol* sym = (*symbols)[vars_start + i];
            ParseNode var = potential_loop_vars[potential_loop_vars.size()-1];
            sym->is_ewise_index = true;
            if(!sym->is_used){
                error(var, UNUSED_ELEM_AGN_INDEX);
                sym->is_used = true;
            }
        }

        decreaseLexicalDepth(parse_tree->getRight(pn));
        potential_loop_vars.clear();
    }else if(!potential_loop_vars.empty()){
        for(ParseNode pn : potential_loop_vars)
            // error(pn, BAD_READ_OR_SUBSCRIPT);
            handleUndeclaredSymbol(pn);
        potential_loop_vars.clear();
    }else{
        resolveExpr(rhs);
    }
}

bool SymbolLexicalResolver::resolvePotentialIdSub(ParseNode pn) alloc_except {
    if(parse_tree->getNumArgs(pn) != 2) return false;

    ParseNode id = parse_tree->lhs(pn);
    ParseNode sub = parse_tree->rhs(pn);

    if(parse_tree->getOp(id) != OP_IDENTIFIER ||
       (parse_tree->getOp(sub) != OP_IDENTIFIER && parse_tree->getOp(sub) != OP_INTEGER_LITERAL) ||
       (declared(id) && declared(sub)))
        return false;

    parse_tree->setOp(pn, OP_IDENTIFIER);
    code_model.fixSubIdDocMap(pn);

    return true;
}

template <bool allow_imp_mult>
void SymbolLexicalResolver::resolveReference(ParseNode pn) alloc_except {
    Typeset::Selection c = parse_tree->getSelection(pn);

    auto lookup = lexical_map->find(c);
    if(lookup == lexical_map->end()){
        auto lookup = predef.find(c.isTextSelection() ? c.strView() : c.str());
        if(lookup != predef.end()){
            Op read_type = lookup->second;
            parse_tree->setOp(pn, read_type);
            c.format(SEM_PREDEF);
            switch(read_type){
                case OP_TRANSPOSE:
                    code_model.dispatchCompilerWarning(
                        parse_tree->getSelection(pn), SettingId::TransposeT, ErrorCode::TRANSPOSE_T);
                    break;
            }

            return;
        }else if(allow_imp_mult
                && (parse_tree->getOp(pn) == OP_IDENTIFIER
                    || parse_tree->getOp(pn) == OP_SUBSCRIPT_ACCESS)){
            const Typeset::Marker left = parse_tree->getLeft(pn);
            const Typeset::Marker right = parse_tree->getRight(pn);
            if(left.text == right.text) resolveIdMult(pn, left, right);
            else resolveScriptMult(pn, left, right);
        }else{
            handleUndeclaredSymbol(pn);
        }
    }else{
        assert(parse_tree->getOp(pn) == OP_IDENTIFIER || parse_tree->getOp(pn) == OP_SUBSCRIPT_ACCESS);
        if(parse_tree->getOp(pn) == OP_SUBSCRIPT_ACCESS) code_model.fixSubIdDocMap(pn);
        parse_tree->setOp(pn, OP_IDENTIFIER);
        resolveReference(pn, lookup->second);
    }
}

void SymbolLexicalResolver::resolveReference(ParseNode pn, Symbol* sym) alloc_except {
    if(class_index != NONE && sym->local_index < class_index){
        parse_tree->setSym(pn, sym);
        assert(parse_tree->getOp(pn) == OP_IDENTIFIER);
        successful_lookup_maybe_member_refs.push_back(pn);
    }else{
        symbol_table->resolveReference(pn, sym, closure_depth);
    }
}

void Forscape::SymbolLexicalResolver::handleUndeclaredSymbol(ParseNode pn, bool allow_declaration) alloc_except {
    if(in_class){
        if(in_class_with_parents){
            failed_lookup_maybe_member_refs.push_back(pn);
        }else{
            code_model.error(parse_tree->getSelection(pn), ErrorCode::BAD_READ);
        }
    }else{
        if(in_type){
            defineLocalScope(pn);
            parse_tree->setOp(pn, OP_SYMBOLIC_VAR);
            parse_tree->setInferredType(pn, TypeSystem::SYM_INT);
            symbol_table->symbols.back()->type = TypeSystem::SYM_INT;
        }else if(allow_declaration && code_model.shared_resources->settings.getImplicitSymbolDeclarationOption() == ImplicitSymbolDeclarationOption::ALLOW){
            defineLocalScope(pn);
            parse_tree->setOp(pn, OP_SYMBOLIC_VAR);
        }else{
            assert(!allow_declaration || code_model.shared_resources->settings.getImplicitSymbolDeclarationOption() == ImplicitSymbolDeclarationOption::ERROR);
            code_model.error(parse_tree->getSelection(pn), ErrorCode::BAD_READ);
        }
    }
}

static std::vector<FORSCAPE_UNORDERED_MAP<Typeset::Selection, Symbol*>::iterator> implicit_mult_hits;

void SymbolLexicalResolver::resolveIdMult(ParseNode pn, Typeset::Marker left, Typeset::Marker right) alloc_except {
    Typeset::Marker m = left;
    implicit_mult_hits.clear();

    // First pass checks if the characters can resolve as an implicit multiplication,
    // before we start modifying the parse tree, tokens, and doc map.
    while(m != right){
        m.incrementGrapheme();
        if(m.index == m.text->numChars()) m = right;

        Typeset::Selection sel(left, m);
        auto lookup = lexical_map->find(sel);
        if(lookup == lexical_map->end()){
            if(!sel.isTextSelection()){
                handleUndeclaredSymbol(pn);
                return;
            }

            auto predef_lookup = predef.find(sel.strView());
            if(predef_lookup == predef.end()){
                handleUndeclaredSymbol(pn);
                return;
            }else{
                lookup = lexical_map->end();
            }
        }
        implicit_mult_hits.push_back(lookup);
        left = m;
    }

    // Now make the modifications after determining this identifier actually resolves
    // as implicit multiplication, e.g. "xyz" => "x*y*z".
    parse_tree->prepareNary();
    left = parse_tree->getLeft(pn);
    Typeset::Text* t = left.text;

    // Since we are breaking 1 token into multiple tokens late in the process, we need
    // to edit the document to token map.
    typedef TextCodeModelCache::Entry DocMapEntry;
    std::vector<DocMapEntry>& cache_to_edit = t->code_model_cache.entries;
    std::vector<DocMapEntry> backup;

    // EVENTUALLY: this could be better than linear search
    size_t cache_index = 0;
    while(cache_to_edit.at(cache_index++).text_start != left.index);

    // Since the token map is ordered from left-to-right in the text, backup and remove
    // the part to the right, also fully deleting existing entry.
    backup.insert(backup.end(), cache_to_edit.cbegin() + cache_index, cache_to_edit.cend());
    cache_to_edit.resize(cache_index-1);

    m = left;
    size_t hit_index = 0;
    while(m != right){
        m.incrementGrapheme();
        if(m.index == m.text->numChars()) m = right;

        Typeset::Selection sel(left, m);
        auto lookup = implicit_mult_hits[hit_index++];
        ParseNode pn = parse_tree->addTerminal(OP_IDENTIFIER, sel);

        // Create new tokens for each factor, and add them to the document map,
        // establishing the text => token => parse_node links.
        cache_to_edit.push_back(DocMapEntry(left.index, m.index, code_model.tokens.size()));
        code_model.tokens.push_back(Token(sel, TokenTypes::IDENTIFIER, pn));

        if(lookup != lexical_map->end()){
            resolveReference(pn, lookup->second);
        }else{
            parse_tree->setOp(pn, predef.find(sel.strView())->second);
            sel.format(SEM_PREDEF);
        }
        parse_tree->addNaryChild(pn);
        left = m;
    }

    // Now restore the doc map after the insertion point
    cache_to_edit.insert(cache_to_edit.end(), backup.cbegin(), backup.cend());

    ParseNode mult = parse_tree->finishNary(OP_IMPLICIT_MULTIPLY);

    parse_tree->setNodeRef(pn, mult);
    parse_tree->setOp(pn, OP_SINGLE_CHAR_MULT_PROXY);
}

void SymbolLexicalResolver::resolveScriptMult(ParseNode pn, Typeset::Marker left, Typeset::Marker right) alloc_except {
    assert(left.text != right.text);

    Typeset::Marker m = left;
    Typeset::Marker end(m.text, m.text->numChars());
    Typeset::Marker new_right = end;
    end.decrementGrapheme();
    if(left == end || predef.find(Typeset::Selection(end, new_right).strView()) != predef.end()){
        handleUndeclaredSymbol(pn);
        return;
    }

    implicit_mult_hits.clear();
    while(m != end){
        m.incrementGrapheme();
        Typeset::Selection sel(left, m);
        auto lookup = lexical_map->find(sel);
        if(lookup == lexical_map->end()){
            auto predef_lookup = predef.find(sel.strView());
            if(predef_lookup == predef.end()){
                handleUndeclaredSymbol(pn);
                return;
            }else{
                lookup = lexical_map->end();
            }
        }
        implicit_mult_hits.push_back(lookup);
        left = m;
    }

    ParseNode new_id = parse_tree->addTerminal(OP_IDENTIFIER, Typeset::Selection(end, new_right));
    parse_tree->prepareNary();
    parse_tree->addNaryChild(new_id);
    for(size_t i = 1; i < parse_tree->getNumArgs(pn); i++)
        parse_tree->addNaryChild(parse_tree->arg(pn, i));
    ParseNode script = parse_tree->finishNary(parse_tree->getOp(pn), Typeset::Selection(end, right));
    resolveExpr(script);

    left = parse_tree->getLeft(pn);

    typedef TextCodeModelCache::Entry DocMapEntry;
    std::vector<DocMapEntry>& cache_to_edit = m.text->code_model_cache.entries;
    auto backup = cache_to_edit.back();
    cache_to_edit.pop_back();

    parse_tree->prepareNary();
    m = left;
    size_t hit_index = 0;
    while(m != end){
        m.incrementGrapheme();
        Typeset::Selection sel(left, m);
        auto lookup = implicit_mult_hits[hit_index++];
        ParseNode pn = parse_tree->addTerminal(OP_IDENTIFIER, sel);

        cache_to_edit.push_back(DocMapEntry(left.index, m.index, code_model.tokens.size()));
        code_model.tokens.push_back(Token(sel, TokenTypes::IDENTIFIER, pn));

        if(lookup != lexical_map->end()){
            resolveReference(pn, lookup->second);
        }else{
            parse_tree->setOp(pn, predef.find(sel.strView())->second);
            sel.format(SEM_PREDEF);
        }
        parse_tree->addNaryChild(pn);
        left = m;
    }

    backup.text_start = end.index;
    cache_to_edit.push_back(backup);
    if(parse_tree->getOp(script) == OP_IDENTIFIER) code_model.fixSubIdDocMap(script);
    else code_model.tokens[cache_to_edit.back().index].pn = parse_tree->lhs(script);

    parse_tree->addNaryChild(script);
    ParseNode mult = parse_tree->finishNary(OP_IMPLICIT_MULTIPLY);

    parse_tree->setNodeRef(pn, mult);
    parse_tree->setOp(pn, OP_SINGLE_CHAR_MULT_PROXY);
}

void SymbolLexicalResolver::resolveConditional1(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        ParseNode pn) alloc_except {
    resolveExpr( parse_tree->arg<0>(pn) );
    resolveBody( SCOPE_NAME(name)  parse_tree->arg<1>(pn) );
}

void SymbolLexicalResolver::resolveConditional2(ParseNode pn) alloc_except {
    resolveExpr( parse_tree->arg<0>(pn) );
    resolveBody( SCOPE_NAME("-if-")  parse_tree->arg<1>(pn) );
    resolveBody( SCOPE_NAME("-else-")  parse_tree->arg<2>(pn) );
}

void SymbolLexicalResolver::resolveFor(ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME("-for-")  parse_tree->getLeft(parse_tree->arg<1>(pn)));
    resolveStmt(parse_tree->arg<0>(pn));
    resolveExpr(parse_tree->arg<1>(pn));
    resolveStmt(parse_tree->arg<2>(pn));
    resolveStmt(parse_tree->arg<3>(pn));
    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveRangedFor(ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME("-foreach-")  parse_tree->getLeft(parse_tree->arg<1>(pn)));
    defineLocalScope(parse_tree->arg<0>(pn));
    resolveExpr(parse_tree->arg<1>(pn));
    resolveStmt(parse_tree->arg<2>(pn));
    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveSettingsUpdate(ParseNode pn) alloc_except {
    ScopedSettings& s = code_model.shared_resources->settings;
    const auto settings_construct = code_model.shared_resources->getSettingsConstruct(pn);

    s.applyDiff(settings_construct->updates);
    code_model.shared_resources->settings.link(settings_construct->updates);
}

void SymbolLexicalResolver::resolveSwitch(ParseNode pn) alloc_except {
    resolveExpr(parse_tree->arg<0>(pn));
    for(size_t i = 1; i < parse_tree->getNumArgs(pn); i++){
        ParseNode a = parse_tree->arg(pn, i);
        increaseLexicalDepth(SCOPE_NAME("case " + parse_tree->str(a))  parse_tree->getLeft(parse_tree->arg<1>(pn)));
        if(parse_tree->getOp(a) == OP_CASE) resolveExpr(parse_tree->lhs(a));
        ParseNode stmt = parse_tree->rhs(a);
        if(stmt != nullptr) resolveStmt(stmt);
        decreaseLexicalDepth(parse_tree->getRight(pn));
    }
}

void SymbolLexicalResolver::resolveBody(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME(name)  parse_tree->getLeft(pn));
    resolveStmt(pn);
    decreaseLexicalDepth(parse_tree->getRight(pn));

    switch (parse_tree->getOp(pn)) {
        case OP_EQUAL:
        case OP_ASSIGN:
            error(pn, UNUSED_VAR);
    }
}

void SymbolLexicalResolver::resolveBlock(ParseNode pn) alloc_except {
    for(size_t i = 0; i < parse_tree->getNumArgs(pn); i++){
        ParseNode child = parse_tree->arg(pn, i);
        const Op op = parse_tree->getOp(child);
        if(op != OP_ALGORITHM) continue;
        ParseNode alg_name = parse_tree->algName(child);
        const bool success = defineLocalScope(alg_name);
        if(!success) continue;
        symbols->back()->defining_stmt = pn;

        Symbol* alg_sym = parse_tree->getSym(alg_name);
        assert(alg_sym != nullptr);
        TypeIndex type = code_model.shared_resources->ts.createFunction(child, 0, 0);
        code_model.shared_resources->ts.setReturnType(type, TypeSystem::ALG_NOT_COMPILED);
        alg_sym->type = type;
        parse_tree->setInferredType(child, type);
    }

    for(size_t i = 0; i < parse_tree->getNumArgs(pn); i++)
        resolveStmt( parse_tree->arg(pn, i) );

    //Re-order functions
    // static std::vector<ParseNode> algs;
    // for(size_t i = parse_tree->getNumArgs(pn); i-->0;){
    //     ParseNode child = parse_tree->arg(pn, i);

    //     //Non-capturing algorithms are moved to the top
    //     const Op op = parse_tree->getOp(child);
    //     if(op == OP_ALGORITHM
    //        && parse_tree->valCapList(child) == NONE
    //        && parse_tree->getNumArgs(parse_tree->refCapList(child)) == 0){
    //         algs.push_back(child);
    //     }else{
    //         parse_tree->setArg(pn, i+algs.size(), child);
    //     }
    // }
    // for(size_t i = algs.size(); i-->0;)
    //     parse_tree->setArg(pn, algs.size()-i-1, algs[i]);
    // algs.clear();
}

void SymbolLexicalResolver::resolveLexicalScope(ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME("Anonymous")  parse_tree->getLeft(pn));
    resolveBlock(pn);
    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveDefault(ParseNode pn) alloc_except {
    for(size_t i = 0; i < parse_tree->getNumArgs(pn); i++)
        resolveExpr(parse_tree->arg(pn, i));
}

template<bool is_lambda>
void SymbolLexicalResolver::resolveAlgorithm(ParseNode pn) alloc_except {
    ParseNode val_cap = parse_tree->valCapList(pn);
    ParseNode params = parse_tree->paramList(pn);
    ParseNode body = parse_tree->body(pn);

    size_t val_cap_size = parse_tree->valListSize(val_cap);
    for(size_t i = 0; i < val_cap_size; i++){
        ParseNode capture = parse_tree->arg(val_cap, i);
        resolveReference(capture);
    }

    #ifndef NDEBUG
    std::string closure_name;
    #endif

    if(is_lambda){
        #ifndef NDEBUG
        closure_name = "-lambda-";
        #endif
    }else{
        ParseNode name = parse_tree->algName(pn);
        const Typeset::Selection sel = parse_tree->getSelection(name);
        auto lookup = lexical_map->find(sel);
        assert(lookup != lexical_map->end());
        Symbol* sym = lookup->second;
        assert(sym->declaration_lexical_depth == lexical_depth);

        #ifndef NDEBUG
        closure_name = sel.str();
        #endif
    }

    increaseClosureDepth(SCOPE_NAME(closure_name)  parse_tree->getLeft(body), pn);

    for(size_t i = 0; i < val_cap_size; i++){
        ParseNode capture = parse_tree->arg(val_cap, i);
        defineLocalScope(capture, false, false);
        symbols->back()->is_captured_by_value = true;
        symbols->back()->is_closure_nested = true;
        symbols->back()->comment = nullptr; //EVENTUALLY: maybe take the comment of the referenced var
    }

    bool expect_default = false;
    cutoff = symbols->size();
    parse_tree->setLiftedSourceIndex(params, code_model.getNumLiftedPhrases());
    for(size_t i = 0; i < parse_tree->getNumArgs(params); i++){
        ParseNode param = parse_tree->arg(params, i);

        // Handle default arguments
        if(parse_tree->getOp(param) == OP_EQUAL){
            resolveExpr(parse_tree->rhs(param));
            param = parse_tree->lhs(param);
            expect_default = true;
        }else if(expect_default){
            error(param, EXPECT_DEFAULT_ARG);
        }

        // Handle type specifications
        if(parse_tree->getOp(param) == OP_IN){
            resolveType(parse_tree->rhs(param));
            param = parse_tree->lhs(param);
        }

        bool success = defineLocalScope( param, false );
        if(!success) error(param, REDEFINE_PARAMETER);
    }
    cutoff = std::numeric_limits<size_t>::max();

    if(is_lambda){
        resolveExpr(body);
    }else{
        ParseNode ret_type = parse_tree->algRetType(pn);
        if(ret_type != nullptr) resolveType(ret_type);

        resolveStmt(body);
    }

    for(size_t i = 0; i < parse_tree->getNumArgs(params); i++){
        ParseNode param = parse_tree->arg(params, i);
        if(parse_tree->getOp(param) == OP_EQUAL) param = parse_tree->lhs(param);
        if(parse_tree->getOp(param) == OP_IN) param = parse_tree->lhs(param);
        if(parse_tree->getOp(param) == OP_ERROR) continue;
        if(Symbol* sym = parse_tree->getSym(param)){
            sym->is_const = !sym->is_reassigned;
        }
    }

    decreaseClosureDepth(parse_tree->getRight(body));

    const size_t nvalcap = parse_tree->valListSize(val_cap);
    const size_t nrefcap = symbol_table->numRefCap(parse_tree->getRefCapFrame(parse_tree->refCapList(pn)));
    if(is_lambda || nvalcap > 0 || nrefcap > 0){
        TypeIndex fn_type = code_model.shared_resources->ts.createFunction(pn, nvalcap, nrefcap);
        code_model.shared_resources->ts.setReturnType(fn_type, TypeSystem::ALG_NOT_COMPILED);
        parse_tree->setInferredType(pn, fn_type);
        if(!is_lambda){
            if(Symbol* sym = parse_tree->getSym(parse_tree->algName(pn)))
                sym->type = fn_type;
        }
    }
}

void Forscape::SymbolLexicalResolver::resolveCall(ParseNode pn) alloc_except {
    resolveExpr(parse_tree->arg(pn, 0));
    bool encountered_named_arg = false;
    size_t num_positional_args = 0;
    for(size_t i = 1; i < parse_tree->getNumArgs(pn); i++){
        ParseNode arg = parse_tree->arg(pn, i);
        if(parse_tree->getOp(arg) == OP_EQUAL_TO){
            parse_tree->setOp(arg, OP_EQUAL);
            encountered_named_arg = true;
            if(parse_tree->getNumArgs(arg) != 2){
                error(arg, AMBIGIOUS_DEFAULT_ARG);
                resolveDefault(arg);
                continue;
            }

            ParseNode lhs = parse_tree->lhs(arg);
            if(parse_tree->getOp(lhs) != OP_IDENTIFIER){
                error(lhs, NON_LVALUE);
                resolveDefault(arg);
                continue;
            }

            // EVENTUALLY: keyword args must be linked in the whole-program stage in general
            parse_tree->setOp(lhs, OP_KEYWORD_ARG);
            parse_tree->setKeywordArgIndex(arg, symbol_table->keyword_args.size());
            symbol_table->addKeywordArg(parse_tree->getSelection(lhs), lhs);

            code_model.liftSource(lhs);
            resolveExpr(parse_tree->rhs(arg));
        }else{
            if(encountered_named_arg) error(arg, POSITIONAL_ARG_AFTER_NAMED_ARGS);
            else { resolveExpr(arg); num_positional_args++; }
        }
    }

    parse_tree->setNumPositionalArgs(pn, num_positional_args);
    reassociateSingleCharMult(pn);
}

void SymbolLexicalResolver::reassociateSingleCharMult(ParseNode pn) alloc_except {
    if(parse_tree->getNumArgs(pn) == 0) return;
    ParseNode lhs = parse_tree->arg<0>(pn);
    if(lhs == nullptr || parse_tree->getOp(lhs) != OP_SINGLE_CHAR_MULT_PROXY) return;

    ParseNode mult = parse_tree->getNodeRef(lhs);
    if(mult == nullptr || parse_tree->getNumArgs(mult) < 2) return;

    const size_t nfactors = parse_tree->getNumArgs(mult);
    ParseNode last_factor = parse_tree->arg(mult, nfactors - 1);
    const Op op = parse_tree->getOp(pn);
    const size_t nargs = parse_tree->getNumArgs(pn);

    parse_tree->prepareNary();
    parse_tree->addNaryChild(last_factor);
    for(size_t i = 1; i < nargs; i++)
        parse_tree->addNaryChild(parse_tree->arg(pn, i));
    ParseNode inner = parse_tree->finishNary(op, parse_tree->getSelection(pn));
    if(op == OP_CALL) parse_tree->setNumPositionalArgs(inner, parse_tree->getNumPositionalArgs(pn));

    parse_tree->setArg(mult, nfactors - 1, inner);
    parse_tree->setOp(pn, OP_SINGLE_CHAR_MULT_PROXY);
    parse_tree->setNodeRef(pn, mult);
}

void SymbolLexicalResolver::attachComments() alloc_except {
    if(symbol_table->symbols.empty()) return;

    FORSCAPE_UNORDERED_MAP<ParseNode, Symbol*> decl_map;
    decl_map.reserve(symbol_table->symbols.size());
    for(Symbol* sym : symbol_table->symbols){
        if(sym->parse_node != nullptr && sym->comment == nullptr)
            decl_map.emplace(sym->parse_node, sym);
    }
    if(decl_map.empty()) return;

    const auto& tokens = code_model.tokens;
    const size_t ntokens = tokens.size();

    auto isStandaloneComment = [&](size_t idx) noexcept -> bool {
        if(idx >= ntokens || tokens[idx].type != TokenTypes::COMMENT) return false;
        if(idx == 0) return true;
        const TokenTypes::TokenType prev_type = tokens[idx - 1].type;
        return prev_type == TokenTypes::NEWLINE || prev_type == TokenTypes::COMMENT;
    };

    for(size_t i = 0; i < ntokens; i++){
        ParseNode pn = tokens[i].pn;
        if(pn == nullptr) continue;
        auto it = decl_map.find(pn);
        if(it == decl_map.end()) continue;
        Symbol* sym = it->second;
        if(sym->comment != nullptr) continue;

        // 1. Prefer a trailing comment to the right of this declaration on the same line.
        size_t paren_depth = 0;
        for(size_t j = i + 1; j < ntokens; j++){
            const TokenTypes::TokenType t = tokens[j].type;
            if(t == TokenTypes::NEWLINE || t == TokenTypes::ENDOFFILE) break;
            if(t == TokenTypes::COMMENT){
                sym->comment = &tokens[j].sel;
                break;
            }
            if(t == TokenTypes::LEFTPAREN){
                paren_depth++;
            }else if(t == TokenTypes::RIGHTPAREN){
                if(paren_depth == 0) break;
                paren_depth--;
            }else if(paren_depth == 0){
                if(t == TokenTypes::SEMICOLON) break;
                if(t == TokenTypes::COMMA){
                    if(j + 1 < ntokens && tokens[j + 1].type == TokenTypes::COMMENT)
                        sym->comment = &tokens[j + 1].sel;
                    break;
                }
            }
        }
        if(sym->comment != nullptr) continue;

        // 2. Otherwise, attach contiguous standalone comment lines immediately above.
        size_t line_start = i;
        while(line_start > 0){
            const TokenTypes::TokenType prev_t = tokens[line_start - 1].type;
            if(prev_t == TokenTypes::NEWLINE || prev_t == TokenTypes::COMMENT) break;
            line_start--;
        }
        if(line_start == 0 || !isStandaloneComment(line_start - 1)) continue;

        const size_t end = line_start - 1;
        size_t start = end;
        while(start > 0 && isStandaloneComment(start - 1)) start--;

        if(start == end){
            sym->comment = &tokens[end].sel;
        }else{
            ParseNode comment_pn = parse_tree->addTerminal(
                OP_COMMENT, Typeset::Selection(tokens[start].sel.left, tokens[end].sel.right));
            sym->comment = &parse_tree->getSelection(comment_pn);
        }
    }
}

void SymbolLexicalResolver::resolveClass(ParseNode pn) alloc_except {
    if(closure_depth != 0) error(pn, CLASS_IN_ALGORITHM);

    ParseNode name = parse_tree->className(pn);
    const SymbolIndex local_class_index = symbols->size();
    const bool success = defineLocalScope(name);
    if(!success) return;  // EVENTUALLY: need to guard against invalid ops, but can we do more?
    symbols->back()->defining_stmt = pn;

    // Resolve inheritance references
    ParseNode parents = parse_tree->parentList(pn);
    if(parents != nullptr){
        for(size_t i = 0; i < parse_tree->getNumArgs(parents); i++){
            ParseNode parent = parse_tree->arg(parents, i);
            resolveReference(parent);
        }
    }

    // Increase lexical depth
    ParseNode members = parse_tree->memberList(pn);

    #ifndef NDEBUG
    std::string closure_name;
    #endif

    const Typeset::Selection sel = parse_tree->getSelection(name);
    auto lookup = lexical_map->find(sel);
    assert(lookup != lexical_map->end());
    Symbol* sym = lookup->second;
    assert(sym->declaration_lexical_depth == lexical_depth);
    sym->type = code_model.shared_resources->ts.createClass(sym->local_index);
    sym->flag = symbol_table->class_frames.size() - 1;
    parse_tree->setScopeSegment(pn, symbol_table->scope_segments.size());

    #ifndef NDEBUG
    closure_name = sel.str();
    #endif

    increaseLexicalDepth(SCOPE_NAME(closure_name)  parse_tree->getLeft(members));
    const uint8_t old_closure_depth = closure_depth;
    closure_depth = CLASS_CLOSURE_DEPTH;
    class_index = local_class_index;

    // Declare member functions
    static constexpr MemberVisibility DEFAULT_VISIBILITY = PUBLIC;
    MemberVisibility visibility = DEFAULT_VISIBILITY;
    const size_t num_members = parse_tree->getNumArgs(members);
    for(size_t i = 0; i < num_members; i++){
        ParseNode member = parse_tree->arg(members, i);
        switch(parse_tree->getOp(member)){
            case OP_PUBLIC:
                visibility = PUBLIC;
                break;
            case OP_PRIVATE:
                visibility = PRIVATE;
                break;
            case OP_ALGORITHM:
            case OP_CLASS:
                defineClassMember(local_class_index, parse_tree->algName(member), visibility);
                break;
            default: break;
        }
    }

    // Declare and assign other members
    in_class = true;
    in_class_with_parents = (parents != nullptr);
    visibility = DEFAULT_VISIBILITY;
    const size_t failed_member_lookups_before = failed_lookup_maybe_member_refs.size();
    const size_t successful_member_lookups_before = successful_lookup_maybe_member_refs.size();

    for(size_t i = 0; i < num_members; i++){
        ParseNode member = parse_tree->arg(members, i);
        const Op op = parse_tree->getOp(member);
        switch (op) {
            case OP_PUBLIC:
                visibility = PUBLIC;
                break;
            case OP_PRIVATE:
                visibility = PRIVATE;
                break;
            case OP_IN:
                assert(parse_tree->getOp(parse_tree->lhs(member)) == OP_IDENTIFIER);
                resolveExpr(parse_tree->rhs(member));
                defineClassMember(local_class_index, parse_tree->lhs(member), visibility);
                break;
            case OP_ASSIGN:
            case OP_EQUAL:{
                resolveExpr(parse_tree->rhs(member));
                member = parse_tree->lhs(member);
                if(parse_tree->getOp(member) == OP_IN){
                    resolveExpr(parse_tree->rhs(member));
                    member = parse_tree->lhs(member);
                }
                defineClassMember(local_class_index, member, visibility, op == OP_EQUAL);
                break;
            }
            case OP_IDENTIFIER:
                defineClassMember(local_class_index, member, visibility, false);
                break;
            case OP_ENUM:
                // EVENTUALLY
                break;
            default:
                break;
        }
    }
    closure_depth = old_closure_depth;

    // Resolve references in methods
    for(size_t i = 0; i < num_members; i++){
        ParseNode member = parse_tree->arg(members, i);
        switch (parse_tree->getOp(member)) {
            case OP_ALGORITHM: resolveAlgorithm<false>(member); break;
            default: break;
        }
    }

    in_class = false;
    in_class_with_parents = false;
    class_index = NONE;

    // Determine if parents are local to this module
    bool definition_depends_on_external_module = false;
    if(parents != nullptr){
        for(size_t i = 0; i < parse_tree->getNumArgs(parents); i++){
            ParseNode parent = parse_tree->arg(parents, i);
            const Symbol* parent_sym = parse_tree->getSym(parent);
            if(parent_sym == nullptr) continue;

            if(!code_model.shared_resources->ts.isClass(parent_sym->type)){
                // A parent is inherited from another module
                definition_depends_on_external_module = true;
                break;
            }
        }
    }

    if(definition_depends_on_external_module){
        // Defer resolution since the structure of parent classes is unknown
        classes_with_external_parents.push_back(pn);
    }else if(parents != nullptr){
        // Resolve references to parent members since we can do it eagerly
        for(size_t i = 0; i < parse_tree->getNumArgs(parents); i++){
            ParseNode parent = parse_tree->arg(parents, i);
            const Symbol* parent_sym = parse_tree->getSym(parent);
            if(parent_sym == nullptr) continue;

            const size_t scope = parent_sym->flag;
            const size_t parent_mem_start = symbol_table->class_frames[scope];
            const size_t parent_mem_end = symbol_table->class_frames[scope+1];

            for(size_t j = parent_mem_start; j < parent_mem_end; j++){
                const MemberInfo& info = symbol_table->class_members[j];
                const size_t mem_sym_index = info.sym_index;
                const Symbol* mem_sym = symbol_table->symbols[mem_sym_index];
                // EVENTUALLY: std::string propogation is bad
                const auto [it, success] = symbol_table->class_member_map.insert(
                    {{local_class_index, mem_sym->sel(*parse_tree).str()}, j});
                if(success){
                    symbol_table->class_members.push_back(info);
                }else{
                    const size_t existing_member_index = it->second;
                    const MemberInfo& existing_info = symbol_table->class_members[existing_member_index];
                    const Typeset::Selection& existing_sel = symbol_table->getSel(existing_info.sym_index);
                    if(existing_info.owning_class == local_class_index){
                        // The local definition overrides a parent definition
                        code_model.dispatchCompilerWarning(
                            existing_sel, SettingId::InheritanceShadowing, ErrorCode::INHERITANCE_SHADOWING);
                    }else if(existing_info.owning_class == info.owning_class){
                        // The parent was reached by two inheritance paths, "diamond inheritance"
                        code_model.dispatchCompilerWarning(
                            existing_sel, SettingId::DiamondInheritance, ErrorCode::INHERITANCE_CYCLE);
                    }else{
                        // Multiple parents have independent implementations with the same method name
                        code_model.dispatchCompilerWarning(
                            existing_sel, SettingId::AmbiguousInheritance, ErrorCode::INHERIT_FROM_MULTIPLE_SRC);
                    }
                }
            }
        }
    }

    symbol_table->class_frames.push_back(symbol_table->class_members.size());

    // Decrease closure depth
    decreaseLexicalDepth(parse_tree->getRight(members));

    // Resolve references in classes (which do not have visibility of this class' members)
    for(size_t i = 0; i < num_members; i++){
        ParseNode member = parse_tree->arg(members, i);
        switch (parse_tree->getOp(member)) {
            case OP_CLASS: resolveClass(member); break;
            default: break;
        }
    }

    if(!definition_depends_on_external_module){
        // Resolve "maybe member" references since class is fully defined
        for(ParseNode pn : failed_lookup_maybe_member_refs){
            const auto lookup = symbol_table->class_member_map.find({local_class_index, parse_tree->str(pn)});
            if(lookup != symbol_table->class_member_map.cend()){
                const size_t member_index = lookup->second;
                const MemberInfo& info = symbol_table->class_members[member_index];
                symbol_table->resolveReference(pn, (*symbols)[info.sym_index], CLASS_CLOSURE_DEPTH);
            }else{
                parse_tree->setOp(pn, OP_ERROR);
                code_model.error(parse_tree->getSelection(pn), ErrorCode::BAD_READ);
            }
        }
        failed_lookup_maybe_member_refs.erase(
            failed_lookup_maybe_member_refs.begin() + failed_member_lookups_before,
            failed_lookup_maybe_member_refs.end());

        for(ParseNode pn : successful_lookup_maybe_member_refs){
            const auto lookup = symbol_table->class_member_map.find({local_class_index, parse_tree->str(pn)});
            if(lookup != symbol_table->class_member_map.cend()){
                const size_t member_index = lookup->second;
                const MemberInfo& info = symbol_table->class_members[member_index];
                parse_tree->setOp(pn, OP_MAYBE_MEMBER);
                symbol_table->resolveReference(pn, (*symbols)[info.sym_index], CLASS_CLOSURE_DEPTH);
            }else{
                symbol_table->resolveReference(pn, parse_tree->getSym(pn), closure_depth);
            }
        }
        successful_lookup_maybe_member_refs.erase(
            successful_lookup_maybe_member_refs.begin() + successful_member_lookups_before,
            successful_lookup_maybe_member_refs.end());
    }
}

void SymbolLexicalResolver::resolveSubscript(ParseNode pn) alloc_except {
    if(parse_tree->getNumArgs(pn) != 2){
        resolveDefault(pn);
        reassociateSingleCharMult(pn);
        return;
    }

    ParseNode id = parse_tree->lhs(pn);
    ParseNode rhs = parse_tree->rhs(pn);

    bool lhs_type_eligible = (parse_tree->getOp(id) == OP_IDENTIFIER);
    bool rhs_type_eligible = (parse_tree->getOp(rhs) == OP_IDENTIFIER || parse_tree->getOp(rhs) == OP_INTEGER_LITERAL);
    #define UNDECLARED_ELEMS (!declared(id) || (parse_tree->getOp(rhs) == OP_IDENTIFIER && !declared(rhs)))

    if(lhs_type_eligible && rhs_type_eligible && UNDECLARED_ELEMS){
        resolveReference<true>(pn);
    }else{
        resolveDefault(pn);
        reassociateSingleCharMult(pn);
    }
}

void SymbolLexicalResolver::resolveBig(ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME("-big symbol-")  parse_tree->getLeft(pn));
    ParseNode assign = parse_tree->arg<0>(pn);
    if( parse_tree->getOp(assign) != OP_ASSIGN ) return;
    ParseNode id = parse_tree->lhs(assign);
    ParseNode stop = parse_tree->arg<1>(pn);
    ParseNode body = parse_tree->arg<2>(pn);

    defineLocalScope(id, false);
    lastDefinedSymbol().is_used = true;
    resolveExpr( parse_tree->rhs(assign) );
    resolveExpr( stop );
    resolveExpr( body );

    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveDerivative(ParseNode pn) alloc_except {
    ParseNode id = parse_tree->arg<1>(pn);
    if(symPtr(id) != nullptr) resolveReference(parse_tree->arg<2>(pn));
    else parse_tree->setArg<2>(pn, nullptr);

    increaseLexicalDepth(SCOPE_NAME("-derivative-")  parse_tree->getLeft(pn));

    defineLocalScope(id, true, false);
    ParseNode expr = parse_tree->arg<0>(pn);
    resolveExpr(expr);

    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveLimit(ParseNode pn) alloc_except {
    resolveExpr(parse_tree->arg<1>(pn));
    increaseLexicalDepth(SCOPE_NAME("-limit-")  parse_tree->getLeft(pn));

    defineLocalScope(parse_tree->arg<0>(pn), true, false);
    resolveExpr(parse_tree->arg<2>(pn));

    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveIndefiniteIntegral(ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME("-indef_int-")  parse_tree->getLeft(pn));

    ParseNode id = parse_tree->arg<0>(pn);
    if(!declared(id)) defineLocalScope(id, true, false);
    resolveExpr(parse_tree->arg<1>(pn));

    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveDefiniteIntegral(ParseNode pn) alloc_except {
    resolveExpr(parse_tree->arg<1>(pn));
    resolveExpr(parse_tree->arg<2>(pn));
    increaseLexicalDepth(SCOPE_NAME("-def_int-")  parse_tree->getLeft(pn));

    defineLocalScope(parse_tree->arg<0>(pn), true, false);
    resolveExpr(parse_tree->arg<3>(pn));

    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveType(ParseNode pn) {
    assert(in_type == false);
    in_type = true;
    resolveExpr(pn);
    in_type = false;
}

void SymbolLexicalResolver::resolveSetBuilder(ParseNode pn) alloc_except {
    increaseLexicalDepth(SCOPE_NAME("-set_builder-")  parse_tree->getLeft(pn));

    ParseNode var = parse_tree->arg<0>(pn);
    if(parse_tree->getOp(var) == OP_IN) var = parse_tree->lhs(var);

    if(parse_tree->getOp(var) != OP_IDENTIFIER){
        error(var, ErrorCode::NON_LVALUE);
    }else{
        defineLocalScope(parse_tree->arg<0>(pn), true, false);
        resolveExpr(parse_tree->arg<1>(pn));
    }

    decreaseLexicalDepth(parse_tree->getRight(pn));
}

void SymbolLexicalResolver::resolveUnknownDeclaration(ParseNode pn) alloc_except {
    for(size_t i = 0; i < parse_tree->getNumArgs(pn); i++)
        defineLocalScope(parse_tree->arg(pn, i));
}

void SymbolLexicalResolver::resolveImport(ParseNode pn) alloc_except {
    ParseNode file = parse_tree->child(pn);
    const bool is_file_valid = parse_tree->getOp(file) == OP_FILE_REF;
    if(is_file_valid){
        const Typeset::Selection sel = parse_tree->getSelection(file);
        const size_t module_id = parse_tree->getModuleId(file);
        Module* module = code_model.getModule(module_id);
        symbol_table->addModuleReference(sel, module, file);
    }

    bool successfully_defined_module;

    ParseNode alias = parse_tree->getNodeRef(pn);
    if(alias == nullptr){
        Typeset::Selection id_sel = parse_tree->getSelection(file);
        std::string_view file_path = id_sel.strView();

        //Constrict the file path to the identifier, e.g. ../foo/bar.π => bar
        bool found_extension = false;
        for(size_t i = file_path.size(); i-->0;){
            switch (file_path[i]) {
                case '.':
                    if(!found_extension){
                        id_sel.right.index = id_sel.left.index + i;
                        found_extension = true;
                    }
                    break;

                case '/':
                case '\\':
                    id_sel.left.index += i+1;
                    i = 0;
                    break;
            }
        }

        ParseNode id = parse_tree->addTerminal(OP_IDENTIFIER, id_sel);
        successfully_defined_module = defineLocalScope(id);

        parse_tree->setNodeRef(pn, id);
    }else{
        successfully_defined_module = defineLocalScope(alias);
    }

    if(!successfully_defined_module || !is_file_valid) return;

    Symbol* module = symbols->back();
    module->type = TypeSystem::MODULE;
    module->module_id = parse_tree->getModuleId(file);  // Symbol value set to ModuleSharedResources*
}

void SymbolLexicalResolver::resolveFromImport(ParseNode pn) alloc_except {
    ParseNode file = parse_tree->arg<0>(pn);
    assert(parse_tree->getOp(file) == OP_FILE_REF);
    const Typeset::Selection sel = parse_tree->getSelection(file);
    const size_t module_id = parse_tree->getModuleId(file);
    Module* module = code_model.getModule(module_id);
    symbol_table->addModuleReference(sel, module, file);

    for(size_t i = 1; i < parse_tree->getNumArgs(pn); i+=2){
        ParseNode child = parse_tree->arg(pn, i);
        ParseNode alias = parse_tree->arg(pn, i+1);
        if(alias == nullptr){
            const bool success = defineLocalScope(child);
            if(success) from_imports.push_back(FromImport(module, symbols->back(), child));
            // The child shadows a local variable
        }else{
            defineLocalScope(alias);
            const Typeset::Selection& sel = parse_tree->getSelection(child);
            symbol_table->addAliasedFromImport(sel, module, child, alias);
        }
    }
}

void SymbolLexicalResolver::resolveScopeAccess(ParseNode pn) alloc_except {
    //Only resolve the leftmost part here
    ParseNode lhs = parse_tree->arg<0>(pn);
    switch (parse_tree->getOp(lhs)) {
        case OP_IDENTIFIER: resolveReference(lhs); break;
        case OP_SCOPE_ACCESS: resolveScopeAccess(lhs); break;
        default: resolveDefault(lhs); break;
    }

    // Scope lookups are cached using post-order traversal; from the leaves upward
    ParseNode rhs = parse_tree->arg<1>(pn);
    const Typeset::Selection& sel = parse_tree->getSelection(rhs);
    symbol_table->addScopeLookup(sel, rhs, pn);

    code_model.liftSourcePhrase(rhs);
    parse_tree->setKeywordArgIndex(pn, symbol_table->keyword_args.size());
    symbol_table->addKeywordArg(sel, pn);
}

bool SymbolLexicalResolver::defineLocalScope(ParseNode pn, bool immutable, bool warn_on_shadow) alloc_except {
    Typeset::Selection c = parse_tree->getSelection(pn);

    if(parse_tree->getOp(pn) == OP_SUBSCRIPT_ACCESS && !resolvePotentialIdSub(pn)){
        error(c, ASSIGN_EXPRESSION);
        return false;
    }

    if(parse_tree->getOp(pn) != OP_IDENTIFIER){
        error(c, ASSIGN_EXPRESSION);
        return false;
    }

    auto [entry, was_inserted] = lexical_map->insert({c, nullptr});
    if(was_inserted){
        entry->second = symbol_table->addSymbol(pn, lexical_depth, closure_depth, nullptr, immutable);
    }else{
        Symbol* sym = entry->second;
        if(sym->declaration_lexical_depth == lexical_depth){
            bool CONST = sym->is_const;
            error(c, CONST ? REASSIGN_CONSTANT : MUTABLE_CONST_ASSIGN);
            return false;
        }else{
            appendEntry(pn, entry->second, immutable, warn_on_shadow);
        }
    }

    symbols->back()->use_level = static_cast<uint8_t>(
        code_model.shared_resources->settings.getUnusedVariableOption());

    return true;
}

void SymbolLexicalResolver::defineClassMember(
        SymbolIndex class_index,
        ParseNode pn,
        Code::MemberVisibility visibility,
        bool immutable) noexcept {
    if(!defineLocalScope(pn, immutable)) return;
    symbols->back()->use_level = visibility;
    symbol_table->registerClassMember(class_index, pn, visibility);
}

bool SymbolLexicalResolver::declared(ParseNode pn) const noexcept {
    return lexical_map->find(parse_tree->getSelection(pn)) != lexical_map->end();
}

Symbol* SymbolLexicalResolver::symPtr(ParseNode pn) const noexcept {
    const auto& lookup = lexical_map->find(parse_tree->getSelection(pn));
    return lookup == lexical_map->end() ? nullptr : lookup->second;
}

void SymbolLexicalResolver::error(ParseNode pn, ErrorCode code) alloc_except {
    error(parse_tree->getSelection(pn), code);
}

void SymbolLexicalResolver::error(const Typeset::Selection& selection, ErrorCode code) alloc_except {
    code_model.error(selection, code);
}

void SymbolLexicalResolver::increaseLexicalDepth(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& begin) alloc_except {
    lexical_depth++;
    addScope(SCOPE_NAME(name)  begin);

    code_model.shared_resources->settings.enterScope();
}

void SymbolLexicalResolver::decreaseLexicalDepth(const Typeset::Marker& end) alloc_except {
    closeScope(end);

    for(size_t curr = active_scope_id-1; curr != NONE; curr = (*scope_segments)[curr].prev_lexical_segment_index){
        const auto& begin = symbols->cbegin() + (*scope_segments)[curr].first_sym_index;
        const auto& end = symbols->cbegin() + (*scope_segments)[curr+1].first_sym_index;
        for(auto it = begin; it < end; it++){
            const Symbol* sym = *it;
            assert(sym->declaration_lexical_depth == lexical_depth);

            if(!sym->is_used && sym->parse_node != nullptr){
                const UnusedVariableOption opt = static_cast<UnusedVariableOption>(sym->use_level);
                if(opt == UnusedVariableOption::ERROR)
                    error(sym->parse_node, UNUSED_VAR);
                else if(opt == UnusedVariableOption::WARN)
                    code_model.warn(parse_tree->getSelection(sym->parse_node), UNUSED_VAR);
            }

            if(sym->shadowed_var == nullptr)
                lexical_map->erase(sym->sel(*parse_tree)); //Much better to erase empty entries than check for them
            else
                lexical_map->find(sym->sel(*parse_tree))->second = sym->shadowed_var;
        }
    }

    lexical_depth--;

    code_model.shared_resources->settings.leaveScope();
}

void SymbolLexicalResolver::increaseClosureDepth(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& begin, ParseNode pn) alloc_except {
    ref_frames.push_back(refs.size());

    symbol_table->beginClosure(pn);
    closure_depth++;
    lexical_depth++;
    addScope(SCOPE_NAME(name)  begin, pn);
    code_model.shared_resources->settings.enterScope();
}

void SymbolLexicalResolver::decreaseClosureDepth(const Typeset::Marker& end) alloc_except {
    ParseNode fn = scope_segments->back().fn;
    parse_tree->setScopeSegment(fn, scope_segments->size()-1);

    decreaseLexicalDepth(end);
    closure_depth--;

    //Find variables which are captured by reference in this closure, also modified by inner closures
    for(size_t seg_index = scope_segments->size()-2;
        seg_index != NONE;
        seg_index = (*scope_segments)[seg_index].prev_lexical_segment_index){
        ScopeSegment& closed_seg = (*scope_segments)[seg_index];
        for(size_t i = closed_seg.usage_begin; i < closed_seg.usage_end; i++){
            const SymbolLocalUsage* usage = (*symbol_usages)[i];
            Symbol* sym = usage->sym;
            bool is_closed = (usage->prev_usage != nullptr) && sym->is_closure_nested &&
                    (!sym->is_captured_by_value || sym->declaration_closure_depth <= closure_depth);
            if(!is_closed) continue;

            //The variable is closed, so we will add it to our book keeping
            if(sym->closure_flag != NONE) refs[sym->closure_flag] = NONE; //We have a more recent entry; mark the old one with a tombstone
            sym->closure_flag = refs.size();
            refs.push_back(sym->local_index);
        }
    }

    size_t cutoff = ref_frames.back();
    ref_frames.pop_back();
    parse_tree->prepareNary();
    for(size_t i = cutoff; i < refs.size(); i++){
        SymbolIndex sym_index = refs[i];
        if(sym_index == NONE) continue; //Tombstone: this node was promoted and we'll see it later
        Symbol* sym = (*symbols)[sym_index];
        Op op = sym->declaration_closure_depth <= closure_depth ? OP_READ_UPVALUE : OP_IDENTIFIER;
        Typeset::Selection sel = symbol_table->getSel(sym_index);
        assert(sel.left != sel.right);
        ParseNode n = parse_tree->addTerminal(op, sel);
        assert(parse_tree->getSelection(n) == sel);
        if(op == OP_IDENTIFIER) parse_tree->setSym(n, sym);
        else parse_tree->setLocalSymbolIndex(n, sym_index);
        parse_tree->addNaryChild(n);
        processed_refs.push_back(n);

        if(sym->declaration_closure_depth <= (closure_depth - sym->is_captured_by_value)){
            refs[cutoff] = sym_index;
            sym->closure_flag = cutoff++;
        }
    }
    Typeset::Selection sel = parse_tree->getSelection(fn);
    ParseNode list = parse_tree->finishNary(OP_LIST, sel);
    parse_tree->setRefList(fn, list);
    symbol_table->finishClosure(fn, closure_depth+1);

    refs.resize(cutoff);
}

void SymbolLexicalResolver::makeEntry(const Typeset::Selection& c, ParseNode pn, bool immutable) alloc_except {
    assert(lexical_map->find(c) == lexical_map->end());
    (*lexical_map)[c] = symbol_table->addSymbol(pn, lexical_depth, closure_depth, nullptr, immutable);
}

void SymbolLexicalResolver::appendEntry(ParseNode pn, Symbol*& old_entry, bool immutable, bool warn_on_shadow) alloc_except {
    if(warn_on_shadow)
        code_model.shadowError(old_entry->sel(*parse_tree), parse_tree->getSelection(pn));
    old_entry = symbol_table->addSymbol(pn, lexical_depth, closure_depth, old_entry, immutable);
}

}
