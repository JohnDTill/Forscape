#ifndef TYPESET_LABEL_H
#define TYPESET_LABEL_H

#include "typeset_view.h"

namespace Forscape {

namespace Typeset {

class Label : public View {
public:
    Label();
    void clear() noexcept;
    void appendSerial(const std::string& src);
    void appendSerial(const std::string& src, SemanticType type);
    void appendLink(Line& line, Editor& editor, Module& module);
    bool empty() const noexcept;
    void populateContextMenu(QMenu& menu);

private:
    virtual void mousePressEvent(QMouseEvent* e) override;
    void paintEvent(QPaintEvent* event) Q_DECL_OVERRIDE final;
    virtual void wheelEvent(QWheelEvent*) override;
};

}

}

#endif  // TYPESET_LABEL_H
