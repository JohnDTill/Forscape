#include "typeset_console.h"

#include "forscape_project.h"
#include "typeset_construct.h"
#include "typeset_line.h"
#include "typeset_markerlink.h"
#include "typeset_model.h"
#include "typeset_subphrase.h"
#include <QKeyEvent>
#include <qscrollbar.h>

namespace Forscape {

namespace Typeset {

Console::Console() : View() {
    setLineNumbersVisible(false);
    setReadOnly(true);

    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
}

static void registerConsoleNumberCommas(Model& model, Text* t, size_t start_index){
    auto isDigit = [](char ch) noexcept { return ch >= '0' && ch <= '9'; };
    auto isIdentOrNumericPrefix = [](char ch) noexcept {
        return ch == '.' || ch == '_' || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    };

    for(;;){
        const std::string& s = t->getString();
        size_t i = start_index;
        while(i < s.size()){
            if(!isDigit(s[i])){
                ++i;
                continue;
            }
            const size_t num_start = i;
            while(i < s.size() && isDigit(s[i])) ++i;
            if(i - num_start >= 4 && (num_start == 0 || !isIdentOrNumericPrefix(s[num_start - 1]))){
                model.registerCommaSeparatedNumber(Selection(Marker(t, num_start), Marker(t, i)));
            }
        }
        start_index = 0;

        if(Construct* c = t->nextConstructInPhrase()){
            Text* candidate = c->frontText();
            t = candidate ? candidate : t->nextTextAsserted();
        }else if(t->isNested()){
            t = t->getParent()->asSubphrase()->textRightOfSubphrase();
        }else if(Line* l = t->getParent()->asLine()->next()){
            t = l->front();
        }else{
            break;
        }
    }
}

void Console::appendSerial(const std::string& src){
    controller.moveToEndOfDocument();
    Text* start_text = model->lastText();
    const size_t start_index = start_text->numChars();
    controller.insertSerial(src);
    registerConsoleNumberCommas(*model, start_text, start_index);
}

static void insertFileLink(
        const Model& out, const Project& project, Editor& editor, Model& model){
    const std::string filename = model.path.empty() ? "Untitled" : pathToUtf8(model.path);
    static constexpr size_t line_number = 0;
    out.lastLine()->appendConstruct(new MarkerLink(
        filename, line_number, editor, *project.getModule(&model)));
}

static void insertLineLink(
        Controller& c, const Model& out, const Project& project, Editor& editor, Model& model, const Typeset::Selection& sel){
    out.lastLine()->appendConstruct(new MarkerLink(
        *sel.left.getLine(), editor, *project.getModule(&model)));

    Text* t = out.lastText();
    t->tagBack(SEM_ERROR);
    c.moveToEndOfDocument();
    c.insertSerial(' ' + sel.str());
}

void Console::reportRuntimeError(
        const Project& project,
        Editor& editor,
        Model& entry_point,
        const std::vector<CallFrame>& stack_trace,
        const Error& error){
    controller.moveToEndOfDocument();
    if(!model->empty()) controller.insertSerial("\n");
    Text* t = model->lastText();
    t->tagBack(SEM_ERROR);
    t->setString("ERROR: program terminated due to runtime error.");
    controller.moveToEndOfDocument();
    controller.insertSerial("\n");
    insertFileLink(*model, project, editor, entry_point);
    controller.moveToEndOfDocument();
    controller.insertSerial("\n");

    Model* active_model = &entry_point;

    for(const CallFrame& call_frame : stack_trace){
        const Typeset::Selection& origin = *call_frame.origin;
        insertLineLink(controller, *model, project, editor, *active_model, origin);
        controller.moveToEndOfDocument();
        controller.insertSerial("\n");

        const Typeset::Selection& destination = *call_frame.destination;
        Model* destination_model = destination.getModel();
        if(destination_model != active_model){
            insertFileLink(*model, project, editor, *destination_model);
            controller.moveToEndOfDocument();
            controller.insertSerial("\n");
            active_model = destination_model;
        }
    }

    insertLineLink(controller, *model, project, editor, *active_model, error.sel);
    controller.moveToEndOfDocument();
    controller.insertSerial("\n");
    t = model->lastText();
    t->tagBack(SEM_ERROR);
    t->setString(error.getMessage());
    controller.moveToEndOfDocument();

    ensureCursorVisible();
    h_scroll->setValue(0);
    update();
}

void Console::keyPressEvent(QKeyEvent* e){
    if(e->key() == Qt::Key_C && e->modifiers() == Qt::ControlModifier && !controller.hasSelection()){
        emit stopRequested();
        return;
    }
    View::keyPressEvent(e);
}

void Console::paintEvent(QPaintEvent* event){
    QFrame::paintEvent(event);
    View::paintEvent(event);
}

}

}
