#ifndef TYPESET_TOOLTIP_H
#define TYPESET_TOOLTIP_H

#include <QWidget>

namespace Forscape {

namespace Typeset {

class Label;

class Tooltip {
private:
    static Tooltip* singleton;
    Tooltip();

    Label* tooltip;
    QWidget* cached_widget = nullptr;
    QRect active_rect;

    void singletonShowText(
        const QPoint& pos,
        const std::string& text,
        QWidget* w = nullptr,
        const QRect& rect = {},
        const std::string& comment = "");

public:
    static void init();
    static void hideText();
    static void showText(
        const QPoint& pos,
        const std::string& text,
        QWidget* w = nullptr,
        const QRect& rect = {},
        const std::string& comment = "");
};

}

}

#endif  // TYPESET_TOOLTIP_H
