#ifndef TYPESET_RECOMMENDER_H
#define TYPESET_RECOMMENDER_H

#include "typeset_view.h"

namespace Forscape {

namespace Typeset {

class Recommender : private View {
private:
    static Recommender* singleton;
    Recommender();

public:
    static void init();
    static void show(View* requester, QPoint global_pos);
    static void recommendTypeset(View* requester, const Selection& phrase, QPoint global_pos);

private:
    void showSingleton(View* requester, QPoint global_pos);
    void recommendTypesetSingleton(View* requester, const Selection& phrase, QPoint global_pos);

    void clear() noexcept;
    void moveDown() noexcept;
    void moveUp() noexcept;
    void take() noexcept;
    void releaseFocus();

    View* requester_on_show = nullptr;
    size_t recommend_typeset_phrase_size = 0;
    bool should_erase = true;
    Selection window;
    bool was_requested = false;

    void sizeToFit();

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
