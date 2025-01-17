#include "typeset_recommender.h"

#include "typeset_keywords.h"
#include "typeset_line.h"
#include "typeset_model.h"

#include <QApplication>
#include <QScrollBar>
#include <QWheelEvent>

namespace Forscape {

namespace Typeset {

Recommender* Recommender::singleton = nullptr;

Recommender::Recommender() : View() {
    setLineNumbersVisible(false);
    setReadOnly(true);
    h_scroll->hide();
    h_scroll->setDisabled(true);
    model->is_output = true;

    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    setWindowFlags(Qt::ToolTip);
    setFocusPolicy(Qt::FocusPolicy::NoFocus);
}

void Recommender::init() {
    assert(singleton == nullptr);
    singleton = new Recommender();
}

void Recommender::show(View* requester, QPoint global_pos) {
    singleton->showSingleton(requester, global_pos);
}

void Recommender::recommendTypeset(View* requester, const Selection& phrase, QPoint global_pos) {
    singleton->recommendTypesetSingleton(requester, phrase, global_pos);
}

void Recommender::showSingleton(View* requester, QPoint global_pos) {    
    requester_on_show = requester;
    global_pos.setY(global_pos.y() + 4);
    move(global_pos);
    // DO THIS: stay away from grabbing - it's not a good scheme
    grabKeyboard();
    QApplication::instance()->installEventFilter(this);
    QWidget::show();
    ensureCursorVisible();
    fullUpdate();
}

void Recommender::recommendTypesetSingleton(View* requester, const Selection& sel, QPoint global_pos) {
    // DO THIS: I think you should be able to press the delete key and still get recommendations.
    //          It's already dumb for the typeset recommendation to be tied to keystroke(); you
    //          probably need to extract that return as a separate function.
    //
    //          To the extent that it's possible, that logic should live in the recommender.
    //          Can you do it all with Recommender::onKeystroke(), Recommender::onDelete(), etc?

    // A few false starts here, and what have we learned?
    // - QListWidget will not work well for scrolling through Typeset::Labels
    // - Implementing the recommendation here is not ideal, since the requester may or may not be
    //   an editor, which drastically changes the functionality.
    // - Finding the recommendation phrase is not straightforward. For typeset keywords, it is heavily
    //   depending on the text, paying no heed to the code. For variables, it is extremely context
    //   sensitive, e.g. you don't want to repeat tokenising an implicit mult! And in that case,
    //   knowing what you just typed is crucially for the recommendation; the static picture of the
    //   text cursor in a string is not enough.
    // - You can assume the newly typed part is always from the left.

    // DO THIS
    // Use a fuzzy search?

    was_requested = true;
    window = sel;
    const std::string_view phrase = sel.strView().substr(1);

    std::vector<std::string> suggestions;
    for(const auto& entry : Keywords::map){
        const std::string& candidate = entry.first;
        if(candidate.size() >= phrase.size() && std::string_view(candidate.data(), phrase.size()) == phrase)
            suggestions.push_back(candidate);
    }

    clear();
    std::sort(suggestions.begin(), suggestions.end());

    std::string str;
    if(suggestions.empty()){
        releaseFocus();
        return;
    }

    if(!suggestions.empty()) str += suggestions.front();
    for(size_t i = 1; i < suggestions.size(); i++) str += '\n' + suggestions[i];
    setFromSerial(str, true);
    getController().moveToStartOfDocument();
    getController().selectEndOfLine();

    updateModel();
    sizeToFit();

    recommend_typeset_phrase_size = phrase.size() + 1;

    if(!isVisible()) showSingleton(requester, global_pos);

    ensureCursorVisible();
    fullUpdate();
}

void Recommender::clear() noexcept {
    model->clear();
    controller.setBothToFrontOf(model->firstText());
}

void Recommender::moveDown() noexcept {
    if(controller.atEnd()) controller.moveToStartOfDocument();
    else controller.moveToNextLine(0);

    controller.selectEndOfLine();
    ensureCursorVisible();
    update();
}

void Recommender::moveUp() noexcept {
    if(controller.getAnchor().getLine()->id > 0) controller.moveToPrevLine(0);
    else controller.moveToEndOfDocument();

    controller.moveToStartOfLine();
    controller.selectEndOfLine();
    ensureCursorVisible();
    update();
}

void Recommender::take() noexcept {
    if(recommend_typeset_phrase_size){
        const std::string str = controller.selectedText();
        auto lookup = Keywords::lookup(str);
        requester_on_show->controller = window;
        // requester_on_show->getController().anchor.index -= recommend_typeset_phrase_size;
        requester_on_show->insertSerial(lookup);
        requester_on_show->updateXSetpoint();
        requester_on_show->fullUpdate();
    }else{
        // DO THIS
        // requester_on_show->takeRecommendation(controller.selectedText());
    }

    releaseFocus();
}

void Recommender::releaseFocus() {
    releaseKeyboard();
    QApplication::instance()->removeEventFilter(this);
    hide();
}

void Recommender::sizeToFit() {
    static constexpr double MAX_HEIGHT = 100;

    QWidget::setFixedWidth(MARGIN_LEFT + zoom*model->getWidth() + MARGIN_RIGHT + v_scroll->width());
    double proposed_height = MARGIN_TOP + zoom*model->getHeight() + MARGIN_BOT;
    QWidget::setFixedHeight(std::min(MAX_HEIGHT, proposed_height));
    v_scroll->setFixedHeight(height());

    int display_width = width() - v_scroll->width();
    v_scroll->move(display_width, 0);
}

void Forscape::Typeset::Recommender::keyPressEvent(QKeyEvent* e) {
    bool repeat_recommend = false;
    switch (e->key()) {
        case Qt::Key::Key_Down:
            moveDown();
            return;

        case Qt::Key::Key_Up:
            moveUp();
            return;

        case Qt::Key::Key_Return:
            take();
            return;

        case Qt::Key::Key_Left:
        case Qt::Key::Key_Right:
            break;

        case Qt::Key::Key_Backspace:
        case Qt::Key::Key_Delete:
            repeat_recommend = true;
            break;

        case Qt::Key::Key_Space:
        case Qt::Key::Key_Escape:
            releaseFocus();
            break;

        default:
            was_requested = false;
    }

    const Typeset::Marker active = requester_on_show->controller.active;
    requester_on_show->keyPressEvent(e);
    const Text* text = requester_on_show->controller.active.text;
    const size_t index = requester_on_show->controller.active.index;
    if((!was_requested && active != requester_on_show->controller.active)
       || index <= window.left.index || index > window.right.index
       || text != active.text) releaseFocus();
    else if(repeat_recommend){
        // DO THIS: you need to update the list
    }
}

void Recommender::mouseDoubleClickEvent(QMouseEvent*) {
    // Double clicking this widget substitutes the clicked row
    take();
}

void Recommender::wheelEvent(QWheelEvent* e){
    if(e->angleDelta().y() > 0) moveUp();
    else if(e->angleDelta().y() < 0) moveDown();
}

void Recommender::paintEvent(QPaintEvent* event){
    QFrame::paintEvent(event);
    View::paintEvent(event);
}

bool Recommender::eventFilter(QObject* object, QEvent* e) {
    switch(e->type()){
        case QEvent::Type::MouseButtonPress:{
            const QMouseEvent* mouse_event = static_cast<QMouseEvent*>(e);
            const QWidget* clicked = QApplication::widgetAt(mouse_event->globalPosition().toPoint());
            if(mouse_event->button() == Qt::MiddleButton){
                // Middle mouse button takes recommendations
                take();
                return true;
            }else if(this == clicked){
                // Clicking this widget highlights the clicked row
                const double click_y = yModel(mouse_event->pos().y());
                const Line* l = model->nearestLine(click_y);
                controller.setBothToFrontOf(l->front());
                controller.selectEndOfLine();
                ensureCursorVisible();
                update();
                return true;
            }else if(v_scroll == clicked){
                // Allow the vertical scroll bar to be clicked
                break;
            }else{
                // If something else is clicked, hide the recommender
                releaseFocus();
                break;
            }
        }

        // Intercept mouse wheel events to scroll recommendations
        case QEvent::Type::Wheel:
            return event(e);

        // Hide if the associated widget loses focus
        case QEvent::Type::FocusAboutToChange:
        case QEvent::Type::WindowStateChange:
            releaseFocus();
            break;

        default: break;
    }

    return View::eventFilter(object, e);
}

}

}
