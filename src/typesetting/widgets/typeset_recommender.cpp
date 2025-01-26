#include "typeset_recommender.h"

#include "forscape_code_model.h"
#include <forscape_unicode.h>
#include "typeset_keywords.h"
#include "typeset_line.h"
#include "typeset_model.h"

#include <QApplication>
#include <QScrollBar>
#include <QWheelEvent>

#include <rapidfuzz/fuzz.hpp>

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

void Recommender::recommend(View* requester, CodeModel* code_model, bool allow_no_hint) {
    singleton->recommendSingleton(requester, code_model, allow_no_hint);
}

void Recommender::show(View* requester, CodeModel* requester_code_model) {
    if(isVisible()) return;

    const Controller& view_controller = requester->getController();
    const QPoint point(
        requester->xScreen(view_controller.xActive()),
        requester->yScreen(view_controller.active.y() + view_controller.active.text->height()) + 4
    );
    const QPoint global_pos = requester->mapToGlobal(point);
    move(global_pos);

    owning_view = requester;
    code_model = requester_code_model;
    grabKeyboard();
    QApplication::instance()->installEventFilter(this);

    QWidget::show();
}

void Recommender::hide() {
    if(isHidden()) return;

    releaseKeyboard();
    QApplication::instance()->removeEventFilter(this);
    QWidget::hide();
}

void Recommender::recommendSingleton(View* requester, CodeModel* code_model, bool allow_no_hint) {
    // Update the search phrase
    search_phrase_sel = getSearchPhrase(requester->controller.active);

    // Update the search type and search pool
    const Marker left = search_phrase_sel.left;
    candidate_pool.clear();
    if(left.notAtTextStart() && left.charLeft() == '\\'){
        autocomplete_category = AutocompleteTypeset;
        for(const auto& entry : Keywords::map) candidate_pool.push_back(entry.first);
    }else if(code_model){
        autocomplete_category = code_model->getAutocompletePool(
            candidate_pool, left, search_phrase_sel, allow_no_hint);
    }

    if(candidate_pool.empty()){
        hide();
        return;
    }
    std::sort(candidate_pool.begin(), candidate_pool.end());
    candidate_pool.erase( std::unique( candidate_pool.begin(), candidate_pool.end() ), candidate_pool.end() );

    // Find suggestions from the search pool which match the search phrase
    std::string phrase = search_phrase_sel.str();
    lowercase(phrase);
    std::vector<std::string> suggestions;
    std::string candidate;
    for(const std::string& candidate_from_pool : candidate_pool){
        // Exact search from start of text, case insensitive
        if(candidate_from_pool.size() < phrase.size()) continue;
        candidate = candidate_from_pool;
        lowercase(candidate);
        if(std::string_view(candidate.data(), phrase.size()) == phrase)
            suggestions.push_back(candidate_from_pool);
    }

    // If there are no perfect matches, switch to fuzzy search
    if(suggestions.empty() && phrase.size() > 1){
        phrase = search_phrase_sel.str();
        typedef std::pair<double, std::string> ScoredStr;
        std::vector<ScoredStr> fuzzy_matches;
        for(const std::string& candidate : candidate_pool){
            if(candidate.size() <= 1) continue;

            // Try to discourage short candidate matching long phrases
            const double scaling = std::min(1.0, 0.5 + 0.5 * candidate.size() / static_cast<double>(phrase.size()));

            const double score = scaling * rapidfuzz::fuzz::partial_ratio(candidate, phrase);
            if(score > 75) fuzzy_matches.push_back({score, candidate});
        }
        std::sort(fuzzy_matches.begin(), fuzzy_matches.end(), [](const ScoredStr& lhs, const ScoredStr& rhs ){
            return lhs.first > rhs.first;
        });
        for(const ScoredStr& fuzzy_match : fuzzy_matches)
            suggestions.push_back(fuzzy_match.second);
    }

    // If there are still no suggestions, give up!
    if(suggestions.empty()){
        hide();
        return;
    }

    // Update the widget contents from the suggestions
    std::string str;
    str += suggestions.front();
    for(size_t i = 1; i < suggestions.size(); i++) str += '\n' + suggestions[i];
    setFromSerial(str, true);
    getController().moveToStartOfDocument();
    getController().selectEndOfLine();

    // Update state
    was_requested = true;
    updateModel();
    show(requester, code_model);
    ensureCursorVisible();
    sizeToFit();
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
    std::string str = controller.selectedText();
    if(autocomplete_category == AutocompleteTypeset){
        str = Keywords::lookup(str);
        search_phrase_sel.left.index--;
    }

    bool recommend_again = false;
    if(str == "from" || str == "import"){
        str += ' ';
        recommend_again = true;
    }else if(autocomplete_category == AutocompleteFile || autocomplete_category == AutocompleteFrom){
        static constexpr size_t pi_ext_size = std::string_view(".π").size();
        if(str.back() == '/')
            recommend_again = true;  // Keep suggesting in the directory
        else if(str.size() >= pi_ext_size && str.substr(str.size()-pi_ext_size) == ".π")
            str.resize(str.size() - pi_ext_size);  // Remove the file extension

        if(autocomplete_category == AutocompleteFrom &&
           (owning_view->controller.active.atTextEnd() || owning_view->controller.active.charRight() != ' ')){
            str += ' ';
        }
    }else if(autocomplete_category == AutocompleteFromImport){
        if(search_phrase_sel.left.charLeft() != ' ') str.insert(str.begin(), ' ');
    }

    owning_view->controller = search_phrase_sel;
    owning_view->insertSerial(str);
    owning_view->updateXSetpoint();
    owning_view->fullUpdate();

    hide();

    if(recommend_again){
        QApplication::processEvents();
        recommendSingleton(owning_view, code_model);
    }
}

