#include "typeset_tooltip.h"

#include "typeset_editor.h"
#include "typeset_label.h"
#include <QApplication>
#include <QKeyEvent>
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
    tooltip->setDisabled(true);
    tooltip->setFocusPolicy(Qt::NoFocus);
    tooltip->setAttribute(Qt::WA_TransparentForMouseEvents);

    timer = new QTimer();
    connect(timer, SIGNAL(timeout()), this, SLOT(checkForExit()));
}

void Tooltip::singletonHideText() {
    timer->stop();

    releaseKeyboard();
    releaseMouse();

    if(cached_widget && cached_widget->objectName() == "Editor"){
        dynamic_cast<Editor*>(cached_widget)->hovered_words.clear();
        cached_widget->update();
    }

    tooltip->hide();
    active_rect = QRect();
    cached_widget = nullptr;
    focused_widget = nullptr;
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
        tooltip->insertSerial("\n\n");
        tooltip->appendSerial(comment, SEM_COMMENT);
    }

    tooltip->setFontSize(8.5);
    tooltip->updateModel();
    tooltip->fitToContents();

    active_rect = QRect(w->mapToGlobal(rect.topLeft()), rect.size());
    cached_widget = w;
    focused_widget = QApplication::focusWidget();

    const QPoint global_position = (w == nullptr) ? pos : w->mapToGlobal(pos);
    tooltip->move(global_position);
    tooltip->show();

    timer->start(1);

    grabKeyboard();
    grabMouse();
}

void Tooltip::singletonShowError(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect,
        SemanticType sem_type) {
    if(w == cached_widget && active_rect.contains(w->mapToGlobal(pos))) return;

    tooltip->clear();
    tooltip->appendSerial((sem_type == SEM_WARNING ? "Warning: " : "Error: ") + text, sem_type);

    tooltip->setFontSize(10.0);
    tooltip->updateModel();
    tooltip->fitToContents();

    active_rect = QRect(w->mapToGlobal(rect.topLeft()), rect.size());
    cached_widget = w;
    focused_widget = QApplication::focusWidget();

    const QPoint global_position = (w == nullptr) ? pos : w->mapToGlobal(pos);
    tooltip->move(global_position);
    tooltip->show();

    timer->start(1);

    grabKeyboard();
    grabMouse();
}

void Tooltip::init() {
    assert(singleton == nullptr);
    singleton = new Tooltip();
}

void Tooltip::hideText() {
    singleton->singletonHideText();
}

void Tooltip::showText(
    const QPoint& pos,
    const std::string& text,
    QWidget* w,
    const QRect& rect,
    const std::string& comment) {
    singleton->singletonShowText(pos, text, w, rect, comment);
}

void Tooltip::showError(
        const QPoint& pos,
        const std::string& text,
        QWidget* w,
        const QRect& rect,
        SemanticType sem_type) {
    singleton->singletonShowError(pos, text, w, rect, sem_type);
}

void Tooltip::keyPressEvent(QKeyEvent* event) {
    singletonHideText();
    QApplication::sendEvent(QApplication::focusObject(), event);
}

void Tooltip::mousePressEvent(QMouseEvent* event) {
    singletonHideText();
    QWidget* clicked = QApplication::widgetAt(event->pos());
    if(clicked == nullptr) return;
    const QPoint global_pos = event->pos();
    const QPoint local_pos = clicked->mapFromGlobal(global_pos);

    event = new QMouseEvent(
        event->type(),
        local_pos,
        event->scenePosition(),
        global_pos,
        event->button(),
        event->buttons(),
        event->modifiers(),
        event->pointingDevice());

    QApplication::sendEvent(clicked, event);
    delete event;
}

void Tooltip::checkForExit() {
    const bool has_focus = QApplication::focusWidget() == focused_widget;

    QPoint global_cursor_pos = QCursor::pos();
    const bool active = (active_rect.contains(global_cursor_pos) ||
        QRect(tooltip->mapToGlobal(QPoint(0, 0)), tooltip->size()).contains(global_cursor_pos))
            && has_focus;
    if(!active) hideText();
}

}

}
