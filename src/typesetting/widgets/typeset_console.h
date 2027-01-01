#ifndef TYPESET_CONSOLE_H
#define TYPESET_CONSOLE_H

#include "forscape_error.h"
#include "typeset_view.h"

namespace Forscape {

struct CallFrame;

namespace Typeset {

class Console : public View {
    Q_OBJECT
    //EVENTUALLY: define hierarchy
public:
    Console();
    void appendSerial(const std::string& src);
    void reportRuntimeError(
        const Project& project,
        Editor& editor,
        Model& entry_point,
        const std::vector<CallFrame>& stack_trace,
        const Error& error);

signals:
    void stopRequested();

protected:
    void keyPressEvent(QKeyEvent* e) Q_DECL_OVERRIDE final;
    void paintEvent(QPaintEvent* event) Q_DECL_OVERRIDE final;
};

}

}

#endif  // TYPESET_CONSOLE_H
