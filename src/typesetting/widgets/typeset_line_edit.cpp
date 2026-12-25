#include "typeset_line_edit.h"

#include "typeset_model.h"
#include <QScrollBar>

namespace Forscape {

namespace Typeset {

LineEdit::LineEdit() : View() {
    allow_new_line = false;
    setLineNumbersVisible(false);
    v_scroll->hide();
    h_scroll->hide();
    v_scroll->setDisabled(true);
    h_scroll->setDisabled(true);
    model->is_output = true;

    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);

    zoom = 1;

    connect(this, SIGNAL(textChanged()), this, SLOT(fitToContentsVertically()));
    v_scroll->setVisible(false);
    h_scroll->setVisible(false);

    //EVENTUALLY: redesign the theme to avoid this dumb hack
    std::array<QColor, NUM_COLOUR_ROLES> backup = getColours();
    setPreset(PRESET_DEFAULT);

    QPalette pal = QPalette();
    pal.setColor(QPalette::Window, getColour(COLOUR_BACKGROUND));
    setPalette(pal);
    setColours(backup);
}

void LineEdit::paintEvent(QPaintEvent* event){
    //EVENTUALLY: redesign the theme to avoid this dumb hack
    std::array<QColor, NUM_COLOUR_ROLES> backup = getColours();
    setPreset(PRESET_DEFAULT);

    QPalette pal = QPalette();
    pal.setColor(QPalette::Window, getColour(COLOUR_BACKGROUND));
    setPalette(pal);

    v_scroll->setVisible(false);
    h_scroll->setVisible(false);

    QFrame::paintEvent(event);
    View::paintEvent(event);

    setColours(backup);
}

void LineEdit::wheelEvent(QWheelEvent* e){
    QWidget::wheelEvent(e);
}

void LineEdit::fitToContentsVertically() noexcept {
    QWidget::setFixedHeight(yScreen(model->getHeight()) + MARGIN_BOT);
    v_scroll->setVisible(false);
    h_scroll->setVisible(false);
    v_scroll->setValue(0);
}

}

}
