#ifndef TYPESET_RECOMMENDER_H
#define TYPESET_RECOMMENDER_H

#include "typeset_view.h"

namespace Forscape {

class Module;
typedef Module CodeModel;

namespace Typeset {

class Recommender : private View {
private:
    static Recommender* singleton;
    Recommender();

public:
    static void init();
    static void recommend(View* requester, CodeModel* code_model = nullptr, bool allow_no_hint = false);

private:
    void show(View* requester, CodeModel* requester_code_model);
    void hide();
    void recommendSingleton(View* requester, CodeModel* code_model, bool allow_no_hint = false);

    void clear() noexcept;
    void moveDown() noexcept;
    void moveUp() noexcept;
    void take() noexcept;

    std::vector<std::string> candidate_pool;
    AutocompleteCategory autocomplete_category;

    View* owning_view = nullptr;
    CodeModel* code_model = nullptr;
    Selection search_phrase_sel;
    bool was_requested = false;

    void sizeToFit();
    static Selection getSearchPhrase(const Marker marker) noexcept;
    static void lowercase(std::string& str) noexcept;

protected:
    virtual bool eventFilter(QObject* object, QEvent* event) override;
    virtual void keyPressEvent(QKeyEvent* e) override final;
    virtual void mouseDoubleClickEvent(QMouseEvent* e) override final;
    virtual void wheelEvent(QWheelEvent* e) override;
    void paintEvent(QPaintEvent* event) Q_DECL_OVERRIDE final;
};

}

}

#endif  // #ifndef TYPESET_RECOMMENDER_H
