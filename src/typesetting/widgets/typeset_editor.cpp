#include "typeset_editor.h"

#include "code_error_types.h"
#include "forscape_project.h"
#include "typeset_editor_scrollbar.h"
#include <typeset_integral_preference.h>
#include "typeset_line.h"
#include "typeset_model.h"
#include "typeset_recommender.h"
#include <typeset_settings.h>
#include "typeset_tooltip.h"
#include <QEvent>
#include <QHelpEvent>
#include <QScrollBar>

// DO THIS: delete this logging after finding the issue
#include <iostream>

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

    setObjectName("Editor");
}

void Editor::clickLink(Model* model, size_t line) {
    emit goToModel(model, line);
}

void Editor::populateContextMenuFromModel(QMenu& menu, double x, double y) {
    if(showErrors()){
        for(const auto& err : project.getModule(model)->getErrors())
            if(err.sel.containsWithEmptyMargin(x, y))
                err.populateContextMenu(menu);
        for(const ModuleError* err = project.getModule(model)->getModuleErrors();
            err != nullptr;
            err = err->getNext())
            if(err->getError().sel.containsWithEmptyMargin(x, y))
                err->getError().populateContextMenu(menu);
        for(const auto& err : project.getModule(model)->getWarnings())
            if(err.sel.containsWithEmptyMargin(x, y))
                err.populateContextMenu(menu);
        for(const ModuleError* err = project.getModule(model)->getModuleWarnings();
            err != nullptr;
            err = err->getNext())
            if(err->getError().sel.containsWithEmptyMargin(x, y))
                err->getError().populateContextMenu(menu);
    }

    const size_t index = model->cacheAt(x, y);
    project.getModule(model)->populateContextMenu(menu, index);
}

void Editor::updateHighlightingFromTextCursorLocation(){
    highlighted_words.clear();
    project.getModule(model)->populateHighlightWords(highlighted_words, controller.active);
    updateAfterHighlightChange();
}

bool Editor::showErrors() const noexcept {
    return project.hasTimePassedSinceParse(0.75);
}

void Editor::changeModelStub() {
    highlighted_words.clear();
    hovered_words.clear();
}

void Editor::showCommasInLargeNumbers() {
    emit setCommasInLargeNumbers(!display_commas_in_numbers);
}

void Editor::goToLine(size_t line_num){
    if(line_num > model->lines.size()) return;
    controller.setBothToBackOf(model->lines[line_num]->back());
    updateXSetpoint();
    updateWithoutSignal();
}

void Editor::updateAfterHighlightChange() noexcept {
    update();
    v_scroll->update();
}

void Editor::comment() {
    commentStub();
}

void Editor::fullUpdate(bool text_changed) {
    // DO THIS: the update will attempt to paint this before it is set from the code model
    // (probably go back to using a stub in the update)
    highlighted_words.clear();

    View::fullUpdate(text_changed);

    // This must come after the re-parse
    updateHighlightingFromTextCursorLocation();
}

bool Editor::event(QEvent* ev) {
    if (ev->type() == QEvent::ToolTip) {
        const QPoint screen_pos = static_cast<QHelpEvent*>(ev)->pos();
        const size_t index = model->cacheAt(xModel(screen_pos.x()), yModel(screen_pos.y()));
        project.getModule(model)->resolveTooltip(screen_pos, index, this);

        ev->ignore();
        return true;
    }else if(ev->type() == QEvent::Wheel){
        Tooltip::hideText();
    }
    return View::event(ev);
}

void Editor::commentStub() {
    if(allow_write) controller.comment();
}

