#ifndef FORSCAPE_SYMBOL_LEXICAL_RESOLVER_H
#define FORSCAPE_SYMBOL_LEXICAL_RESOLVER_H

#include "code_error_types.h"
#include "code_parsenode_ops.h"
#include "forscape_symbol_table.h"

namespace Forscape {

enum ValueType {
    ValueType_Module,  // DO THIS: consolidate with values
    ValueType_Class,
};

class Module;
struct ModuleSharedResources;
typedef Module CodeModel;

class SymbolLexicalResolver {
private:
    CodeModel& code_model;
    Code::ParseTree* parse_tree;

public:
    SymbolLexicalResolver(CodeModel& code_model) noexcept;
    void resolveLocal(Code::ParseTree& pt, Code::SymbolTable& sym_table);
    void resolveGlobal() noexcept;
    void resetOnAffected() noexcept;
    size_t getModuleId(ParseNode pn) const noexcept;
    Code::SymbolTable* symbol_table = nullptr;
    static FORSCAPE_STATIC_MAP<std::string_view, Code::Op> predef;

private:
    std::vector<Symbol>* symbols;
    FORSCAPE_UNORDERED_MAP<Typeset::Selection, SymbolIndex>* lexical_map;
    std::vector<Code::ScopeSegment>* scope_segments;
    std::vector<Code::SymbolLocalUsage>* symbol_usages;
    size_t active_scope_id;
    static constexpr size_t GLOBAL_DEPTH = 0;
    uint16_t lexical_depth = GLOBAL_DEPTH;
    uint8_t closure_depth = 0;
    size_t cutoff = std::numeric_limits<size_t>::max();

    std::vector<SymbolIndex> refs;
    std::vector<size_t> ref_frames;
    std::vector<ParseNode> processed_refs;

    std::vector<ParseNode> potential_loop_vars;

    bool in_class = false;
    bool in_class_with_parents = false;
    SymbolIndex class_index = NONE;

    bool in_type = false;

    // To be resolved in global stage after local lexical resolution
    struct FromImport {
        Module* module;
        size_t symbol_index;
        ParseNode id;

        FromImport() noexcept = default;
        FromImport(Module* module, size_t symbol_index, ParseNode id) noexcept
            : module(module), symbol_index(symbol_index), id(id) {}
    };
    std::vector<FromImport> from_imports;

    std::vector<ParseNode> classes_with_external_parents;
    std::vector<ParseNode> failed_lookup_maybe_member_refs;
    std::vector<ParseNode> successful_lookup_maybe_member_refs;

    void resolveExternalFromImports() noexcept;
    void resolveExternalFromAliases() noexcept;
    void resolveExternalAccessors() noexcept;
    void resolveModuleReferences() noexcept;

    Code::ScopeSegment& activeScope() noexcept;
    void addScope(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& begin, ParseNode closure = NONE) alloc_except;
    void closeScope(const Typeset::Marker& end) noexcept;
    Symbol& lastDefinedSymbol() noexcept;
    size_t symbolIndexFromSelection(const Typeset::Selection& sel) const noexcept;
    void increaseLexicalDepth(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& begin) alloc_except;
    void decreaseLexicalDepth(const Typeset::Marker& end) alloc_except;
    void increaseClosureDepth(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& begin, ParseNode pn) alloc_except;
    void decreaseClosureDepth(const Typeset::Marker& end) alloc_except;
    void makeEntry(const Typeset::Selection& c, ParseNode pn, bool immutable) alloc_except;
    void appendEntry(ParseNode pn, size_t& old_entry, bool immutable, bool warn_on_shadow = true) alloc_except;
    void resolveStmt(ParseNode pn) alloc_except;
    void resolveExpr(ParseNode pn) alloc_except;
    void resolveImmutableDeclaration(ParseNode pn) alloc_except;
    void resolveMutableDeclaration(ParseNode pn) alloc_except;
    void resolveSymbolicDeclaration(ParseNode pn);
    void resolveAssignment(ParseNode pn) alloc_except;
    void resolveAssignmentId(ParseNode pn) alloc_except;
    void resolveAssignmentSubscript(ParseNode pn, ParseNode lhs, ParseNode rhs) alloc_except;
    bool resolvePotentialIdSub(ParseNode pn) alloc_except;
    template <bool allow_imp_mult = false> void resolveReference(ParseNode pn) alloc_except;
    void resolveReference(ParseNode pn, size_t sym_id) alloc_except;
    void handleUndeclaredSymbol(ParseNode pn, bool allow_declaration = true) alloc_except;
    void resolveIdMult(ParseNode pn, Typeset::Marker left, Typeset::Marker right) alloc_except;
    void resolveScriptMult(ParseNode pn, Typeset::Marker left, Typeset::Marker right) alloc_except;
    void resolveConditional1(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        ParseNode pn) alloc_except;
    void resolveConditional2(ParseNode pn) alloc_except;
    void resolveFor(ParseNode pn) alloc_except;
    void resolveRangedFor(ParseNode pn) alloc_except;
    void resolveSettingsUpdate(ParseNode pn) alloc_except;
    void resolveSwitch(ParseNode pn) alloc_except;
    void resolveBody(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        ParseNode pn) alloc_except;
    void resolveBlock(ParseNode pn) alloc_except;
    void resolveLexicalScope(ParseNode pn) alloc_except;
    void resolveDefault(ParseNode pn) alloc_except;
    template<bool is_lambda> void resolveAlgorithm(ParseNode pn) alloc_except;
    void resolveCall(ParseNode pn) alloc_except;
    void resolveClass(ParseNode pn) alloc_except;
    void resolveSubscript(ParseNode pn) alloc_except;
    void resolveBig(ParseNode pn) alloc_except;
    void resolveDerivative(ParseNode pn) alloc_except;
    void resolveLimit(ParseNode pn) alloc_except;
    void resolveIndefiniteIntegral(ParseNode pn) alloc_except;
    void resolveDefiniteIntegral(ParseNode pn) alloc_except;
    void resolveType(ParseNode pn);
    void resolveSetBuilder(ParseNode pn) alloc_except;
    void resolveUnknownDeclaration(ParseNode pn) alloc_except;
    void resolveImport(ParseNode pn) alloc_except;
    void resolveFromImport(ParseNode pn) alloc_except;
    void resolveScopeAccess(ParseNode pn) alloc_except;
    bool defineLocalScope(ParseNode pn, bool immutable = true, bool warn_on_shadow = true) alloc_except;
    void defineClassMember(
        SymbolIndex class_index,
        ParseNode pn,
        Code::MemberVisibility visibility,
        bool immutable = true) alloc_except;
    bool declared(ParseNode pn) const noexcept;
    size_t symIndex(ParseNode pn) const noexcept;
    void error(ParseNode pn, Code::ErrorCode code) alloc_except;
    void error(const Typeset::Selection& selection, Code::ErrorCode code) alloc_except;
};

}

#endif  // FORSCAPE_SYMBOL_LEXICAL_RESOLVER_H
