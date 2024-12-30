// Painting
//   Editor has lots of specific behaviour
//     Highlighting (might be worth applying to console)
//       Errors/Warnings
//       Identifiers under cursor
//       Identifiers hovered
//       Searched words
//       Vertical scrollbar
//     Line numbers (probably not worth applying to console)
// Keyboard input
//   Editor has lots of specific behaviour
//     Comment
//     Newline
//   Editor and line edit accept input, others don't
//     Both use typesetting shortcuts
//     Only editor uses identifier/file recommendations
//   Zooming w/ Ctrl- and Ctrl+
//     Is it global? It seems like it should be (QtCreator isn't)
// Context menu
//   Editor has lots of specific behaviour
//   Others have some behaviour, especially relating to constructs
//   Should variables be linked in the console and plot labels?

#ifndef TYPESET_VIEW_H
#define TYPESET_VIEW_H

#include "typeset_controller.h"
#include "typeset_painter.h"

#include <QListWidget>

#ifdef TEST_QT
#define TEST_PUBLIC public:
#else
#define TEST_PUBLIC
#endif

class QScrollBar;

namespace Forscape {

class Project;

namespace Typeset {

class Model;

class View : public QFrame {
    Q_OBJECT

public:
    static std::list<View*> all_views;
    View(QAction* show_line_number_action = nullptr) noexcept;
    virtual ~View() noexcept override;
    void setFromSerial(const std::string& src, bool is_output = false);
    std::string toSerial() const alloc_except;
    void fullUpdate();
    Model* getModel() const noexcept;
    void setModel(Model* m) noexcept;
    void setLineNumbersVisible(bool show) noexcept;
    Controller& getController() noexcept;
    void setReadOnly(bool read_only) noexcept;
    void replaceAll(const std::vector<Selection>& targets, const std::string& name) alloc_except;
    void ensureCursorVisible() noexcept;
    void updateModel() noexcept;
    void zoomIn() noexcept;
    void zoomOut() noexcept;
    void resetZoom() noexcept;
    bool lineNumbersShown() const noexcept;
    void insertText(const std::string& str);
    void insertSerial(const std::string& str);
    size_t numLines() const noexcept;
    size_t currentLine() const noexcept;
    void clearModel() noexcept;
    void updateBackgroundColour() noexcept;

protected: TEST_PUBLIC
    void dispatchClick(double x, double y, int xScreen, int yScreen, bool right_click, bool shift_held) alloc_except;
    void dispatchRelease(int x, int y);
    void dispatchDoubleClick(double x, double y);
    void dispatchHover(double x, double y);
    void dispatchMousewheel(bool ctrl_held, bool up);
    void resolveClick(double x, double y) noexcept;
    void resolveShiftClick(double x, double y) noexcept;
    void resolveRightClick(double x, double y, int xScreen, int yScreen);
    void resolveWordClick(double x, double y);
    void resolveWordDrag(double x, double y) noexcept;
    void resolveTripleClick(double y) noexcept;
    void resolveLineDrag(double y) noexcept;
    virtual void populateContextMenuFromModel(QMenu&, double, double) {}
    void resolveSelectionDrag(double x, double y);
    bool isInLineBox(double x) const noexcept;
    bool isInLineBoxOrLeftMargin(double x) const noexcept;
    void drawModel(double xL, double yT, double xR, double yB);
    void updateXSetpoint() noexcept;
    double xModel(double xScreen) const noexcept;
    double yModel(double yScreen) const noexcept;
    double xScreen(double xModel) const noexcept;
    double yScreen(double yModel) const noexcept;
    void restartCursorBlink() noexcept;
    void stopCursorBlink() noexcept;
    double xOrigin() const noexcept;
    double yOrigin() const noexcept;
    double getLineboxWidth() const noexcept;

    static constexpr double ZOOM_DEFAULT = 1.2;
    #ifdef linux
    //EVENTUALLY: QPainter::drawText suffers terrible performance at high zoom on linux
    static constexpr double ZOOM_MAX = 2.0*ZOOM_DEFAULT; static_assert(ZOOM_DEFAULT <= ZOOM_MAX);
    #else
    static constexpr double ZOOM_MAX = 2.5*ZOOM_DEFAULT; static_assert(ZOOM_DEFAULT <= ZOOM_MAX);
    #endif
    static constexpr double ZOOM_MIN = 0.375/ZOOM_DEFAULT; static_assert(ZOOM_DEFAULT >= ZOOM_MIN);
    static constexpr double ZOOM_DELTA = 1.1; static_assert(ZOOM_DELTA > 1);
    static constexpr size_t CURSOR_BLINK_INTERVAL = 600;
    static constexpr bool ALLOW_SELECTION_DRAG = true;
    static constexpr double LINE_NUM_OFFSET = 5;
    static constexpr double LINEBOX_WIDTH = CHARACTER_WIDTHS[0]*6+2*LINE_NUM_OFFSET;
    static constexpr double MARGIN_LEFT = 10;
    static constexpr double MARGIN_RIGHT = 10;
    static constexpr double MARGIN_TOP = 10;
    static constexpr double MARGIN_BOT = 10;
    static constexpr double CURSOR_MARGIN = 10;

    Model* model = nullptr;
    Controller controller;
    double x_setpoint = 0;
    bool allow_new_line = true;
    bool allow_zoom = false;
    bool show_line_nums = true;
    bool allow_write = true;
    bool insert_mode = false;
    bool show_cursor = false;
    QAction* show_line_number_action;
    public: double zoom = ZOOM_DEFAULT;

    // Stubs for child classes
    virtual void commentStub() {}
    virtual void drawBackgroundStub(Painter& painter, double yT, double yB) {}

//Qt specific code
protected:
    QPainter qpainter;
    virtual void paintEvent(QPaintEvent* event) override;
    virtual void keyPressEvent(QKeyEvent* e) override;
    virtual void mousePressEvent(QMouseEvent* e) override;
    virtual void mouseDoubleClickEvent(QMouseEvent* e) override;
    virtual void mouseReleaseEvent(QMouseEvent* e) override final;
    virtual void mouseMoveEvent(QMouseEvent* e) override final;
    virtual void wheelEvent(QWheelEvent* e) override;
    virtual void focusInEvent(QFocusEvent* event) override;
    virtual void focusOutEvent(QFocusEvent* event) override;
    virtual void resizeEvent(QResizeEvent* e) override;
    virtual void dragEnterEvent(QDragEnterEvent* event) override;
    virtual void dragLeaveEvent(QDragLeaveEvent* event) override;
    virtual void dropEvent(QDropEvent* event) override;
    virtual void dragMoveEvent(QDragMoveEvent* event) override;
    QTimer* cursor_blink_timer;
    void onBlink() noexcept;

protected:
    void setCursorAppearance(double x, double y);
    void drawLinebox(double yT, double yB);
    void fillInScrollbarCorner();
    void handleResize();
    void handleResize(int w, int h);
    void scrollUp();
    void scrollDown();

    QScrollBar* v_scroll;
    QScrollBar* h_scroll;

signals:
    void textChanged();
    void integralPreferenceChanged(bool align_vertically);

public slots:
    void undo();
    void redo();
    void copy() const;
    void cut();
    void paste();
    void del();
    void selectAll() noexcept;
    void changeIntegralPreference() noexcept;

private:  TEST_PUBLIC
    void handleKey(int key, int modifiers, const std::string& str);
    void paste(const std::string& str);

public:
    QImage toPng() const;
};

}

}

#endif // TYPESET_VIEW_H
