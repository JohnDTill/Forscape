#ifndef TYPESET_TOOLTIP_H
#define TYPESET_TOOLTIP_H

#include "semantic_tags.h"
#include <QWidget>

class QTimer;

namespace Forscape {

namespace Typeset {

class Label;

class Tooltip : private QWidget {
    Q_OBJECT

private:
    static Tooltip* singleton;
    Tooltip();

    Label* tooltip;
    QWidget* cached_widget = nullptr;
    QWidget* focused_widget = nullptr;
    QRect active_rect;
    QTimer* timer;

    void singletonHideText();

    void singletonShowText(
        const QPoint& pos,
        const std::string& text,
        QWidget* w = nullptr,
        const QRect& rect = {},
        const std::string& comment = "");

    void singletonShowError(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect,
        SemanticType sem_type);

public:
    static void init();
    static void hideText();
    static void showText(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect = {},
        const std::string& comment = "");
    static void showError(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect,
        SemanticType sem_type = SEM_ERROR);

protected:
    virtual void keyPressEvent(QKeyEvent* event) override;
    virtual void mousePressEvent(QMouseEvent* event) override;

private slots:
    void checkForExit();
};

}

}

#endif  // TYPESET_TOOLTIP_H
