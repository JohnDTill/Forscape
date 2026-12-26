#ifndef FORSCAPE_LINKER_H
#define FORSCAPE_LINKER_H

#include "forscape_compiler.h"

#include "forscape_error.h"
#include "forscape_parse_tree.h"
#include "forscape_symbol.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"

namespace Forscape {

struct SymbolGlobalInfo {
    TypeIndex type = TypeSystem::UNKNOWN;
    ValueIndex value = ValueSystem::UNKNOWN;
    size_t stack_index = NONE;
};

struct GlobalInfo {
    const std::vector<ModuleSharedResources*>& module_resources;
    std::vector<size_t> module_symbol_offset;
    std::vector<SymbolGlobalInfo> symbol_info;

    std::vector<Error> errors;

    template<bool known_local=false> size_t getBucketIndex(Symbol* sym) const noexcept;

    template<bool known_local=false> ModuleSharedResources& getBucket(Symbol* sym) noexcept{
        return module_resources[getBucketIndex<known_local>(sym)];
    }

    size_t getModuleIndex(size_t symbol_index) const noexcept {
        for(size_t module_index = module_symbol_offset.size(); module_index-->0;)
            if(module_symbol_offset[module_index] <= symbol_index)
                return module_index;
        assert(false);
    }

    GlobalInfo(const std::vector<ModuleSharedResources*>& module_resources);
    void addError(const Error& error);
};

class Linker {
public:
    Code::ParseTree ast;
    ValueSystem vs;
    TypeSystem ts;
    GlobalInfo global_info;

private:
    Compiler compiler;

    ModuleSharedResources* m = nullptr;
    Code::ParseTree* m_ast = nullptr;
    TypeSystem* m_ts = nullptr;
    ValueSystem* m_vs = nullptr;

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
    ParseNode cloneValue(ParseNode pn);

    ParseNode resolveScopeAccess(ParseNode pn);

    void setSimplification(ParseNode pn, ValueIndex v);

    TypeIndex cloneType(const TypeSystem& src_ts, TypeIndex src_type);

    void resolveImport(ParseNode pn);
    void resolveFromImport(ParseNode pn);

    void assignOffsets(ParseNode pn) noexcept;

    size_t stack_size = 0;
};

}  // namespace Forscape

#endif  // #define FORSCAPE_LINKER_H
