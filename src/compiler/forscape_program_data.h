#ifndef FORSCAPE_PROGRAM_DATA_H
#define FORSCAPE_PROGRAM_DATA_H

#include "ast_template.h"
#include "forscape_common.h"
#include <forscape_runtime_workspace.h>
#include <readerwriterqueue/readerwriterqueue.h>

namespace Forscape {

struct RuntimeError {};

struct ProgramData {
private:
    std::vector<bool> is_module_initialised;
    const std::vector<const ModuleSharedResources*> module_resources;

    /// The call stack is not used by the runtime, but is constructed
    /// for error reporting in the main thread
    struct CallFrame {
        const ParseNodePtr origin  DEBUG_INIT_NULLPTR;
        const ParseNodePtr destination  DEBUG_INIT_NULLPTR;

        CallFrame() noexcept = default;
        CallFrame(const ParseNodePtr origin, const ParseNodePtr destination) noexcept :
            origin(origin), destination(destination) {}
    };
    std::vector<CallFrame> call_stack;

public:
    moodycamel::ReaderWriterQueue<Message> msg_queue;
    Workspace workspace;
    Ast::Stmt* ast_root = nullptr;
    const Ast::Value* ret_val;

    ProgramData(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id);
    bool isModuleInitialised(size_t module_id) const noexcept;
    void setModuleInitialised(size_t module_id) noexcept;
    const ModuleSharedResources* getModuleResources(size_t module_id) noexcept;
    void pushCallFrame(ParseNodePtr origin, ParseNodePtr destination);
    void popCallFrame(DEBUG_ONLY(ParseNodePtr origin)  DEBUG_ARG(ParseNodePtr destination)) noexcept;
    void getStackTrace(std::string& out) const;
    void terminateWithRuntimeError();
};

}

#endif  // #define FORSCAPE_PROGRAM_DATA_H
