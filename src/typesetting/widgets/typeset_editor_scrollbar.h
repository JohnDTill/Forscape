#ifndef TYPESET_EDITOR_SCROLLBAR_H
#define TYPESET_EDITOR_SCROLLBAR_H

#include "typeset_editor.h"
#include <QScrollBar>

namespace Forscape {

class ModuleError;

namespace Typeset {

class Editor::VerticalScrollBar : public QScrollBar {
private:
    const Editor& editor;

    bool vScrollActive() const noexcept;
    int errorRegionPixelHeight() const noexcept;
    int errorRegionPixelWidth() const noexcept;
    void paintErrorsProportional(QPainter& painter) const;
    template<typename T>
    void paintAbsolute(
        QPainter& painter,
        const std::vector<T>& errors,
        const ModuleError* module_error,
        const double w) const;
    void paintErrorsAbsolute(QPainter& painter) const;

public:
    VerticalScrollBar(Qt::Orientation orientation, QWidget* parent, const Editor& editor) noexcept;

protected:
    virtual void paintEvent(QPaintEvent* event) override;
};

}

}

#endif  // TYPESET_EDITOR_SCROLLBAR_H
