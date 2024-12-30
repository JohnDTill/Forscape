#include "typeset_console.h"

namespace Forscape {

namespace Typeset {

Console::Console() : View() {
    setLineNumbersVisible(false);
    setReadOnly(true);

    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
}

void Console::appendSerial(const std::string &src){
    controller.moveToEndOfDocument();
    controller.insertSerial(src);
}

void Console::paintEvent(QPaintEvent* event){
    View::paintEvent(event);
    QFrame::paintEvent(event);
}

}

}
