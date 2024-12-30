#ifndef TYPESET_LINE_EDIT_H
#define TYPESET_LINE_EDIT_H

#include "typeset_view.h"

namespace Forscape {

namespace Typeset {

class LineEdit : public View {
    Q_OBJECT

    //EVENTUALLY: define hierarchy
public:
    LineEdit();

protected:
    void paintEvent(QPaintEvent* event) Q_DECL_OVERRIDE final;
    virtual void wheelEvent(QWheelEvent* e) override final;

private slots:
    void fitToContentsVertically() noexcept;
};

}

}

#endif  // TYPESET_LINE_EDIT_H
