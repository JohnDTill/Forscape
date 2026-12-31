#ifndef FORSCAPE_SYMBOL_H
#define FORSCAPE_SYMBOL_H

#include "forscape_common.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"
#include <string_view>
#include <type_traits>

namespace Forscape {

typedef size_t ScopeSegmentIndex;
typedef size_t SymbolIndex;
typedef size_t SymbolUsageIndex;

class SymbolLexicalResolver;
namespace Code {
    class SymbolTable;
    struct SymbolLocalUsage;
    struct SymbolExternalUsage;
}

struct Symbol {
    // The contexts act as a single-linked list. The list will be traversed to find appropriate
    // info based on the scope's active context.
    //CodeItemIndex last_invocation_context_info;

    // This is only used if the symbol is a generic function
    // The contexts act as a single-linked list. Selecting a context from this list is used
    // to decide which context info is displayed. The context chosen here should be consistent
    // with the context of the parent scope, and any child scopes.
    //CodeItemIndex last_invocation_context;
    //CodeItemIndex active_invocation_context;

    // Double-linked list for project usages, external to the local file
    Symbol* next_from_import = nullptr;
    Symbol* prev_from_import = nullptr;
    Code::SymbolExternalUsage* first_external_usage = nullptr;

    // This is a singly-linked list to find the original variable
    Symbol* prev_from_import_including_alias = nullptr;

private:
    friend SymbolLexicalResolver;
    friend Code::SymbolTable; // Fields for the lexical pass
    Symbol* shadowed_var = nullptr;
    Code::SymbolLocalUsage* last_local_usage = nullptr;
    uint16_t declaration_lexical_depth  DEBUG_INIT_UNITIALISED(uint16_t);
    const Typeset::Selection& sel(const Code::ParseTree& parse_tree) const noexcept;

public:
    uint8_t declaration_closure_depth  DEBUG_INIT_UNITIALISED(uint8_t);
    uint8_t use_level; //EVENTUALLY: could consolidate with is_used?
    size_t local_index = NONE;
    ParseNode parse_node = nullptr;
    TypeIndex type = TypeSystem::UNINITIALISED;
    ValueIndex value = ValueSystem::UNKNOWN;
    size_t closure_flag = NONE;
    size_t flag = NONE;
    ParseNode defining_stmt = nullptr;
    ResolutionStatus resolution_status;
    size_t module_id  DEBUG_INIT_NONE;
    size_t lifted_source_index  DEBUG_INIT_NONE;
    const Typeset::Selection* comment = nullptr;
    bool is_const;
    bool is_used = false;
    bool is_reassigned = false; //Used to determine if parameters are constant
    bool is_closure_nested = false;
    bool is_ewise_index = false;
    bool is_captured_by_value = false;

    #ifndef NDEBUG
    char identifier[64] = {};
    void setDebugIdentifier(std::string_view name) noexcept;
    #endif

    Symbol() noexcept;
    Symbol(
        size_t module_id,
        size_t local_index,
        ParseNode pn,
        size_t lexical_depth,
        size_t closure_depth,
        Symbol* shadowed_var,
        bool is_const) noexcept;
    const Typeset::Selection* getComment() const noexcept;
    size_t closureIndex() const noexcept;
    const Typeset::Selection& firstOccurenceInFile() const noexcept;
    const Typeset::Selection& definition() const noexcept;
    void populateProjectOccurences(std::vector<Typeset::Selection>& occurences) const;
    void populateProjectOccurencesWithoutAlias(std::vector<Typeset::Selection>& occurences) const;
    const Typeset::Selection& sel() const noexcept;
    const Typeset::Selection& firstSel(const Code::ParseTree& parse_tree) const noexcept;
    std::string str() const noexcept;
    Code::SymbolLocalUsage* lastUsage() const noexcept { return last_local_usage; }
    Symbol* shadowedVar() const noexcept { return shadowed_var; }
    void setShadowedVar(Symbol* sym) noexcept { shadowed_var = sym; }

    void respondToFileAffectedByEdit() noexcept;

    const Symbol* getOriginalSymbol() const noexcept;
    Symbol* getOriginalSymbol() noexcept;

private:
    void invalidateLink() noexcept;
    void invalidateRuntimeData() noexcept;

    // The comment comes from the original definition, including resolving aliases.
    // This could be from a different source file.
    // DocumentSelection comment;
};

static_assert(std::is_trivially_destructible_v<Symbol>,
              "Symbol must be trivially destructible for MonotonicArena");

}

#endif  // FORSCAPE_SYMBOL_H
