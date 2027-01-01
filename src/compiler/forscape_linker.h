#ifndef FORSCAPE_LINKER_H
#define FORSCAPE_LINKER_H

#include "forscape_common.h"
#include "forscape_parse_tree.h"
#include "forscape_symbol.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"
#include <vector>

namespace Forscape {

/// Lowers already-compiled module ASTs into a single executable ProgramData AST
/// in dependency order and assigns VM stack offsets keyed directly by Symbol*.
class Linker {
public:
    Code::ParseTree& ast;
    ValueSystem& vs;
    TypeSystem& ts;

private:
    struct SymbolLinkInfo {
        size_t stack_slot = NONE;
        ParseNode cloned_alg = nullptr;
        bool captured_by_ref = false;
        bool linked = false;
    };

    std::vector<ModuleSharedResources*> module_resources;
    std::vector<size_t> module_symbol_offsets;
    std::vector<SymbolLinkInfo> symbol_info;
    std::vector<uint8_t> linked_modules;

    ModuleSharedResources* m = nullptr;
    Code::ParseTree* m_ast = nullptr;
    TypeSystem* m_ts = nullptr;
    ValueSystem* m_vs = nullptr;

    std::vector<ParseNode> global_stmt_stack;
    size_t stack_size = 0;
    size_t local_stack_size = 0;
    size_t function_depth = 0;

public:
    Linker(
        Code::ParseTree& ast,
        TypeSystem& ts,
        ValueSystem& vs,
        const std::vector<ModuleSharedResources*>& module_resources) noexcept;
    void link(ModuleSharedResources& entry_point);

private:
    void linkModule(ModuleSharedResources& module);
    void activateModule(ModuleSharedResources& module);

    void linkGlobalStmt(ParseNode pn);
    void linkGlobalAssignment(ParseNode pn);

    ParseNode clone(ParseNode pn);
    ParseNode cloneAlgorithm(ParseNode pn);
    ParseNode cloneDefault(ParseNode pn);
    ParseNode cloneSymbol(ParseNode pn);
    ParseNode cloneValue(ParseNode pn);

    ParseNode resolveScopeAccess(ParseNode pn);

    void setSimplification(ParseNode pn, ValueIndex v);
    TypeIndex cloneType(const TypeSystem& src_ts, const ValueSystem& src_vs, TypeIndex src_type);

    void resolveImport(ParseNode pn);
    void resolveFromImport(ParseNode pn);

    void assignOffsets(ParseNode pn) noexcept;
    void assignAlgorithmOffsets(ParseNode pn) noexcept;
    void assignCallOffsets(ParseNode pn) noexcept;
    void assignBigOpOffsets(ParseNode pn) noexcept;
    void assignDefiniteIntegralOffsets(ParseNode pn) noexcept;
    void assignDerivativeOffsets(ParseNode pn) noexcept;
    void assignElementwiseOffsets(ParseNode pn) noexcept;
    void assignRangedForOffsets(ParseNode pn) noexcept;
    size_t globalSymbolId(const Symbol* sym) const noexcept;
    size_t allocSlot(const Symbol* sym) noexcept;
    size_t& activeStackSize() noexcept { return function_depth > 0 ? local_stack_size : stack_size; }
};

}  // namespace Forscape

#endif  // #define FORSCAPE_LINKER_H
