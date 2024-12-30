#include "typeset_editor.h"

#include "forscape_project.h"
#include "typeset_editor_scrollbar.h"
#include <typeset_integral_preference.h>
#include "typeset_model.h"
#include <typeset_settings.h>
#include <QScrollBar>

namespace Forscape {

namespace Typeset {

Editor::Editor(Project& project)
    : View(), project(project) {}

void Editor::clickLink(Model* model, size_t line) {
    emit goToModel(model, line);
}

void Editor::populateContextMenuFromModel(QMenu& menu, double x, double y) {
    const size_t index = model->cacheAt(x, y);
    if(index == NONE) return;
    project.getModule(model)->populateContextMenu(menu, index);
}

void Editor::showCommasInLargeNumbers() {
    emit setCommasInLargeNumbers(!display_commas_in_numbers);
}

}

}
