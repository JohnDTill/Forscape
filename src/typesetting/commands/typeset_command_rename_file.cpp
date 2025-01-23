#include "typeset_command_rename_file.h"

#include <forscape_module.h>
#include <forscape_project.h>

namespace Forscape {

namespace Typeset {

CommandRenameFile::CommandRenameFile(Command* command,
        Module& module,
        CommandRenameFile* prev,
        const std::filesystem::path& filename_before,
        const std::filesystem::path& filename_after)
    : CommandGlobalEdit(command, module, prev),
      filename_before(filename_before),
      filename_after(filename_after) {}

void CommandRenameFile::undo(Controller& controller) {
    module.getProject().rename(filename_after, filename_before);
    CommandGlobalEdit::undo(controller);
}

void CommandRenameFile::redo(Controller& controller) {
    module.getProject().rename(filename_before, filename_after);
    CommandGlobalEdit::redo(controller);
}

}

}
