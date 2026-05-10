#ifndef FORSCAPE_LINKER_H
#define FORSCAPE_LINKER_H

#include "forscape_compiler.h"

#include "forscape_parse_tree.h"
#include "forscape_symbol.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"

namespace Forscape {

class Linker {
private:
    const std::vector<ModuleSharedResources*>& module_resources;

    Code::ParseTree ast;
    TypeSystem ts;
    ValueSystem vs;

    Compiler compiler;

    ModuleSharedResources* m;
    Code::ParseTree* m_ast;
    TypeSystem* m_ts;
    ValueSystem* m_vs;

    struct SymbolGlobalInfo {
        TypeIndex type = TypeSystem::INVALID;
        ValueIndex value = NONE;
    };
    std::vector<size_t> module_symbol_offset;
    std::vector<SymbolGlobalInfo> symbol_info;

    template<bool known_local=false> SymbolGlobalInfo& getBucket(Symbol* sym) noexcept;

public:
    Linker(const std::vector<ModuleSharedResources*>& module_resources) noexcept;
    void link(ModuleSharedResources& entry_point);

private:
    std::vector<ParseNode> global_stmt_stack;
    std::vector<Symbol*> discovered_prereq;  // Symbols needed prior to a global statement

    void linkModule(ModuleSharedResources& module);
    void activateModule(ModuleSharedResources& module);

    void linkGlobalStmt(ParseNode pn);
    void linkGlobalAlgorithm(ParseNode pn);
    void linkGlobalAssignment(ParseNode pn);

    ParseNode clone(ParseNode pn);
    ParseNode cloneDefault(ParseNode pn);
    ParseNode cloneSymbol(ParseNode pn);

    ParseNode resolveScopeAccess(ParseNode pn);

    void setSimplification(ParseNode pn, ValueIndex v);

    TypeIndex cloneType(const TypeSystem& src_ts, TypeIndex src_type);

    void resolveImport(ParseNode pn);
    void resolveFromImport(ParseNode pn);
};

}  // namespace Forscape

#endif  // #define FORSCAPE_LINKER_H
