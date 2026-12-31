#ifndef TYPESET_COMMAND_GLOBAL_EDIT_H
#define TYPESET_COMMAND_GLOBAL_EDIT_H

#include <typeset_command.h>

namespace Forscape {

class Module;

namespace Typeset {

class CommandGlobalEdit : public Command {
public:
    Command* command;
    Module& module;
    CommandGlobalEdit* next = nullptr;
    CommandGlobalEdit* prev = nullptr;

public:
    CommandGlobalEdit(Command* command, Module& module, CommandGlobalEdit* prev);
    virtual ~CommandGlobalEdit();
    virtual void undo(Controller& controller) override;
    virtual void redo(Controller& controller) override;
    bool doLocal(bool direction);
};

}

}

#endif  // #ifndef TYPESET_COMMAND_GLOBAL_EDIT_H
