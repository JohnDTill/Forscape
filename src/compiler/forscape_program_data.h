#ifndef FORSCAPE_PROGRAM_DATA_H
#define FORSCAPE_PROGRAM_DATA_H

#include "forscape_common.h"
#include "forscape_thread_shared_resources.h"
#include <atomic>
#include <readerwriterqueue/readerwriterqueue.h>
#undef TRUE
#undef FALSE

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
struct ProgramStopped {};

struct ProgramData {
public:
    // Declared before `ast` and `program_arena` so module arenas outlive any cross-module references
    std::vector<RefCountedModuleSharedResources> module_resources;
    MonotonicArena program_arena;
    Code::ParseTree ast;
    ValueSystem vs;
    TypeSystem ts;
    std::atomic<bool> is_ready{false};
    std::atomic<bool> stop_requested{false};

    /// The stack trace is not used by the runtime, but is constructed
    /// for error reporting in the main thread
    std::vector<CallFrame> stack_trace;

    std::vector<Ast::Object*> objects;

public:
    moodycamel::ReaderWriterQueue<Message> msg_queue;

    ProgramData() noexcept;
    ~ProgramData() noexcept;

    ProgramData(
        const std::vector<RefCountedModuleSharedResources>& modules,
        size_t max_module_id,
        Code::ParseTree&& ast,
        const TypeSystem& ts,
        const ValueSystem& vs);
    // void pushCallFrame(ParseNode origin, ParseNode destination);
    // void popCallFrame(DEBUG_ONLY(ParseNode origin)  DEBUG_ARG(ParseNode destination)) noexcept;
    void pushObject(Ast::Object& obj);
    void popObject() noexcept;
    Ast::Object& activeObjectReference() const noexcept;
    Ast::Object* activeObjectPtr() const noexcept;
    void terminateWithRuntimeError(const Error& error);
    void requestStop() noexcept { stop_requested.store(true, std::memory_order_relaxed); }
    void resetStop() noexcept { stop_requested.store(false, std::memory_order_relaxed); }
    bool isStopRequested() const noexcept { return stop_requested.load(std::memory_order_relaxed); }
    void checkStop() const {
        if(stop_requested.load(std::memory_order_relaxed)) throw ProgramStopped();
    }
    void drainMessages(bool preserve_compilation_completed = false) noexcept;
    const std::vector<CallFrame>& getStackTrace() const noexcept;
};

}

#endif  // #define FORSCAPE_PROGRAM_DATA_H