void Editor::drawBackgroundStub(Painter& painter, double yT, double yB) {
    if(!search_selection.isEmpty())
        if(search_selection.overlapsY(yT, yB))
            search_selection.paintError(painter, COLOUR_BACKGROUND, COLOUR_LINK);

    if(showErrors()){
        // Paint warnings
        for(const auto& warning : project.getModule(model)->getWarnings()){
            assert(warning.sel.getModel() == model);
            warning.sel.paintError(painter, COLOUR_WARNINGBACKGROUND, COLOUR_WARNINGBORDER);
        }
        for(const ModuleError* warn = project.getModule(model)->getModuleWarnings();
            warn != nullptr;
            warn = warn->getNext()){
            assert(warn->getError().sel.getModel() == model);
            warn->getError().sel.paintError(painter, COLOUR_WARNINGBACKGROUND, COLOUR_WARNINGBORDER);
        }

        // Paint errors
        for(const auto& error : project.getModule(model)->getErrors()){
            assert(error.sel.getModel() == model);
            error.sel.paintError(painter);
        }
        for(const ModuleError* err = project.getModule(model)->getModuleErrors();
            err != nullptr;
            err = err->getNext()){
            assert(err->getError().sel.getModel() == model);
            err->getError().sel.paintError(painter);
        }
        if(const Error* rt_err = project.getModule(model)->getRuntimeError()){
            if(rt_err->sel.getModel() == model) rt_err->sel.paintError(painter);
        }
    }

    // Paint occurences of identifier under text cursor
    for(const Selection& c : highlighted_words){
        assert(c.getModel() == model);
        if(c.overlapsY(yT, yB)) c.paintHighlight(painter);
    }

    // Paint occurences of hovered identifier
    for(const Selection& c : hovered_words){
        assert(c.getModel() == model);
        if(c.overlapsY(yT, yB)) c.paintHighlight(painter);
    }
}

void Editor::drawGroupingStub(Painter& painter, double yT, double yB) {
    const Typeset::Marker loc = controller.active;
    std::vector<Typeset::Selection> groupings;
    std::vector<Construct*> construct_groupings;
    project.getModule(model)->populateGroupings(loc, groupings, construct_groupings);

    for(const Typeset::Selection& sel : groupings)
        sel.left.text->paintGrouping(painter, sel.left.index);

    for(Construct* con : construct_groupings)
        con->paintGrouping(painter);
}

void Editor::findUsagesStub() {
    project.getModule(model)->findUsages(controller.active);
}

void Editor::findUsagesStub(double x, double y) {
    project.getModule(model)->findUsages(model->cacheAt(x, y));
}

void Editor::goToDefinitionStub() {
    project.getModule(model)->followSymbol(controller.active);
}

void Editor::goToDefinitionStub(double x, double y) {
    project.getModule(model)->followSymbol(model->cacheAt(x, y));
}

void Editor::recommend(bool allow_no_hint) {
    Recommender::recommend(this, project.getModule(model), allow_no_hint);
}

void Editor::renameIdentifierStub() {
    project.getModule(model)->renameIdentifier(controller.active);
}

void Editor::renameIdentifierStub(double x, double y) {
    project.getModule(model)->renameIdentifier(model->cacheAt(x, y));
}

