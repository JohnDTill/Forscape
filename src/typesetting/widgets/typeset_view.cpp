#include <typeset_view.h>

#include "forscape_serial.h"
#include "forscape_unicode.h"
#include "qt_compatability.h"
#include <typeset_command_pair.h>
#include <typeset_construct.h>
#include <typeset_integral_preference.h>
#include <typeset_keywords.h>
#include <typeset_line.h>
#include <typeset_markerlink.h>
#include <typeset_model.h>
#include <typeset_recommender.h>
#include <typeset_themes.h>

#include <chrono>

#include <QApplication>
#include <QClipboard>
#include <QDrag>
#include <QGuiApplication>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPaintEvent>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#define globalPosition globalPos
#endif

static std::chrono::time_point throttle_time =
        std::chrono::steady_clock::time_point{std::chrono::milliseconds{0}};

static constexpr auto THROTTLE_WINDOW = std::chrono::milliseconds(200);

#define THROTTLE(stmt) \
    auto time = std::chrono::steady_clock::now(); \
    if(time - throttle_time > THROTTLE_WINDOW){ \
        throttle_time = time; \
        stmt \
    }

namespace Forscape {

namespace Typeset {

enum MouseHoldState{
    Hover,
    SingleClick,
    DoubleClick,
    TripleClick,
    ClickedOnSelection,
};
static MouseHoldState mouse_hold_state = Hover;

static constexpr auto TRIPLE_CLICK_WINDOW = std::chrono::milliseconds(200);

static std::chrono::time_point double_click_time =
        std::chrono::steady_clock::time_point{std::chrono::milliseconds{0}};

static bool recentlyDoubleClicked() noexcept {
    return std::chrono::steady_clock::now() - double_click_time < TRIPLE_CLICK_WINDOW;
}

static void invalidateDoubleClickTime() noexcept {
    double_click_time = std::chrono::steady_clock::time_point{std::chrono::milliseconds{0}};
}

static void updateDoubleClickTime() noexcept {
    double_click_time = std::chrono::steady_clock::now();
}

std::list<View*> View::all_views;

View::View(QAction* show_line_number_action) noexcept
    : model(Model::fromSerial("")),
      controller(model),
      show_line_number_action(show_line_number_action) {
    setFocusPolicy(Qt::ClickFocus);
    cursor_blink_timer = new QTimer(this);
    connect(cursor_blink_timer, &QTimer::timeout, this, QOverload<>::of(&View::onBlink));
    if(allow_write) cursor_blink_timer->start(CURSOR_BLINK_INTERVAL);
    else show_cursor = false;
    setMouseTracking(true);

    v_scroll = new QScrollBar(Qt::Vertical, this);
    h_scroll = new QScrollBar(Qt::Horizontal, this);
    connect(v_scroll, SIGNAL(valueChanged(int)), this, SLOT(update()));
    connect(h_scroll, SIGNAL(valueChanged(int)), this, SLOT(update()));

    v_scroll->setCursor(Qt::ArrowCursor);
    h_scroll->setCursor(Qt::ArrowCursor);

    updateBackgroundColour();
    setAutoFillBackground(true);
    all_views.push_back(this);

    setAcceptDrops(true);
}

View::~View() noexcept {
    all_views.remove(this);
}

void View::setFromSerial(const std::string& src, bool is_output){
    model = Model::fromSerial(src, is_output);
    controller = Controller(model);
    h_scroll->setValue(h_scroll->minimum());
    updateXSetpoint();
    fullUpdate();
}

std::string View::toSerial() const alloc_except {
    return model->toSerial();
}

void View::fullUpdate(bool text_changed) {
    if(text_changed){
        emit textChanged();
        qApp->processEvents();
    }

    updateWithoutSignal();
}

void View::updateWithoutSignal() {
    updateModel();
    handleResize();
    ensureCursorVisible();
    if(hasFocus()) restartCursorBlink();
    update();

    v_scroll->update();
    qApp->processEvents();
}

Model* View::getModel() const noexcept {
    return model;
}

void View::setModel(Model* m) noexcept {
    changeModelStub();
    model = m;
    controller = Controller(model);
    updateXSetpoint();
    update();
    v_scroll->update();
    handleResize();
}

void View::setLineNumbersVisible(bool show) noexcept {
    if(show_line_nums == show) return;
    show_line_nums = show;
    update();
}

Controller& View::getController() noexcept {
    return controller;
}

void View::setReadOnly(bool read_only) noexcept {
    if(allow_write == !read_only) return;
    allow_write = !read_only;

    if(read_only) stopCursorBlink();
    else restartCursorBlink();
}

void View::replaceAll(const std::vector<Selection>& targets, const std::string& name) alloc_except {
    model->rename(targets, name, controller);
    fullUpdate();
}

void View::dispatchClick(double x, double y, int xScreen, int yScreen, bool right_click, bool shift_held) alloc_except {
    if(right_click){
        resolveRightClick(x, y, xScreen, yScreen);
    }else if(recentlyDoubleClicked() || isInLineBox(x)){
        mouse_hold_state = TripleClick;
        resolveTripleClick(y);
    }else if(shift_held){
        resolveShiftClick(x, y);
    }else if(ALLOW_SELECTION_DRAG && controller.contains(x, y)){
        mouse_hold_state = ClickedOnSelection;
    }else{
        mouse_hold_state = SingleClick;
        resolveClick(x, y);
    }

    fullUpdate(false);
}

void View::dispatchRelease(int x, int y){
    if(mouse_hold_state == ClickedOnSelection)
        resolveClick(xModel(x), yModel(y));

    mouse_hold_state = Hover;

    update();
}

void View::dispatchDoubleClick(double x, double y){
    mouse_hold_state = DoubleClick;
    updateDoubleClickTime();

    if(!isInLineBox(x)){
        //EVENTUALLY: do something better than this hack to avoid highlight when double clicking link
        if(controller.atTextEnd())
            if(Construct* c = controller.anchor.text->nextConstructInPhrase())
                if(c->constructCode() == MARKERLINK)
                    return;

        resolveWordClick(x, y);
        update();
    }
}

void View::dispatchHover(double x, double y){
    setCursorAppearance(x, y);

    switch(mouse_hold_state){
        case Hover: resolveHoverStub(x, y); break;
        case SingleClick:
            resolveShiftClick(x, y); update(); break;
        case DoubleClick: resolveWordDrag(x, y); update(); break;
        case TripleClick: resolveLineDrag(y); update(); break;
        case ClickedOnSelection:{
            mouse_hold_state = Hover;

            Qt::DropActions actions = Qt::CopyAction;
            if(allow_write) actions |= Qt::MoveAction;

            QDrag* drag = new QDrag(this);
            QMimeData* mimeData = new QMimeData;

            mimeData->setText(toQString(controller.selectedText()));
            drag->setMimeData(mimeData);
            drag->setPixmap(QPixmap(1, 1));
            drag->exec(actions);
            break;
        }
        default: break;
    }
}

void View::resolveClick(double x, double y) noexcept {
    const size_t undo_stack_size = model->undo_stack.size();
    Line* l = model->nearestLine(y);
    controller.clickTo(l, x, y);
    updateXSetpoint();
    fullUpdate(model->undo_stack.size() != undo_stack_size);
}

void View::resolveShiftClick(double x, double y) noexcept {
    Phrase* p = controller.isTopLevel() ? model->nearestLine(y) : controller.phrase();
    controller.shiftClick(p, x);
    updateXSetpoint();
    fullUpdate(false);
}

void View::resolveRightClick(double x, double y, int xScreen, int yScreen){
    QMenu menu;
    populateContextMenu(menu, x, y);
    #ifndef TEST_QT
    menu.exec(QPoint(xScreen, yScreen));
    #endif
}

void View::populateContextMenu(QMenu& menu, double x, double y) {
    const bool clicked_on_selection = controller.contains(x,y);

    if(!clicked_on_selection) resolveClick(x, y);

    #define append(str, cmd, enabled, visible) \
        if(visible){ \
        QAction* action = menu.addAction(str); \
        connect(action, SIGNAL(triggered()), this, SLOT(cmd())); \
        action->setEnabled(enabled); \
        }

    if(show_line_number_action && isInLineBoxOrLeftMargin(x))
        menu.addAction(show_line_number_action);

    if(Construct* con = model->constructAt(x, y)){
        Subphrase* child = con->argAt(x, y);

        const std::vector<Construct::ContextAction>& actions = con->getContextActions(child);
        for(size_t i = 0; i < actions.size(); i++){
            const Construct::ContextAction& action = actions[i];
            QAction* q_action = menu.addAction(QString::fromStdString(action.name));

            connect(
                q_action,
                &QAction::triggered,
                [=]() { action.takeAction(con, controller, child); emit textChanged(); }
            );

            q_action->setEnabled( action.enabled );
        }

        switch (con->constructCode()) {
            case INTEGRAL1:
            case INTEGRAL2:
            case INTEGRALCONV1:
            case INTEGRALCONV2:
            case DOUBLEINTEGRAL1:
            case DOUBLEINTEGRALCONV1:
            case TRIPLEINTEGRAL1:
            case TRIPLEINTEGRALCONV1:
                connect(
                    menu.addAction(
                        integral_bounds_vertical ? "Show integral scripts to side" : "Show integral scripts vertically"),
                    &QAction::triggered,
                    this,
                    &View::changeIntegralPreference);
                break;
            default: break;
        }

        menu.addSeparator();
    }

    populateContextMenuFromModel(menu, x, y);

    menu.addSeparator();

    append("Undo", undo, model->undoAvailable(), allow_write)
    append("Redo", redo, model->redoAvailable(), allow_write)
    menu.addSeparator();
    append("Cut", cut, clicked_on_selection, allow_write)
    append("Copy", copy, clicked_on_selection, true)
    append("Paste", paste, true, allow_write)
    menu.addSeparator();
    append("Select All", selectAll, true, true)
}

void View::resolveWordClick(double x, double y){
    if(Construct* c = model->constructAt(x, y)){
        c->onDoubleClick(controller, x - c->x, y - c->y);
        model->updateLayout();
        v_scroll->update();
        emit textChanged();
    }else{
        resolveClick(x, y);
        controller.moveToPrevWord();
        controller.selectNextWord();
    }

    restartCursorBlink();
    updateXSetpoint();
}

void View::resolveWordDrag(double x, double y) noexcept {
    bool forward = controller.isForward();

    resolveShiftClick(x, y);
    if(controller.isForward()){
        if(!forward){
            controller.consolidateToAnchor();
            controller.moveToPrevWord();
            resolveShiftClick(x, y);
        }
        if(controller.notAtTextEnd() ||
           controller.active.text != controller.phrase()->back())
        controller.selectNextWord();
    }else{
        if(forward){
            controller.consolidateToAnchor();
            controller.moveToNextWord();
            resolveShiftClick(x, y);
        }
        if(controller.notAtTextStart() || controller.active.text != controller.phrase()->front())
            controller.selectPrevWord();
    }

    updateXSetpoint();
}

void View::resolveTripleClick(double y) noexcept {
    Line* l = model->nearestLine(y);
    controller.selectLine(l);
    updateXSetpoint();

    invalidateDoubleClickTime();
}

void View::resolveLineDrag(double y) noexcept {
    Line* active_line = model->nearestLine(y);
    Line* anchor_line = controller.anchorLine();

    if(active_line->id >= anchor_line->id){
        controller.anchor.setToFrontOf(anchor_line);
        if(Line* l = active_line->next()) controller.active.setToFrontOf(l);
        else controller.active.setToBackOf(active_line);
    }else{
        controller.anchor.setToBackOf(anchor_line);
        controller.active.setToFrontOf(active_line);
    }

    updateXSetpoint();
    fullUpdate(false);
}

void View::resolveSelectionDrag(double x, double y){
    mouse_hold_state = Hover;

    if(controller.contains(x, y)) return;

    std::string str = controller.selectedText();
    Command* a = controller.deleteSelection();
    bool delete_first = (x <= controller.xActive());
    if(!controller.isPhraseSelection()){
        Line* line_bot;
        Line* line_top;
        if(controller.isForward()){
            line_top = controller.anchorLine();
            line_bot = controller.activeLine();
        }else{
            line_top = controller.activeLine();
            line_bot = controller.anchorLine();
        }
        if(y < line_top->y){
            delete_first = false;
        }else if(y > line_bot->yBottom()){
            delete_first = true;
        }else if (y < line_top->yBottom() && x <= controller.xActive()){
            delete_first = true;
        }else if (y >= line_bot->y && x > controller.xActive()){
            delete_first = true;
        }else{
            return;
        }
    }
    if(delete_first) a->redo(controller);
    Line* l = model->nearestLine(y);
    controller.clickTo(l, x, y);
    controller.consolidateLeft();
    Command* b = controller.insertSerialNoSelection(str);
    Command* cmd = delete_first ? new CommandPair(a,b) : new CommandPair(b,a);
    if(delete_first) a->undo(controller);
    model->mutate(cmd, controller);

    emit textChanged();
}

bool View::isInLineBox(double x) const noexcept {
    return x-h_scroll->value()/zoom < -MARGIN_LEFT;
}

bool View::isInLineBoxOrLeftMargin(double x) const noexcept {
    return x-h_scroll->value()/zoom < 0.0;
}

void View::updateXSetpoint() noexcept {
    x_setpoint = controller.xActive();
}

double View::xModel(double xScreen) const noexcept {
    return xScreen/zoom - xOrigin();
}

double View::yModel(double yScreen) const noexcept {
    return yScreen/zoom - yOrigin();
}

double View::xScreen(double xModel) const noexcept {
    return zoom*(xModel + xOrigin());
}

double View::yScreen(double yModel) const noexcept {
    return zoom*(yModel + yOrigin());
}

void View::zoomIn() noexcept {
    if(!allow_zoom) return;
    zoom = std::min(ZOOM_MAX, zoom*ZOOM_DELTA);
}

void View::zoomOut() noexcept {
    if(!allow_zoom) return;
    zoom = std::max(ZOOM_MIN, zoom/ZOOM_DELTA);
}

void View::resetZoom() noexcept {
    zoom = ZOOM_DEFAULT;
}

void View::setFontSize(double font_size) noexcept {
    constexpr size_t default_font_size = 10;
    zoom = font_size / default_font_size;
}

void View::restartCursorBlink() noexcept {
    if(!allow_write) return;
    show_cursor = true;
    cursor_blink_timer->start(CURSOR_BLINK_INTERVAL);
}

void View::stopCursorBlink() noexcept {
    show_cursor = false;
    update();
    cursor_blink_timer->stop();
}

bool View::lineNumbersShown() const noexcept {
    return show_line_nums;
}

void View::insertText(const std::string& str){
    controller.insertText(str);
}

void View::insertSerial(const std::string& str){
    controller.insertSerial(str);
}

size_t View::numLines() const noexcept {
    return model->numLines();
}

size_t View::currentLine() const noexcept {
    return controller.active.getLine()->id;
}

void View::ensureCursorVisible() noexcept {
    if(expanding){
        fitToContents();
        return;
    }

    handleResize();

    double xModel = controller.xActive();
    double yTopModel = controller.active.text->y;
    double yBotModel = yTopModel + controller.active.text->height();

    double xScreen = (xModel+xOrigin())*zoom;
    double yTopScreen = (yTopModel+yOrigin())*zoom;
    double yBotScreen = (yBotModel+yOrigin())*zoom;

    double translate_x = 0;
    if(xScreen < getLineboxWidth()*zoom + MARGIN_LEFT + CURSOR_MARGIN){
        translate_x = xScreen - (getLineboxWidth()*zoom + MARGIN_LEFT + CURSOR_MARGIN);
    }else if(xScreen > width() - v_scroll->width() - CURSOR_MARGIN){
        translate_x = xScreen - (width() - v_scroll->width() - CURSOR_MARGIN);
    }

    double translate_y = 0;
    if(yTopScreen < CURSOR_MARGIN){
        translate_y = yTopScreen - CURSOR_MARGIN;
    }else if(yBotScreen > height() - CURSOR_MARGIN){
        translate_y = yBotScreen - (height() - CURSOR_MARGIN);
    }

    v_scroll->setValue(v_scroll->value() + translate_y);
    h_scroll->setValue(h_scroll->value() + translate_x);
}

void View::fitToContents() noexcept {
    //assert(expanding);

    //EVENTUALLY: this spams logs, and you need to fix the class hierarchy so that the label
    // doesn't have scrollbars
    #ifndef TEST_QT
    QWidget::resize(
        xScreen(model->getWidth()) + MARGIN_RIGHT,
        yScreen(model->getHeight()) + MARGIN_BOT
    );
    #endif
}


void View::updateModel() noexcept {
    model->updateLayout();
    update();
}

void View::updateModelForce() noexcept {
    model->needs_update = true;
    updateModel();
}

void View::updateBackgroundColour() noexcept {
    QPalette pal = QPalette();
    pal.setColor(QPalette::Window, getColour(COLOUR_BACKGROUND));
    setPalette(pal);
    repaint();
}

double View::xOrigin() const noexcept {
    return getLineboxWidth() + MARGIN_LEFT - h_scroll->value()/zoom;
}

double View::yOrigin() const noexcept {
    return MARGIN_TOP - v_scroll->value()/zoom;
}

double View::getLineboxWidth() const noexcept {
    return show_line_nums*LINEBOX_WIDTH;
}

void View::keyPressEvent(QKeyEvent* e){
    handleKey(e->key(), e->modifiers(), toCppString(e->text()));
}

void View::mousePressEvent(QMouseEvent* e){
    if(focusWidget() != this) return;

    const auto pos = e->pos();
    double click_x = xModel(pos.x());
    double click_y = yModel(pos.y());
    bool right_click = e->buttons() == Qt::RightButton;
    bool shift_held = e->modifiers().testFlag(Qt::KeyboardModifier::ShiftModifier);

    const auto global_pos = e->globalPosition();

    if(e->button() == Qt::MiddleButton){
        switch(e->modifiers()){
            case Qt::NoModifier: goToDefinitionStub(click_x, click_y); break;
            case Qt::CTRL: findUsagesStub(click_x, click_y); break;
            case Qt::CTRL|Qt::SHIFT: renameIdentifierStub(click_x, click_y); break;
        }
    }else{
        dispatchClick(click_x, click_y, global_pos.x(), global_pos.y(), right_click, shift_held);
    }
}

void View::mouseDoubleClickEvent(QMouseEvent* e){
    if(e->button() != Qt::LeftButton) return;
    dispatchDoubleClick(xModel(e->x()), yModel(e->y()));
}

void View::mouseReleaseEvent(QMouseEvent* e){
    if(e->button() != Qt::LeftButton) return;
    dispatchRelease(e->x(), e->y());
}

void View::mouseMoveEvent(QMouseEvent* e){
    if(mouse_hold_state != Hover && QApplication::mouseButtons() == Qt::NoButton)
        dispatchRelease(e->x(), e->y());

    dispatchHover(xModel(e->x()), yModel(e->y()));
}

void View::wheelEvent(QWheelEvent* e){
    if(e->angleDelta().y() == 0){
        QWidget::wheelEvent(e);
        return;
    }

    bool ctrl_held = e->modifiers() == Qt::ControlModifier;
    if( ctrl_held ){
        if(e->angleDelta().y() > 0) zoomIn();
        else if(e->angleDelta().y() < 0) zoomOut();
        handleResize();
    }else{
        if(e->angleDelta().y() > 0) scrollUp();
        else if(e->angleDelta().y() < 0) scrollDown();
    }

    update();
}

void View::focusInEvent(QFocusEvent*){
    restartCursorBlink();
}

void View::focusOutEvent(QFocusEvent* e){
    if(e->reason() == Qt::TabFocusReason){
        setFocus(Qt::TabFocusReason);
        if(allow_write) controller.tab();
        fullUpdate();
    }else if(e->reason() == Qt::BacktabFocusReason){
        setFocus(Qt::BacktabFocusReason);
        if(allow_write) controller.detab();
        fullUpdate();
    }
}

void View::resizeEvent(QResizeEvent* e){
    QWidget::resizeEvent(e);
    handleResize();
}

void View::dragEnterEvent(QDragEnterEvent* event) {
    if(!allow_write) return;

    if(event->mimeData()->hasText()){
        event->setAccepted(true);
        event->setDropAction(event->source() == this ? Qt::DropAction::MoveAction : Qt::DropAction::CopyAction);
    }
}

void View::dragLeaveEvent(QDragLeaveEvent* event) {
    event->accept();
}

void View::dropEvent(QDropEvent* event) {
    event->acceptProposedAction();

    if(!rect().contains(event->pos())) return;

    const QPoint& p = event->pos();
    const double x = xModel(p.x());
    const double y = yModel(p.y());

    if(event->source() == this){
        resolveSelectionDrag(x, y);
        update();
    }else{
        const QMimeData* data = event->mimeData();
        assert(data->hasText());
        resolveClick(x, y);
        controller.deselect();
        paste(toCppString(data->text()));
        activateWindow();
    }
}

void View::dragMoveEvent(QDragMoveEvent* event) {
    const QPoint& p = event->pos();
    const bool can_drop = p.x() >= getLineboxWidth()*zoom && p.x() < width();
    event->setAccepted(can_drop);
}

void View::onBlink() noexcept {
    show_cursor = !show_cursor && hasFocus();
    update();
    cursor_blink_timer->start(CURSOR_BLINK_INTERVAL);
}

void View::moveToStartOfLine() {
    controller.moveToStartOfLine();
}

void View::selectToStartOfLine() {
    controller.selectStartOfLine();
}

void View::insertNewline() {
    controller.newline();
}

void View::keystroke(const std::string& str) {
    controller.keystroke(str);
}

void View::recommend(bool) {
    Recommender::recommend(this);
}

void View::copy() const {
    if(!controller.hasSelection()) return;
    std::string str = controller.selectedText();
    QGuiApplication::clipboard()->setText(toQString(str));
}

void View::cut(){
    if(!controller.hasSelection()) return;
    std::string str = controller.selectedText();
    QGuiApplication::clipboard()->setText(toQString(str));
    controller.del();

    fullUpdate();
}

void View::paste(){
    std::string str = toCppString(QGuiApplication::clipboard()->text());

    if(isIllFormedUtf8(str)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Clipboard content is not UTF-8 encoded.");
        messageBox.setFixedSize(500,200);
        return;
    }

    if(!Forscape::isValidSerial(str)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Clipboard content does not conform to Forscape encoding.");
        messageBox.setFixedSize(500,200);
        return;
    }

    paste(str);
}

void View::del(){
    controller.del();
    updateXSetpoint();
    fullUpdate();
}

void View::clearModel() noexcept {
    model->clear();
    controller = Controller(model);
    updateModel();
}

void View::setCursorAppearance(double x, double y) {
    Construct* con = model->constructAt(x, y);
    if(con && con->constructCode() == MARKERLINK){
        QWidget::setCursor(Qt::PointingHandCursor);
    }else{
        QWidget::setCursor(isInLineBox(x) ? Qt::ArrowCursor : Qt::IBeamCursor);
    }
}

void View::drawModel(double xL, double yT, double xR, double yB) {
    model->updateLayout();

    Painter painter(qpainter, xL, yT, xR, yB);
    painter.setZoom(zoom);
    painter.setOffset(xOrigin(), yOrigin());

    drawBackgroundStub(painter, yT, yB);
    model->paint(painter, xL, yT, xR, yB);
    drawGroupingStub(painter, yT, yB);
    controller.paintSelection(painter, xL, yT, xR, yB);
    if(display_commas_in_numbers) model->paintNumberCommas(painter, xL, yT, xR, yB, controller.selection());
    if(show_cursor){
        if(insert_mode) controller.paintInsertCursor(painter, xL, yT, xR, yB);
        else controller.paintCursor(painter);
    }
}

void View::drawLinebox(double yT, double yB) {
    if(!show_line_nums) return;

    qpainter.resetTransform();
    qpainter.setBrush(getColour(COLOUR_LINEBOXFILL));
    qpainter.setPen(getColour(COLOUR_LINEBOXBORDER));
    qpainter.drawRect(-1, -1, 1+LINEBOX_WIDTH*zoom, height()+2);

    Painter painter(qpainter, 0, yT, std::numeric_limits<double>::max(), yB);
    painter.setZoom(zoom);
    painter.setOffset(LINEBOX_WIDTH - LINE_NUM_OFFSET, yOrigin());

    size_t iL;
    size_t iR;
    if(controller.isForward()){
        iL = controller.anchor.text->getLine()->id;
        Line* lR = controller.active.text->getLine();
        iR = lR->id - controller.atLineStart();
    }else{
        iL = controller.active.text->getLine()->id;
        iR = controller.anchor.text->getLine()->id;
    }

    Line* start = model->nearestLine(yT);
    Line* end = model->nearestLine(yB);

    for(size_t i = start->id; i <= end->id; i++){
        Line*& l = model->lines[i];
        size_t n = l->id+1;
        bool active = (l->id >= iL) & (l->id <= iR);
        painter.drawLineNumber(l->front()->y, n, active);
    }
}

void View::fillInScrollbarCorner(){
    if(!v_scroll->isVisible()) return; //EVENTUALLY: specialise the scrollbars

    int x = h_scroll->width();
    int y = v_scroll->height();
    int w = v_scroll->width();
    int h = h_scroll->height();

    QBrush brush = QGuiApplication::palette().window();
    qpainter.resetTransform();
    qpainter.fillRect(x, y, w, h, brush);
}

void View::handleResize(){
    QSize sze = size();
    handleResize(sze.width(), sze.height());
}

void View::handleResize(int w, int h){
    int display_width = w - v_scroll->width();
    int model_display_width = display_width - (getLineboxWidth() + MARGIN_LEFT + MARGIN_RIGHT)*zoom;
    v_scroll->move(display_width, 0);
    h_scroll->setFixedWidth(display_width);

    double model_width = model->getWidth()*zoom;
    double model_height = (model->getHeight() + MARGIN_TOP + MARGIN_BOT)*zoom;

    double w_diff_scrn = model_width - model_display_width;
    bool h_scroll_enabled = w_diff_scrn > 0 && h_scroll->isEnabled();
    h_scroll->setVisible(h_scroll_enabled);
    int display_height = h - h_scroll_enabled*h_scroll->height();

    if(h_scroll_enabled){
        h_scroll->setPageStep(model_display_width);
        h_scroll->setMaximum(w_diff_scrn);
        h_scroll->move(0, display_height);
    }

    v_scroll->setFixedHeight(display_height);
    double h_diff_scrn = model_height - display_height;
    bool v_scroll_enabled = h_diff_scrn > 0;

    if(v_scroll_enabled){
        v_scroll->setPageStep(display_height);
        v_scroll->setMaximum(h_diff_scrn);
    }else{
        v_scroll->setMaximum(0);
    }
}

void View::scrollUp(){
    v_scroll->setValue( v_scroll->value() - v_scroll->pageStep()/10 );
}

void View::scrollDown(){
    v_scroll->setValue( v_scroll->value() + v_scroll->pageStep()/10 );
}

void View::undo(){
    model->undo(controller);
    updateXSetpoint();
    fullUpdate();
}

void View::redo(){
    model->redo(controller);
    updateXSetpoint();
    fullUpdate();
}

void View::selectAll() noexcept {
    controller.selectAll();
    fullUpdate(false);
}

void View::changeIntegralPreference() noexcept {
    emit integralPreferenceChanged(!integral_bounds_vertical);
}

void View::handleKey(int key, int modifiers, const std::string& str){
    const size_t undo_stack_size = model->undo_stack.size();

    constexpr int Ctrl = Qt::ControlModifier;
    constexpr int Shift = Qt::ShiftModifier;
    constexpr int CtrlShift = Qt::ControlModifier | Qt::ShiftModifier;
    constexpr int Alt = Qt::AltModifier;

    switch (key | modifiers) {
        case Qt::Key_Z|Ctrl: if(allow_write) model->undo(controller); updateXSetpoint(); break;
        case Qt::Key_Z|Ctrl|Shift: [[fallthrough]];
        case Qt::Key_Y|Ctrl: if(allow_write) model->redo(controller); updateXSetpoint(); break;
        case Qt::Key_Right: controller.moveToNextChar(); updateXSetpoint(); break;
        case Qt::Key_Left: controller.moveToPrevChar(); updateXSetpoint(); break;
        case Qt::Key_Right|Ctrl: controller.moveToNextWord(); updateXSetpoint(); break;
        case Qt::Key_Left|Ctrl: controller.moveToPrevWord(); updateXSetpoint(); break;
        case Qt::Key_Down: controller.moveToNextLine(x_setpoint); break;
        case Qt::Key_Up: controller.moveToPrevLine(x_setpoint); break;
        case Qt::Key_Home: moveToStartOfLine(); updateXSetpoint(); break;
        case Qt::Key_End: controller.moveToEndOfLine(); updateXSetpoint(); break;
        case Qt::Key_PageDown: controller.moveToNextPage(x_setpoint, height()/zoom); break;
        case Qt::Key_PageUp: controller.moveToPrevPage(x_setpoint, height()/zoom); break;
        case Qt::Key_Home|Ctrl: controller.moveToStartOfDocument(); updateXSetpoint(); break;
        case Qt::Key_End|Ctrl: controller.moveToEndOfDocument(); updateXSetpoint(); break;
        case Qt::Key_Right|Shift: controller.selectNextChar(); updateXSetpoint(); break;
        case Qt::Key_Left|Shift: controller.selectPrevChar(); updateXSetpoint(); break;
        case Qt::Key_Right|CtrlShift: controller.selectNextWord(); updateXSetpoint(); break;
        case Qt::Key_Left|CtrlShift: controller.selectPrevWord(); updateXSetpoint(); break;
        case Qt::Key_Down|Shift: controller.selectNextLine(x_setpoint); break;
        case Qt::Key_Up|Shift: controller.selectPrevLine(x_setpoint); break;
        case Qt::Key_Home|Shift: selectToStartOfLine(); updateXSetpoint(); break;
        case Qt::Key_End|Shift: controller.selectEndOfLine(); updateXSetpoint(); break;
        case Qt::Key_Home|CtrlShift: controller.selectStartOfDocument(); updateXSetpoint(); break;
        case Qt::Key_End|CtrlShift: controller.selectEndOfDocument(); updateXSetpoint(); break;
        case Qt::Key_PageDown|Qt::ShiftModifier: controller.selectNextPage(x_setpoint, height()/zoom); break;
        case Qt::Key_PageUp|Qt::ShiftModifier: controller.selectPrevPage(x_setpoint, height()/zoom); break;
        case Qt::Key_A|Ctrl: controller.selectAll(); update(); break;
        case Qt::Key_Equal|Qt::ControlModifier: zoomIn(); break;
        case Qt::Key_Minus|Qt::ControlModifier: zoomOut(); break;
        case Qt::Key_Insert: insert_mode = !insert_mode; break;
        case Qt::Key_Slash|Ctrl: commentStub(); break;
        case Qt::Key_F12: goToDefinitionStub(); break;
        case Qt::Key_Delete:
        case Qt::Key_Delete|Shift:
        if(allow_write){
            controller.del();
            updateXSetpoint();
            fullUpdate();
            return;
        }
            break;
        case Qt::Key_Delete|Ctrl:
        case Qt::Key_Delete|Ctrl|Shift:
        if(allow_write){
            controller.delWord();
            updateXSetpoint();
        }
            break;
        case Qt::Key_Backspace:
        case Qt::Key_Backspace|Shift:
        if(allow_write){
            controller.backspace();
            updateXSetpoint();
            fullUpdate();
            return;
        }
            break;
        case Qt::Key_Backspace|Ctrl:
        case Qt::Key_Backspace|Ctrl|Shift:
        if(allow_write){
            controller.backspaceWord();
            updateXSetpoint();
        }
            break;
        case Qt::Key_Return:
            if(focusWidget() != this || !allow_new_line) return;
            if(allow_write) insertNewline(); updateXSetpoint(); break;
        case Qt::Key_Return|Shift:
            if(focusWidget() != this || !allow_new_line) return;
            if(allow_write) insertNewline(); updateXSetpoint(); break;
        case Qt::Key_Space|Ctrl: recommend(true); break;
        case Qt::Key_Tab: if(allow_write) controller.tab(); break;
        #ifdef __EMSCRIPTEN__
        case Qt::Key_Tab|Shift: if(allow_write) controller.detab(); break;
        #else
        case (Qt::Key_Tab|Shift)+1: if(allow_write) controller.detab(); break; //+1 offset glitch
        #endif
        case Qt::Key_C|Ctrl: copy(); break;
            #ifndef __EMSCRIPTEN__
        case Qt::Key_X|Ctrl: if(allow_write) cut(); updateXSetpoint(); break;
            #endif
        case Qt::Key_V|Ctrl: if(allow_write) paste(); updateXSetpoint(); break;

        case Qt::Key_Up|Ctrl:
            v_scroll->setValue(std::max(v_scroll->minimum(), v_scroll->value() - 20));
            repaint();
            return;
        case Qt::Key_Down|Ctrl:
            v_scroll->setValue(std::min(v_scroll->maximum(), v_scroll->value() + 20));
            repaint();
            return;

        default:
            bool alt_or_ctrl_pressed = (Alt|Ctrl) & modifiers;
            if(!allow_write || alt_or_ctrl_pressed || str.empty()) return;

            if(insert_mode) controller.selectNextChar();
            keystroke(str);
            updateXSetpoint();
            fullUpdate();
            recommend();
            return;
    }

    fullUpdate(model->undo_stack.size() != undo_stack_size);
}

void View::paste(const std::string& str){
    assert(isValidSerial(str));

    model->mutate(controller.getInsertSerial(str), controller);
    fullUpdate();
}

void View::paintEvent(QPaintEvent* event){
    QWidget::paintEvent(event);

    qpainter.begin(this);
    qpainter.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);

    QRect r = event->rect();
    double xL = xModel(r.x());
    double yT = yModel(r.y());
    double xR = xModel(r.x() + r.width());
    double yB = yModel(r.y() + r.height());

    drawModel(xL, yT, xR, yB);
    drawLinebox(yT, yB);
    fillInScrollbarCorner();

    qpainter.end();
}

QImage View::toPng() const {
    return controller.selection().toPng();
}

}

}
