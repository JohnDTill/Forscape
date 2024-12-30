#include "typeset_label.h"

#include "typeset_model.h"
#include "typeset_text.h"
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

    zoomOut();
    zoomOut();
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
    t->tags.push_back(SemanticTag(index, type));
    model->lastText()->tagBack(SEM_DEFAULT);
}

void Label::fitToContents() noexcept {
    //EVENTUALLY: this spams logs, and you need to fix the class hierarchy so that the label
    // doesn't have scrollbars
    #ifndef TEST_QT
    QWidget::resize(
        xScreen(model->getWidth()) + MARGIN_RIGHT,
        yScreen(model->getHeight()) + MARGIN_BOT
    );
    #endif

    v_scroll->setVisible(false);
    h_scroll->setVisible(false);
}

bool Label::empty() const noexcept {
    return model->empty();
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

}

}