void Editor::resolveHoverStub(double x, double y) {
    // Report error reason
    if(showErrors())
        for(const auto& err : project.getModule(model)->getErrors()){
            if(err.sel.containsWithEmptyMargin(x, y)){
                const QPoint msg_pos = QPoint(xScreen(x), yScreen(y));
                const double x_left = xScreen(err.sel.left.x());
                const double x_right = xScreen(err.sel.right.x());
                const double y_top = yScreen(err.sel.yTop());
                const double y_bot = yScreen(err.sel.yBot());
                const QRect bounds(QPoint(x_left, y_top), QSize(x_right-x_left, y_bot - y_top));
                Tooltip::showError(msg_pos, std::string(err.getMessage()), this, bounds);
                return;
            }
        }

    if(showErrors())
        for(const ModuleError* module_error = project.getModule(model)->getModuleErrors();
                module_error != nullptr;
                module_error = module_error->getNext()){

            const Error& err = module_error->getError();
            if(err.sel.containsWithEmptyMargin(x, y)){
                const QPoint msg_pos = QPoint(xScreen(x), yScreen(y));
                const double x_left = xScreen(err.sel.left.x());
                const double x_right = xScreen(err.sel.right.x());
                const double y_top = yScreen(err.sel.yTop());
                const double y_bot = yScreen(err.sel.yBot());
                const QRect bounds(QPoint(x_left, y_top), QSize(x_right-x_left, y_bot - y_top));
                Tooltip::showError(msg_pos, std::string(err.getMessage()), this, bounds);
                return;
            }
        }

    if(showErrors()){
        if(const Error* rt_err = project.getModule(model)->getRuntimeError()){
            if(rt_err->sel.getModel() == model && rt_err->sel.containsWithEmptyMargin(x, y)){
                const QPoint msg_pos = QPoint(xScreen(x), yScreen(y));
                const double x_left = xScreen(rt_err->sel.left.x());
                const double x_right = xScreen(rt_err->sel.right.x());
                const double y_top = yScreen(rt_err->sel.yTop());
                const double y_bot = yScreen(rt_err->sel.yBot());
                const QRect bounds(QPoint(x_left, y_top), QSize(x_right-x_left, y_bot - y_top));
                Tooltip::showError(msg_pos, std::string(rt_err->getMessage()), this, bounds);
                return;
            }
        }
    }

    // Report warning reason
    if(showErrors()){
        for(const auto& err : project.getModule(model)->getWarnings()){
            if(err.sel.containsWithEmptyMargin(x, y)){
                const QPoint msg_pos = QPoint(xScreen(x), yScreen(y));
                const double x_left = xScreen(err.sel.left.x());
                const double x_right = xScreen(err.sel.right.x());
                const double y_top = yScreen(err.sel.yTop());
                const double y_bot = yScreen(err.sel.yBot());
                const QRect bounds(QPoint(x_left, y_top), QSize(x_right-x_left, y_bot - y_top));
                Tooltip::showError(msg_pos, std::string(err.getMessage()), this, bounds, SEM_WARNING);
                return;
            }
        }
        for(const ModuleError* module_warn = project.getModule(model)->getModuleWarnings();
                module_warn != nullptr;
                module_warn = module_warn->getNext()){
            const Error& err = module_warn->getError();
            if(err.sel.containsWithEmptyMargin(x, y)){
                const QPoint msg_pos = QPoint(xScreen(x), yScreen(y));
                const double x_left = xScreen(err.sel.left.x());
                const double x_right = xScreen(err.sel.right.x());
                const double y_top = yScreen(err.sel.yTop());
                const double y_bot = yScreen(err.sel.yBot());
                const QRect bounds(QPoint(x_left, y_top), QSize(x_right-x_left, y_bot - y_top));
                Tooltip::showError(msg_pos, std::string(err.getMessage()), this, bounds, SEM_WARNING);
                return;
            }
        }
    }

    // Other tooltips are shown with a delay, not here
}

void Editor::moveToStartOfLine() {
    controller.moveToStartOfIndentedLine();
}

void Editor::selectToStartOfLine() {
    controller.selectStartOfIndentedLine();
}

void Editor::insertNewline() {
    if(controller.isNested()) return;

    Module* m = project.getModule(model);
    const size_t num_spaces = m->getNumSpacesForNewline(controller.active);
    std::string str;
    str.resize(num_spaces + 1);
    str[0] = '\n';
    for(size_t i = 1; i <= num_spaces; i++)
        str[i] = ' ';
    controller.insertSerial(str);
}

void Editor::keystroke(const std::string& str) {
    if(str.size() == 1) switch(str[0]){
        case '}':
        case ')':
        case ']':
            if(controller.isNested() || !controller.active.onlySpacesLeft()) break;
            // DO THIS: indent appropriately when a closing symbol is added
    }

    View::keystroke(str);
}

}

}
