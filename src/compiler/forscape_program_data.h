#ifndef FORSCAPE_PROGRAM_DATA_H
#define FORSCAPE_PROGRAM_DATA_H

#include "ast_template.h"
#include "forscape_common.h"
#include <readerwriterqueue/readerwriterqueue.h>

namespace Forscape {

// Since the threads are designed to be safe with no synchronisation, the module resources
// must be read-only. The program must do some bookkeeping for which modules it has used.
struct ModuleRuntimeInfo {
    ModuleSharedResources* rsc;
    bool is_init = false;
    size_t symbol_offset;
};

struct SymbolRuntimeInfo {
    union {
        const Ast::Value* value;
        size_t upvalue_index;
    } data;

    #ifndef NDEBUG
    bool is_upvalue;
    #endif

    SymbolRuntimeInfo() noexcept { data.upvalue_index = NONE; }
};

struct UpvalueInfo {
    const Ast::Value* value;
    size_t reference_count = 1;
    size_t unique_symbol_index;
};

struct ParameterInfo {
    Ast::Expr* expr DEBUG_INIT_NULLPTR;
};

struct ProgramData {
    moodycamel::ReaderWriterQueue<Message> msg_queue;

    std::vector<ModuleRuntimeInfo> module_runtime_info;
    std::vector<size_t> symbol_to_runtime_info_map;
    std::vector<SymbolRuntimeInfo> symbol_runtime_info;
    size_t getSymbolUniqueIndex(size_t module_id, size_t symbol_id) const noexcept;
    SymbolRuntimeInfo& getSymbolInfo(size_t module_id, size_t symbol_id) noexcept;

    const Ast::Value* getValue(size_t module_id, size_t symbol_id) const noexcept;
    size_t getHeapIndex(size_t module_id, size_t symbol_id) const noexcept;
    size_t createUpvalue(size_t module_id, size_t symbol_id, const Ast::Value* value);

    std::vector<const Ast::Value*> stack;
    const Ast::Value* ret_val;

    std::vector<UpvalueInfo> upvalues;
    std::vector<size_t> available_upvalue_indices;

    Ast::Stmt* ast_root = nullptr;

    FORSCAPE_UNORDERED_MAP<std::string_view, size_t> memoised_identifiers;
    std::vector<ParameterInfo> parameter_info;
    size_t memoiseParameterOrArgumentId(std::string_view str);
};

}

#endif  // #define FORSCAPE_PROGRAM_DATA_H
