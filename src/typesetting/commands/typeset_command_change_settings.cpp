#include "typeset_command_change_settings.h"

#include <typeset_construct.h>
#include <typeset_controller.h>
#include <typeset_settings.h>

namespace Forscape {

namespace Typeset {

CommandChangeSettings::CommandChangeSettings(
        SettingsConstruct* settings, const SettingsDiff& to_activate) alloc_except
    : stale_updates(to_activate), settings(settings) {}

void CommandChangeSettings::undo(Controller& c) {
    swap(c);
}

void CommandChangeSettings::redo(Controller& c) {
    swap(c);
}

void CommandChangeSettings::swap(Controller& c) noexcept {
    std::swap(static_cast<SettingsDiff&>(settings->updates), stale_updates);
    settings->expand();
    c.selectConstruct(settings); //Select to give affordance of what was changed
    #ifndef FORSCAPE_TYPESET_HEADLESS
    settings->updateString();
    #endif
}

}

}