void Recommender::sizeToFit() {
    static constexpr double MAX_HEIGHT = 300;

    QWidget::setFixedWidth(MARGIN_LEFT + zoom*model->getWidth() + MARGIN_RIGHT + v_scroll->width());
    double proposed_height = MARGIN_TOP + zoom*model->getHeight() + MARGIN_BOT;
    QWidget::setFixedHeight(std::min(MAX_HEIGHT, proposed_height));
    v_scroll->setFixedHeight(height());

    int display_width = width() - v_scroll->width();
    v_scroll->move(display_width, 0);
    h_scroll->setValue(0);
}

Selection Recommender::getSearchPhrase(const Marker marker) noexcept {
    Marker left = marker;
    // Search left for a typeset keyword slash '\'
    while(left.notAtTextStart()){
        const char ch = left.charLeft();
        if(ch == '\\'){
            Marker right = marker;
            while(right.notAtTextEnd()){
                const char ch = right.charRight();
                if(ch == '\\' || ch == ' ') break;
                right.index++;
            }
            return Selection(left, right);
        }
        else if(ch == ' ') break;
        else left.index--;
    }

    left = marker;
    if(left.notAtTextStart()){
        // Since non-ascii characters are individual tokens, return immediately
        if(!isAscii(left.charLeft())){
            left.decrementGrapheme();
            return Selection(left, marker);
        }

        // Go left so long as the characters are alpha-numeric
        do {
            if(isAlphaNumeric(left.charLeft())) left.index--;
            else break;
        } while(left.notAtTextStart());

        // Now advance past any leading numbers, which cannot be in an identifier
        while(left.index < marker.index)
            if(isNumeric(left.charRight())) left.index++;
            else break;
    }

    Marker right = marker;
    while(right.notAtTextEnd())
        if(isAlphaNumeric(right.charRight())) right.index++;
        else break;

    return Selection(left, right);
}

void Recommender::lowercase(std::string& str) noexcept {
    for(size_t i = str.size(); i-->0;)
        str[i] += ('a' - 'A') * (str[i] >= 'A' && str[i] <= 'Z');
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
            owning_view->keyPressEvent(e);
            hide();
            return;

        default:
            was_requested = false;
    }

    // Pass the key event to the owning view
    const Typeset::Marker active = owning_view->controller.active;
    owning_view->keyPressEvent(e);

    // If this resulted in the recommender being hidden, do nothing further
    if(isHidden()) return;

    // Check if the text cursor moved outside of the search phrase,
    // otherwise update the recommendation if appropriate
    const Text* text = owning_view->controller.active.text;
    const size_t index = owning_view->controller.active.index;
    if((!was_requested && active != owning_view->controller.active)
       || index < search_phrase_sel.left.index || index > search_phrase_sel.right.index
       || text != active.text) hide();
    else if(repeat_recommend) recommendSingleton(owning_view, code_model);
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
                hide();
                break;
            }
        }

        // Intercept mouse wheel events to scroll recommendations
        case QEvent::Type::Wheel:
            return event(e);

        // Hide if the associated widget loses focus
        case QEvent::Type::FocusAboutToChange:
            hide();
            break;

        // Hide if application windows are altered
        case QEvent::Type::WindowStateChange:
            // Don't count this popup window showing up
            if(static_cast<QWindowStateChangeEvent*>(e)->oldState() != Qt::WindowNoState) hide();
            break;

        default: break;
    }

    return View::eventFilter(object, e);
}

}

}
