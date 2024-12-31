#include "typeset_tooltip.h"

#include "typeset_label.h"
#include <QTimer>

#ifndef NDEBUG
#include <QDebug>
#endif

namespace Forscape {

namespace Typeset {

Tooltip* Tooltip::singleton = nullptr;

Tooltip::Tooltip() {
    assert(singleton == nullptr);
    singleton = this;

    tooltip = new Label();

    tooltip->setWindowFlags(Qt::ToolTip);
    //tooltip->setAttribute(Qt::WA_TransparentForMouseEvents);

    tooltip->zoom = 0.85;

    timer = new QTimer();
    connect(timer, SIGNAL(timeout()), this, SLOT(checkForExit()));
}

void Tooltip::singletonShowText(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect,
        const std::string& comment) {
    if(w == cached_widget && active_rect.contains(w->mapToGlobal(pos))) return;

    tooltip->clear();
    tooltip->appendSerial(text);

    if(!comment.empty()){
        // DO THIS: keyboard Ctrl+C does not work with tooltip
        // DO THIS: this really needs to poll for closing, or similar
        tooltip->insertSerial("\n\n");
        tooltip->appendSerial(comment, SEM_COMMENT);
    }

    tooltip->updateModel();
    tooltip->fitToContents();

    active_rect = QRect(w->mapToGlobal(rect.topLeft()), rect.size());
    cached_widget = w;

    const QPoint global_position = (w == nullptr) ? pos : w->mapToGlobal(pos);
    tooltip->move(global_position);
    tooltip->show();

    timer->start(1);
}

void Tooltip::init() {
    assert(singleton == nullptr);
    singleton = new Tooltip();
}

void Tooltip::hideText() {
    singleton->tooltip->hide();
    singleton->active_rect = QRect();
    if(singleton->cached_widget) singleton->cached_widget->setFocus();
    singleton->cached_widget = nullptr;
    singleton->timer->stop();
}

void Tooltip::showText(
    const QPoint& pos,
    const std::string& text,
    QWidget* w,
    const QRect& rect,
    const std::string& comment) {
    singleton->singletonShowText(pos, text, w, rect, comment);
}

void Tooltip::checkForExit() {
    QPoint global_cursor_pos = QCursor::pos();
    const bool active = active_rect.contains(global_cursor_pos) ||
        QRect(tooltip->mapToGlobal(QPoint(0, 0)), tooltip->size()).contains(global_cursor_pos);
    if(!active) hideText();
}

}

}
