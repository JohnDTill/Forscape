#ifndef FORSCAPE_PROGRAM_DATA_H
#define FORSCAPE_PROGRAM_DATA_H

#include "ast_template.h"
#include "forscape_common.h"
#include <forscape_runtime_workspace.h>
#include <readerwriterqueue/readerwriterqueue.h>

namespace Forscape {

namespace Ast {
class Object;
}

struct CallFrame {
    const Typeset::Selection* origin  DEBUG_INIT_NULLPTR;
    const Typeset::Selection* destination  DEBUG_INIT_NULLPTR;

    CallFrame() noexcept = default;
    CallFrame(const Typeset::Selection* origin, const Typeset::Selection* destination) noexcept :
        origin(origin), destination(destination) {}
};

struct RuntimeError {};

struct ProgramData {
private:
    std::vector<bool> is_module_initialised;
    const std::vector<const ModuleSharedResources*> module_resources;

    /// The stack trace is not used by the runtime, but is constructed
    /// for error reporting in the main thread
    std::vector<CallFrame> stack_trace;

    std::vector<Ast::Object*> objects;

public:
    moodycamel::ReaderWriterQueue<Message> msg_queue;
    Workspace workspace;
    Ast::Stmt* ast_root = nullptr;
    Ast::Value* ret_val;

    ProgramData(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id);
    bool isModuleInitialised(size_t module_id) const noexcept;
    void setModuleInitialised(size_t module_id) noexcept;
    const ModuleSharedResources* getModuleResources(size_t module_id) noexcept;
    void pushCallFrame(ParseNodePtr origin, ParseNodePtr destination);
    void popCallFrame(DEBUG_ONLY(ParseNodePtr origin)  DEBUG_ARG(ParseNodePtr destination)) noexcept;
    void pushObject(Ast::Object& obj);
    void popObject() noexcept;
    Ast::Object& activeObjectReference() const noexcept;
    Ast::Object* activeObjectPtr() const noexcept;
    void terminateWithRuntimeError(const Error& error);
    const std::vector<CallFrame>& getStackTrace() const noexcept;
};

}

#endif  // #define FORSCAPE_PROGRAM_DATA_H
