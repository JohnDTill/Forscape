#ifndef TYPESET_COMMAND_RENAME_FILE_H
#define TYPESET_COMMAND_RENAME_FILE_H

#include <typeset_command_global_edit.h>
#include <filesystem>

namespace Forscape {

class Module;

namespace Typeset {

class CommandRenameFile : public CommandGlobalEdit {
public:
    const std::filesystem::path filename_before;
    const std::filesystem::path filename_after;
    CommandGlobalEdit* file_references_edit;

public:
    CommandRenameFile(
        Command* command,
        Module& module,
        CommandRenameFile* prev,
        const std::filesystem::path& filename_before,
        const std::filesystem::path& filename_after);
    virtual void undo(Controller& controller) override;
    virtual void redo(Controller& controller) override;
};

}

}

#endif  // #ifndef TYPESET_COMMAND_RENAME_FILE_H
