#include "forscape_program_data.h"

#include <forscape_message.h>
#include "typeset_line.h"
#include "typeset_model.h"

namespace Forscape {

ProgramData::ProgramData(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id)
        : module_resources(rsc_map), workspace(modules, module_resources, max_module_id) {
    is_module_initialised.resize(max_module_id + 1, false);
}

bool ProgramData::isModuleInitialised(size_t module_id) const noexcept {
    assert(module_id < is_module_initialised.size());
    return is_module_initialised[module_id];
}

void ProgramData::setModuleInitialised(size_t module_id) noexcept {
    assert(module_id < is_module_initialised.size());
    is_module_initialised[module_id] = true;
}

const ModuleSharedResources* ProgramData::getModuleResources(size_t module_id) noexcept {
    assert(module_id < module_resources.size());
    assert(module_resources[module_id] != nullptr);

    return module_resources[module_id];
}

void ProgramData::pushCallFrame(ParseNodePtr origin, ParseNodePtr destination){
    stack_trace.push_back(CallFrame(
        &Code::ParseTree::getSelection(origin),
                              &Code::ParseTree::getSelection(destination)));
}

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

void ProgramData::popCallFrame(DEBUG_ONLY(ParseNodePtr origin)  DEBUG_ARG(ParseNodePtr destination)) noexcept {
    assert(!stack_trace.empty());
    assert(stack_trace.back().origin == &Code::ParseTree::getSelection(origin));
    assert(stack_trace.back().destination == &Code::ParseTree::getSelection(destination));

    stack_trace.pop_back();
}

void ProgramData::terminateWithRuntimeError(const Error& error) {
    // DO THIS: what information is needed? In general, we want a message describing what went wrong,
    // with plentiful links.

    Message msg(MT_Error);
    msg.payload.error = error;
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
