#include "typeset_editor.h"

#include "forscape_project.h"
#include "typeset_editor_scrollbar.h"
#include <typeset_integral_preference.h>
#include "typeset_line.h"
#include "typeset_model.h"
#include <typeset_settings.h>
#include <QScrollBar>

namespace Forscape {

namespace Typeset {

Editor::Editor(Project& project, QAction* show_line_number_action)
    : View(show_line_number_action),
      project(project) {

    delete View::v_scroll;
    v_scroll = new VerticalScrollBar(Qt::Vertical, this, *this);
    View::v_scroll = v_scroll;
    connect(v_scroll, SIGNAL(valueChanged(int)), this, SLOT(update()));
    v_scroll->setCursor(Qt::ArrowCursor);

    allow_zoom = true;
}

void Editor::clickLink(Model* model, size_t line) {
    emit goToModel(model, line);
}

void Editor::populateContextMenuFromModel(QMenu& menu, double x, double y) {
    const size_t index = model->cacheAt(x, y);
    if(index == NONE) return;
    project.getModule(model)->populateContextMenu(menu, index);
}

void Editor::updateHighlightingFromCursorLocation(){
    highlighted_words.clear();

    // DO THIS - this is atrocious! Clean up the View and subclasses already
    //if(Editor* editor = dynamic_cast<Editor*>(this))
    //    editor->project.getModule(model)->populateHighlightWords(highlighted_words, controller.active);

    update();
    updateAfterHighlightChange();
}

void Editor::showCommasInLargeNumbers() {
    emit setCommasInLargeNumbers(!display_commas_in_numbers);
}

void Editor::goToLine(size_t line_num){
    if(line_num > model->lines.size()) return;
    controller.setBothToBackOf(model->lines[line_num]->back());
    updateXSetpoint();
    fullUpdate();
}

void Editor::updateAfterHighlightChange() noexcept {
    update();
    v_scroll->update();
}

void Editor::comment() {
    commentStub();
}

void Editor::commentStub() {
    if(allow_write){
        controller.comment();
        updateXSetpoint();
    }
}

void Editor::drawBackgroundStub(Painter& painter, double yT, double yB) {
    if(!search_selection.isEmpty())
        if(search_selection.overlapsY(yT, yB))
            search_selection.paintError(painter);

    for(const Selection& c : highlighted_words)
        if(c.getModel() == model && c.overlapsY(yT, yB))
            c.paintHighlight(painter);
}

void Editor::goToDefinitionStub() {
    project.getModule(model)->followSymbol(controller.active);
}

}

}
