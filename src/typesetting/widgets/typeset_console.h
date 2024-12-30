#ifndef TYPESET_CONSOLE_H
#define TYPESET_CONSOLE_H

#include "typeset_view.h"

namespace Forscape {

namespace Typeset {

class Console : public View {
    //EVENTUALLY: define hierarchy
public:
    Console();
    void appendSerial(const std::string& src);

protected:
    void paintEvent(QPaintEvent* event) Q_DECL_OVERRIDE final;
};

}

}

#endif  // TYPESET_CONSOLE_H
