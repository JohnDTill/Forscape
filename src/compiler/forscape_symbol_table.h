#ifndef FORSCAPE_SCOPE_TREE_H
#define FORSCAPE_SCOPE_TREE_H

#include <forscape_common.h>
#include "forscape_monotonic_arena.h"
#include "forscape_symbol.h"
#include "typeset_selection.h"
#include "typeset_text.h"
#include <limits>
#include <type_traits>
#include <vector>

#if !defined(NDEBUG) && !defined(FORSCAPE_TYPESET_HEADLESS)
#define SCOPE_NAME(x) x,
#define FORSCAPE_USE_SCOPE_NAME
#else
#define SCOPE_NAME(x)
#endif

namespace Forscape {

struct ModuleSharedResources;
static constexpr uint8_t CLASS_CLOSURE_DEPTH = std::numeric_limits<uint8_t>::max();

namespace Code {

class ParseTree;

struct ScopeSegment {
    SymbolIndex first_sym_index  DEBUG_INIT_UNITIALISED(SymbolIndex);
    ScopeSegmentIndex parent_lexical_segment_index  DEBUG_INIT_UNITIALISED(ScopeSegmentIndex);
    ScopeSegmentIndex prev_lexical_segment_index  DEBUG_INIT_UNITIALISED(ScopeSegmentIndex);
    Typeset::Marker start_of_selection;
    ParseNode fn = nullptr;
    size_t usage_begin  DEBUG_INIT_UNITIALISED(size_t);
    size_t usage_end = NONE;

    #ifdef FORSCAPE_USE_SCOPE_NAME
    size_t name_start;
    size_t name_size;
    #endif

    ScopeSegment(
        #if !defined(NDEBUG) && !defined(FORSCAPE_TYPESET_HEADLESS)
        size_t name_start,
        size_t name_size,
        #endif
        const Typeset::Marker& start,
        ParseNode closure,
        ScopeSegmentIndex parent,
        ScopeSegmentIndex prev,
        SymbolIndex sym_begin,
        size_t usage_begin
        ) noexcept;

    bool isStartOfScope() const noexcept;
};

struct SymbolLocalUsage {
    const Typeset::Selection sel;
    SymbolLocalUsage* prev_usage = nullptr;
    Symbol* sym = nullptr;
    ParseNode parse_node = nullptr;

    SymbolLocalUsage() noexcept = default;
    SymbolLocalUsage(
        SymbolLocalUsage* prev_usage,
        Symbol* sym,
        const Typeset::Selection& sel,
        ParseNode parse_node) noexcept;
    SymbolLocalUsage* prevUsage() const noexcept { return prev_usage; }
    Symbol* symbol() const noexcept { return sym; }
    bool isDeclaration() const noexcept { return prev_usage == nullptr; }
};

static_assert(std::is_trivially_destructible_v<SymbolLocalUsage>,
              "SymbolLocalUsage must be trivially destructible for MonotonicArena");

struct SymbolExternalUsage {
    const Typeset::Selection sel;
    SymbolExternalUsage* prev_usage = nullptr;
    SymbolExternalUsage* next_usage = nullptr;
    Module* module = nullptr;
    Symbol* symbol = nullptr;
    const ParseNode field = nullptr;
    const ParseNode access_pn = nullptr;

    SymbolExternalUsage() noexcept = default;
    SymbolExternalUsage(const Typeset::Selection& sel, ParseNode field, ParseNode access_pn) noexcept;
    SymbolExternalUsage(const Typeset::Selection& sel, Module* module, ParseNode field) noexcept;
    SymbolExternalUsage(const Typeset::Selection& sel, Module* module, ParseNode field, ParseNode access_pn) noexcept;

    void linkToParseNode(ParseTree& parse_tree) noexcept;

    void linkToSymbol(Symbol* symbol) noexcept {
        assert(this->symbol == nullptr);
        assert(prev_usage == nullptr && next_usage == nullptr);
        this->symbol = symbol;
        next_usage = symbol->first_external_usage;
        if(next_usage) next_usage->prev_usage = this;
        symbol->first_external_usage = this;

        // DO THIS: how do you link the ParseNode to the symbol? Convert to symbol pointers?
    }

    void removeFromSymbol() noexcept {
        if(symbol == nullptr) return;

        if(next_usage) next_usage->prev_usage = prev_usage;
        if(prev_usage) prev_usage->next_usage = next_usage;
        else symbol->first_external_usage = next_usage;

        symbol = nullptr;
        next_usage = nullptr;
        prev_usage = nullptr;
    }
};

static_assert(std::is_trivially_destructible_v<SymbolExternalUsage>,
              "SymbolExternalUsage must be trivially destructible for MonotonicArena");

enum MemberVisibility {
    PRIVATE,
    PUBLIC,
};

struct MemberInfo {
    const SymbolIndex sym_index  DEBUG_INIT_NONE;
    const SymbolIndex owning_class  DEBUG_INIT_NONE;
    MemberVisibility visibility;

    MemberInfo() noexcept = default;
    MemberInfo(SymbolIndex sym_index, SymbolIndex owning_class, MemberVisibility visibility) noexcept
        : sym_index(sym_index), owning_class(owning_class), visibility(visibility) {}
};

typedef size_t MemberInfoIndex;

class SymbolTable {
public:
    // Stable-address arena owning all Symbol and SymbolLocalUsage allocations
    MonotonicArena arena;

    // Used in local resolution phase
    std::vector<Symbol*> symbols;
    FORSCAPE_UNORDERED_MAP<Typeset::Selection, Symbol*> lexical_map;
    std::vector<ScopeSegment> scope_segments;
    std::vector<SymbolLocalUsage*> symbol_usages;
    ParseTree& parse_tree;
    ModuleSharedResources& rsc;

