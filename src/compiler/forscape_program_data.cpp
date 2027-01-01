#include "forscape_program_data.h"

#include <forscape_message.h>
#include "typeset_line.h"
#include "typeset_model.h"

namespace Forscape {

ProgramData::ProgramData() noexcept
    : ts(vs) {}

ProgramData::~ProgramData() noexcept {
    drainMessages(false);
}

void ProgramData::drainMessages(bool preserve_compilation_completed) noexcept {
    bool had_compilation_completed = false;
    Message msg;
    while(msg_queue.try_dequeue(msg)){
        switch(msg.type){
            case MT_CompilationCompleted:
                if(preserve_compilation_completed) had_compilation_completed = true;
                break;
            case MT_Print:
                delete msg.payload.str;
                break;
            case MT_Error:
                delete msg.payload.error;
                break;
            case MT_ProgramFinished:
            case MT_ProgramStopped:
                break;
        }
    }
    if(had_compilation_completed) msg_queue.enqueue(Message(MT_CompilationCompleted));
}

ProgramData::ProgramData(
    const std::vector<RefCountedModuleSharedResources>& modules,
    size_t max_module_id,
    Code::ParseTree&& ast,
    const TypeSystem& ts,
    const ValueSystem& vs)
    : module_resources(modules), ast(std::move(ast)), vs(vs), ts(ts) {}

// void ProgramData::pushCallFrame(ParseNodePtr origin, ParseNodePtr destination){
//     stack_trace.push_back(CallFrame(
//         &Code::ParseTree::getSelection(origin),
//                               &Code::ParseTree::getSelection(destination)));
// }

void ProgramData::pushObject(Ast::Object& obj) {
    objects.push_back(&obj);
}

void ProgramData::popObject() noexcept {
    objects.pop_back();
}

Ast::Object& ProgramData::activeObjectReference() const noexcept {
    assert(!objects.empty());

    return *objects.back();
}

Ast::Object* ProgramData::activeObjectPtr() const noexcept {
    if(objects.empty()) return nullptr;
    else return objects.back();
}

// void ProgramData::popCallFrame(DEBUG_ONLY(ParseNode origin)  DEBUG_ARG(ParseNode destination)) noexcept {
//     assert(!stack_trace.empty());
//     assert(stack_trace.back().origin == &Code::ParseTree::getSelection(origin));
//     assert(stack_trace.back().destination == &Code::ParseTree::getSelection(destination));

//     stack_trace.pop_back();
// }

void ProgramData::terminateWithRuntimeError(const Error& error) {
    // EVENTUALLY: what information is needed? In general, we want a message describing what went wrong,
    // with plentiful links.

    Message msg(MT_Error);
    msg.payload.error = new Error(error);
    msg_queue.enqueue(msg);

    // Exceptions are generally frowned upon because the runtime cost of throwing is relatively high.
    // However, the cost for not throwing is low, and in this case we do want to prevent any further
    // execution when an error occurs (there is no benefit in further execution for the sake of the code
    // model, as in the earlier stages). There is no remaining effort being delayed for the program,
    // and potentially the worker thread is only delayed in picking up a new task.
    //
    // The only thing potentially faster would be a jump, but that avoids stack unwinding which calls
    // destructors on scope exit, so would need careful scrutiny for memory safety.
    throw RuntimeError();
}

const std::vector<CallFrame>& Forscape::ProgramData::getStackTrace() const noexcept {
    return stack_trace;
}

}
