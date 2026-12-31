#ifndef TYPESET_EDITOR_H
#define TYPESET_EDITOR_H

#include "typeset_view.h"

namespace Forscape {

namespace Typeset {

class Console;

class Editor : public View {
    Q_OBJECT

public:
    Console* console = nullptr;
    Project& project;

public:
    Editor(Project& project, QAction* show_line_number_action);
    void clickLink(Forscape::Typeset::Model* model, size_t line);
    void goToLine(size_t line_num);
    void updateAfterHighlightChange() noexcept;
    void comment();
    virtual void fullUpdate(bool text_changed = true) override;

    std::vector<Typeset::Selection> highlighted_words;
    std::vector<Typeset::Selection> hovered_words;
    Typeset::Selection search_selection;

protected: TEST_PUBLIC
    virtual bool event(QEvent* ev) override;

    virtual void populateContextMenuFromModel(QMenu& menu, double x, double y) override;
    bool recommend_without_hint = false;
    const Typeset::Marker* filename_start = nullptr;

    class VerticalScrollBar;
    VerticalScrollBar* v_scroll;

    void updateHighlightingFromTextCursorLocation();
    bool showErrors() const noexcept;

    // Implemented stubs
    virtual void changeModelStub() override;
    virtual void commentStub() override;
    virtual void drawBackgroundStub(Painter& painter, double yT, double yB) override;
    virtual void drawGroupingStub(Painter& painter, double yT, double yB) override;
    virtual void findUsagesStub() override;
    virtual void findUsagesStub(double x, double y) override;
    virtual void goToDefinitionStub() override;
    virtual void goToDefinitionStub(double x, double y) override;
    virtual void recommend(bool allow_no_hint = false) override;
    virtual void renameIdentifierStub() override;
    virtual void renameIdentifierStub(double x, double y) override;
    virtual void resolveHoverStub(double x, double y) override;

    virtual void moveToStartOfLine() override;
    virtual void selectToStartOfLine() override;
    virtual void insertNewline() override;
    virtual void keystroke(const std::string& str) override;

private slots:
    void showCommasInLargeNumbers();

signals:
    void goToModel(Forscape::Typeset::Model* model, size_t line);
    void goToSelection(const Forscape::Typeset::Selection& sel);
    void setCommasInLargeNumbers(bool show);
    void modelChanged(Forscape::Typeset::Model* model);
};

}

}

#endif  // TYPESET_EDITOR_H
