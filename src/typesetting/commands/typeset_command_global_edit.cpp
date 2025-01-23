#include "typeset_command_global_edit.h"

#include "forscape_module.h"
#include "forscape_project.h"
#include "typeset_controller.h"
#include "typeset_model.h"

namespace Forscape {

namespace Typeset {

static bool is_local = false;

CommandGlobalEdit::CommandGlobalEdit(Command* command, Module& module, CommandGlobalEdit* prev)
    : command(command), module(module), prev(prev) {
    if(prev) prev->next = this;
}

CommandGlobalEdit::~CommandGlobalEdit() {
    delete &command;
    if(prev) prev->next = next;
    if(next) next->prev = prev;
}

void CommandGlobalEdit::undo(Controller& controller){
    if(command) command->undo(controller);
    if(is_local) return;

    std::vector<Module*> edited;
    edited.push_back(&module);

    is_local = true;
    for(CommandGlobalEdit* cmd = next; cmd; cmd = cmd->next)
        if(cmd->doLocal(false)) edited.push_back(&cmd->module);
    for(CommandGlobalEdit* cmd = prev; cmd; cmd = cmd->prev)
        if(cmd->doLocal(false)) edited.push_back(&cmd->module);
    is_local = false;

    module.getProject().reparse(edited);
}

void CommandGlobalEdit::redo(Controller& controller){
    if(command) command->redo(controller);
    if(is_local) return;

    std::vector<Module*> edited;
    edited.push_back(&module);

    is_local = true;
    for(CommandGlobalEdit* cmd = next; cmd; cmd = cmd->next)
        if(cmd->doLocal(true)) edited.push_back(&cmd->module);
    for(CommandGlobalEdit* cmd = prev; cmd; cmd = cmd->prev)
        if(cmd->doLocal(true)) edited.push_back(&cmd->module);
    is_local = false;

    module.getProject().reparse(edited);
}

bool CommandGlobalEdit::doLocal(bool direction) {
    const bool is_redo = direction;

    Typeset::Model& model = module.source_file_document;

    auto& stack = is_redo ? model.redo_stack : model.undo_stack;
    if(stack.empty() || stack.back() != this){
        // EVENTUALLY: create new actions to maintain global behaviour without violating
        //             local file stack state.
        //
        // E.g. fileA and fileB have "cat" replaced with "dog"
        //      fileA is edited
        //      The global change is undone in fileB, "dog" replaced with "cat"
        //      Make a new command in fileA replacing "dog" with "cat", linking again
        //
        // This gets messy, but I think it would be a better user experience.

        return false;
    }else{
        Controller throwaway_controller;
        if(is_redo) model.redo(throwaway_controller);
        else model.undo(throwaway_controller);

        return true;
    }
}

}

}
