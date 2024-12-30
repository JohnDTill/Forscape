#include "typeset_tooltip.h"

#include "typeset_label.h"
#include <QVBoxLayout>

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
}

void Tooltip::singletonShowText(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect,
        const std::string& comment) {
    if(w == cached_widget && active_rect.contains(w->mapToGlobal(pos))) return;

    qDebug() << active_rect;
    qDebug() << w->mapToGlobal(pos);
    qDebug() << active_rect.contains(w->mapToGlobal(pos));

    tooltip->clear();
    tooltip->appendSerial(text);

    if(!comment.empty()){
        // DO THIS: appendLine command or similar
        // DO THIS: semantic formatting to work across lines
        // DO THIS: line IDs are not set correctly!
        // DO THIS: keyboard Ctrl+C does not work with tooltip
        // DO THIS: selecting right causes movement, when it was already sized
        // DO THIS: this really needs to poll for closing, or similar
        tooltip->insertSerial("\n");
        tooltip->insertSerial("\n");
        tooltip->appendSerial(comment, SEM_COMMENT);
    }

    tooltip->updateModel();
    tooltip->fitToContents();

    active_rect = QRect(w->mapToGlobal(rect.topLeft()), rect.size());
    cached_widget = w;

    const QPoint global_position = (w == nullptr) ? pos : w->mapToGlobal(pos);
    tooltip->move(global_position);
    tooltip->show();
}

void Tooltip::init() {
    assert(singleton == nullptr);
    singleton = new Tooltip();
}

void Tooltip::hideText() {
    singleton->tooltip->hide();
    singleton->active_rect = QRect();
    singleton->cached_widget = nullptr;
}

void Tooltip::showText(
    const QPoint& pos,
    const std::string& text,
    QWidget* w,
    const QRect& rect,
    const std::string& comment) {
    singleton->singletonShowText(pos, text, w, rect, comment);
}

}

}