    std::vector<MemberInfo> class_members;
    // EVENTUALLY: string is nested alloc, could use same way to access and hash lifted source
    // (probably memoise all identifiers)
    FORSCAPE_UNORDERED_MAP<std::pair<SymbolIndex, std::string>, MemberInfoIndex> class_member_map;
    std::vector<MemberInfoIndex> class_frames;

    // Used in global resolution phase
    std::vector<SymbolExternalUsage*> aliased_from_imports;
    std::vector<SymbolExternalUsage*> scope_lookups;
    Symbol file_entry;
    std::vector<SymbolExternalUsage*> module_references;
    std::vector<SymbolLocalUsage*> keyword_args;

    #ifndef NDEBUG
    static std::unordered_set<const Symbol*> all_symbols;
    static bool isValidSymbolPtr(const Symbol* const ptr) noexcept;
    ~SymbolTable() noexcept;
    #endif

    #ifdef FORSCAPE_USE_SCOPE_NAME
    std::string scope_names;
    std::string_view getName(const ScopeSegment& scope) const noexcept {
        return std::string_view(scope_names.data()+scope.name_start, scope.name_size);
    }
    #endif

    SymbolTable(ModuleSharedResources& rsc, ParseTree& parse_tree) noexcept
        : parse_tree(parse_tree), rsc(rsc) {
        file_entry.last_local_usage = nullptr;
        class_frames.push_back(0);
        closed_var_frames.push_back(0);
    }

    void registerClassMember(SymbolIndex class_index, ParseNode field, MemberVisibility visibility);
    Symbol* addSymbol(ParseNode pn, size_t lexical_depth, size_t closure_depth, Symbol* shadowed, bool is_const) alloc_except;
    SymbolLocalUsage* addKeywordArg(const Typeset::Selection& sel, ParseNode pn) alloc_except;
    SymbolExternalUsage* addAliasedFromImport(const Typeset::Selection& sel, Module* module, ParseNode field, ParseNode access_pn) alloc_except;
    SymbolExternalUsage* addScopeLookup(const Typeset::Selection& sel, ParseNode field, ParseNode access_pn) alloc_except;
    SymbolExternalUsage* addModuleReference(const Typeset::Selection& sel, Module* module, ParseNode field) alloc_except;
    size_t containingScope(const Typeset::Marker& m) const noexcept;
    const Typeset::Selection& getSel(size_t sym_index) const noexcept;
    void getLocalUsages(const Symbol* symbol, std::vector<Typeset::Selection>& occurences) const;
    void getLocalUsagesWithoutAlias(const Symbol* symbol, std::vector<Typeset::Selection>& occurences) const;
    bool isLocal(const Symbol* const sym) const noexcept;
    bool isLocal(const SymbolExternalUsage* const usage) const noexcept;
    size_t getIndex(const Symbol* const sym) const noexcept;
    void getScopeSymbols(ParseNode closure_pn, std::vector<const Symbol*>& scope_vars) const;
    void getClassMembers(size_t class_index, std::vector<std::string>& members) const;
    size_t lexicalScopeHeadIndex(size_t lexical_scope_index) const noexcept;
    size_t lexicalScopeHeadIndexNonglobal(size_t lexical_scope_index) const noexcept;

    void reset() noexcept;
    void init(const Typeset::Marker& doc_start);
    void addScope(
        #ifdef FORSCAPE_USE_SCOPE_NAME
        const std::string& name,
        #endif
        const Typeset::Marker& start, ParseNode closure = nullptr) alloc_except;
    void closeScope(const Typeset::Marker& stop) alloc_except;
    void finalize() noexcept;

    struct ScopedVarKey {
        SymbolIndex symbol_index;
        Typeset::Selection sel;
        ScopedVarKey(SymbolIndex symbol_root, const Typeset::Selection& sel) noexcept : symbol_index(symbol_root), sel(sel) {}
        bool operator==(const ScopedVarKey& other) const noexcept {
            return symbol_index == other.symbol_index && sel == other.sel; }
    };
    struct HashScopedVarKey {
        std::size_t operator()(const ScopedVarKey& s) const {
            return s.symbol_index ^ std::hash<Typeset::Selection>()(s.sel);
        }
    };

    void resolveReference(ParseNode pn, Symbol* sym, size_t closure_depth) alloc_except;
    void resolveMemberReference(ParseNode pn, Symbol* sym, size_t ref_id);
    void resolveKeywordReference(ParseNode pn, Symbol* sym, size_t ref_id);
    void populateVariablesInScope(std::vector<std::string>& names, const Typeset::Marker& loc) const;

    void backupTypes(ParseNode pn);
    void restoreTypes(DEBUG_ONLY(ParseNode debug_pn));

    std::vector<TypeIndex> scope_backup;
    std::vector<ParseNode> backup_frames;

    std::vector<SymbolIndex> closed_vars;
    std::vector<size_t> closed_var_frames;

    void beginClosure(ParseNode fn);
    void finishClosure(ParseNode fn, size_t closure_depth);

    const size_t numRefCap(size_t closure_frame) const noexcept {
        assert(closure_frame < closed_var_frames.size());
        return closed_var_frames[closure_frame] - closed_var_frames[closure_frame-1]; }
    const size_t refCapSymIndex(size_t closure_frame, size_t frame_index) const noexcept {
        assert(frame_index < numRefCap(closure_frame));
        return closed_vars[closed_var_frames[closure_frame-1] + frame_index];
    }

    void formatMatrix(const Symbol& sym);
};

}

}

#endif // FORSCAPE_SCOPE_TREE_H
