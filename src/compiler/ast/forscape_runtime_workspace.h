#ifndef FORSCAPE_RUNTIME_WORKSPACE_H
#define FORSCAPE_RUNTIME_WORKSPACE_H

#include "ast_template.h"
#include <forscape_common.h>
#include "forscape_runtime_heap.h"
#include "forscape_runtime_keyword_matcher.h"
#include <forscape_thread_shared_resources.h>

namespace Forscape {

class Workspace {
public:
    Workspace(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id) noexcept;
    const Ast::Value* getValue(const Symbol& sym);
    const Ast::Value*& getLValue(const Symbol& sym);
    void setValue(const Symbol& sym, const Ast::Value* value);
    void backupScopeValues(const std::vector<const Symbol*>& scope_vars);
    void restoreScopeValues(const std::vector<const Symbol*>& scope_vars) noexcept;
    UpvalueIndex createUpvalue(const Symbol& sym, const Ast::Value* value);
    UpvalueIndex getUpvalueCountedReference(const Symbol& sym) noexcept;

    KeywordId memoiseKeyword(std::string_view str);
    void setParameter(KeywordId param_id, Ast::Expr* expr) noexcept;
    void clearParameter(KeywordId param_id) noexcept;
    bool initialiseParameter(KeywordId param_id, Ast::Expr* expr) noexcept;
    bool removeParameter(KeywordId param_id, Ast::Expr*& expr_removed) noexcept;
    bool hasValue(KeywordId param_id) const noexcept;

private:
    const std::vector<const ModuleSharedResources*>& rsc_map;

    struct SymbolRuntimeInfo {
        union Data {
            const Ast::Value* value;
            UpvalueIndex upvalue_index;
            Data() noexcept { upvalue_index = NONE; }
        } data;

        DEBUG_ONLY( const Symbol* debug_symbol = nullptr; )
    };

    SymbolRuntimeInfo& getSymbolRuntimeInfo(const Symbol& symbol) noexcept;
    const SymbolRuntimeInfo& getSymbolRuntimeInfo(const Symbol& symbol) const noexcept;

    std::vector<size_t> module_global_index_start;
    std::vector<size_t> symbol_global_index_to_unique_index_map;
    std::vector<SymbolRuntimeInfo> symbol_runtime_info;

    // Stack
    std::vector<const Ast::Value*> stack;

    // Heap
    Heap heap;
    KeywordMatcher keyword_matcher;
};

}

#endif  // #define FORSCAPE_RUNTIME_WORKSPACE_H
