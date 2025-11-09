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
    call_stack.push_back(CallFrame(origin, destination));
}

void ProgramData::getStackTrace(std::string& out) const {
    if(call_stack.size() == 1){
        const Typeset::Selection& entry = Code::ParseTree::getSelection(call_stack[0].destination);
        const Typeset::Model* entry_model = entry.getModel();

        out += "In ";
        // DO THIS: make a link to the main file
        out += entry_model->path.empty() ? "main file" : entry_model->path;
        out += ':';
        out += '\n';
    }

    for(size_t i = 1; i < call_stack.size(); i++){
        const CallFrame& call_frame = call_stack[i];
        const Typeset::Selection& origin = Code::ParseTree::getSelection(call_frame.origin);
        const Typeset::Selection& destination = Code::ParseTree::getSelection(call_frame.destination);

        out += "From ";
        out += origin.getModel()->path;
        // DO THIS: make link
        out += ':';
        out += '\n';
        out += "    Line ";
        out += std::to_string(origin.getStartLine()->id + 1);
        out += ": ";
        out += origin.str();
        // DO THIS: make link
        out += "\n⇒ ";
        out += destination.getModel()->path;
        // DO THIS: make link
    }
}

void ProgramData::popCallFrame(DEBUG_ONLY(ParseNodePtr origin)  DEBUG_ARG(ParseNodePtr destination)) noexcept {
    assert(!call_stack.empty());
    assert(call_stack.back().origin == origin);
    assert(call_stack.back().destination == destination);

    call_stack.pop_back();
}

void ProgramData::terminateWithRuntimeError() {
    Message msg(MT_Error);
    std::string* str = new std::string;
    msg.payload.str = *str;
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

}
