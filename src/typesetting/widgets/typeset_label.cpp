#include "typeset_label.h"

#include "typeset_construct.h"
#include "typeset_line.h"
#include "typeset_markerlink.h"
#include "typeset_model.h"
#include "typeset_phrase.h"
#include "typeset_subphrase.h"
#include "typeset_text.h"
#include <QApplication>
#include <QMouseEvent>
#include <QScrollBar>

namespace Forscape {

namespace Typeset {

Label::Label() {
    setLineNumbersVisible(false);
    setReadOnly(true);
    v_scroll->hide();
    h_scroll->hide();
    v_scroll->setDisabled(true);
    h_scroll->setDisabled(true);
    model->is_output = true;

    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);

    expanding = true;
}

void Label::clear() noexcept {
    model->clear();

    //EVENTUALLY: Label shouldn't have a cursor
    controller.setBothToFrontOf(model->firstText());
}

void Label::appendSerial(const std::string& src){
    controller.moveToEndOfDocument();
    controller.insertSerial(src);
}

void Label::appendSerial(const std::string& src, SemanticType type) {
    Text* t = model->lastText();
    size_t index = t->numChars();
    appendSerial(src);

    for(;;){
        t->tags.push_back(SemanticTag(index, type));
        index = 0;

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

void Label::appendLink(Line& line, Editor& editor, Module& module) {
    model->lastLine()->appendConstruct(new MarkerLink(line, editor, module));
    Text* t = model->lastText();
    t->tagBack(SEM_DEFAULT);
    t->append(" ");
}

bool Label::empty() const noexcept {
    return model->empty();
}

void Label::populateContextMenu(QMenu& menu) {
    QPoint point = mapFromGlobal(QCursor::pos());
    View::populateContextMenu(menu, xModel(point.x()), yModel(point.y()));
}

void Label::mousePressEvent(QMouseEvent* e) {
    if(e->button() == Qt::RightButton) QWidget::mousePressEvent(e);
    else View::mousePressEvent(e);
}

void Label::paintEvent(QPaintEvent* event){
    v_scroll->setVisible(false);
    h_scroll->setVisible(false);

    auto bg = getColour(COLOUR_BACKGROUND);
    setColour(COLOUR_BACKGROUND, palette().color(QPalette::ToolTipBase));
    View::paintEvent(event);
    setColour(COLOUR_BACKGROUND, bg);
    QFrame::paintEvent(event);
}

void Label::wheelEvent(QWheelEvent* event) {
    QWidget::wheelEvent(event);  // do not use parent View method
}

}

}
