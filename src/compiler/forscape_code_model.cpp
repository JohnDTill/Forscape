#include "forscape_code_model.h"

#include <QAction>
#include <QMenu>

static QAction* action_go_to_file = nullptr;
static Forscape::Module* go_to_file_module;

void CodeAction::init() {
    action_go_to_file = new QAction("Go to file");
    action_go_to_file->setShortcut(Qt::Key_F12);
    action_go_to_file->setToolTip("Show the source file in the editor");
}

QAction& CodeAction::actionGoToFile() noexcept {
    return *action_go_to_file;
}

void CodeAction::setupGoToFile(QMenu& menu, Forscape::Module& module) {
    menu.addAction(action_go_to_file);
    go_to_file_module = &module;
}

Forscape::Module& CodeAction::goToFileDestination() noexcept {
    return *go_to_file_module;
}

void CodeAction::goToFile(Forscape::Module& module) {
    go_to_file_module = &module;
    action_go_to_file->trigger();
}
