#ifndef TYPESET_COMMAND_CHANGE_SETTINGS_H
#define TYPESET_COMMAND_CHANGE_SETTINGS_H

#include <typeset_command.h>
#include <forscape_settings_diff.h>

namespace Forscape {

namespace Typeset {

class SettingsConstruct;

class CommandChangeSettings : public Command {
public:
    CommandChangeSettings(SettingsConstruct* settings, const SettingsDiff& to_activate) alloc_except;
    SettingsDiff stale_updates;

protected:
    virtual void undo(Controller& c) override final;
    virtual void redo(Controller& c) override final;

private:
    void swap(Controller& c) noexcept;

    SettingsConstruct* settings;
};

}

}

#endif // TYPESET_COMMAND_CHANGE_SETTINGS_H
