#include "typeset_editor_scrollbar.h"

#include "forscape_project.h"
#include "typeset_model.h"

namespace Forscape {

namespace Typeset {

static constexpr int MAX_ERROR_HEIGHT = 10;
static constexpr size_t V_PADDING = 15;
static constexpr size_t H_PADDING = 6;

bool Editor::VerticalScrollBar::vScrollActive() const noexcept {
    return singleStep() < maximum();
}

int Editor::VerticalScrollBar::errorRegionPixelHeight() const noexcept {
    return height() - 2*V_PADDING;
}

int Editor::VerticalScrollBar::errorRegionPixelWidth() const noexcept {
    return width() - 2*H_PADDING;
}

static const Selection& getSelection(const Error& err) noexcept {
    return err.sel;
}

static const Selection& getSelection(const Selection& sel) noexcept {
    return sel;
}

template<typename T>
static void paintProportionally(
            QPainter& painter,
            const std::vector<T>& errors,
            const ModuleError* module_error,
            const int error_region_height,
            const double model_height,
            const double w) alloc_except {
    //When the view is tall, we determine which rows to paint before painting
    static std::vector<bool> pixels; //GUI is single-threaded, so make this static
    if(error_region_height < 0) return;
    pixels.resize(error_region_height+V_PADDING);
    std::fill(pixels.begin(), pixels.end(), 0);

    const double scaling = error_region_height / model_height;
    for(const T& err : errors){
        const size_t pixel_start = getSelection(err).yTopPhrase() * scaling + V_PADDING;
        const size_t pixel_end = std::min(std::min(
            static_cast<size_t>(getSelection(err).yBotPhrase() * scaling) + V_PADDING,
            pixel_start+MAX_ERROR_HEIGHT), pixels.size()-1);
        for(size_t i = pixel_start; i <= pixel_end; i++) pixels[i] = true;
    }

    while(module_error != nullptr){
        const Error& err = module_error->getError();
        const size_t pixel_start = getSelection(err).yTopPhrase() * scaling + V_PADDING;
        const size_t pixel_end = std::min(std::min(
            static_cast<size_t>(getSelection(err).yBotPhrase() * scaling) + V_PADDING,
            pixel_start+MAX_ERROR_HEIGHT), pixels.size()-1);
        for(size_t i = pixel_start; i <= pixel_end; i++) pixels[i] = true;

        module_error = module_error->getNext();
    }

    size_t start = 0;
    while(start < pixels.size()){
        if(pixels[start++]){
            size_t end = start;
            while(end < pixels.size() && pixels[end]) end++;
            painter.drawRect(H_PADDING, static_cast<int>(start), w, static_cast<int>(end-start));
            start = end+1;
        }
    }
}

void Editor::VerticalScrollBar::paintErrorsProportional(QPainter& painter) const {
    const Model& m = *editor.getModel();
    const double model_height = m.height; //m.getHeight(); //EVENTUALLY: can make resizing smarter
    const int error_region_height = errorRegionPixelHeight();
    const int w = errorRegionPixelWidth();

    if(editor.showErrors()){
        painter.setBrush(getColour(COLOUR_WARNINGBORDER));
        painter.setPen(getColour(COLOUR_WARNINGBORDER));
        paintProportionally(painter,
                            editor.project.getModule(&m)->getWarnings(),
                            editor.project.getModule(&m)->getModuleWarnings(),
                            error_region_height, model_height, w);

        painter.setBrush(getColour(COLOUR_ERRORBORDER));
        painter.setPen(getColour(COLOUR_ERRORBORDER));
        paintProportionally(
            painter,
            editor.project.getModule(&m)->getErrors(),
            editor.project.getModule(&m)->getModuleErrors(),
            error_region_height,
            model_height,
            w);
        if(const Error* rt_err = editor.project.getModule(&m)->getRuntimeError()){
            if(rt_err->sel.getModel() == &m){
                std::vector<Error> rt_vec{*rt_err};
                paintProportionally(painter, rt_vec, nullptr, error_region_height, model_height, w);
            }
        }
    }

    painter.setBrush(getColour(COLOUR_HIGHLIGHTBORDER));
    painter.setPen(getColour(COLOUR_HIGHLIGHTBORDER));
    paintProportionally(painter, editor.highlighted_words, nullptr, error_region_height, model_height, w);
    paintProportionally(painter, editor.hovered_words, nullptr, error_region_height, model_height, w);
}

template<typename T>
void Editor::VerticalScrollBar::paintAbsolute(
        QPainter& painter, const std::vector<T>& errors, const ModuleError* module_error, const double w) const {
    for(const T& err : errors){
        int y = editor.yScreen( getSelection(err).yTopPhrase() );
        int h = std::max(1, std::min<int>(MAX_ERROR_HEIGHT, editor.yScreen(getSelection(err).yBotPhrase()) - y));
        painter.drawRect(H_PADDING, y, w, h);
    }

    while(module_error != nullptr){
        const Error& err = module_error->getError();
        int y = editor.yScreen( getSelection(err).yTopPhrase() );
        int h = std::max(1, std::min<int>(MAX_ERROR_HEIGHT, editor.yScreen(getSelection(err).yBotPhrase()) - y));
        painter.drawRect(H_PADDING, y, w, h);

        module_error = module_error->getNext();
    }
}

void Editor::VerticalScrollBar::paintErrorsAbsolute(QPainter& painter) const {
    const Model& m = *editor.getModel();
    const int w = errorRegionPixelWidth();

    if(editor.showErrors()){
        painter.setBrush(getColour(COLOUR_WARNINGBORDER));
        painter.setPen(getColour(COLOUR_WARNINGBORDER));
        paintAbsolute(painter,
                      editor.project.getModule(&m)->getWarnings(),
                      editor.project.getModule(&m)->getModuleWarnings(),
                      w);

        painter.setBrush(getColour(COLOUR_ERRORBORDER));
        painter.setPen(getColour(COLOUR_ERRORBORDER));
        paintAbsolute(
            painter,
            editor.project.getModule(&m)->getErrors(),
            editor.project.getModule(&m)->getModuleErrors(),
            w);
        if(const Error* rt_err = editor.project.getModule(&m)->getRuntimeError()){
            if(rt_err->sel.getModel() == &m){
                std::vector<Error> rt_vec{*rt_err};
                paintAbsolute(painter, rt_vec, nullptr, w);
            }
        }
    }

    painter.setBrush(getColour(COLOUR_HIGHLIGHTBORDER));
    painter.setPen(getColour(COLOUR_HIGHLIGHTBORDER));
    paintAbsolute(painter, editor.highlighted_words, nullptr, w);
    paintAbsolute(painter, editor.hovered_words, nullptr, w);
}

Editor::VerticalScrollBar::VerticalScrollBar(
        Qt::Orientation orientation, QWidget* parent, const Editor& editor) noexcept
    : QScrollBar(orientation, parent), editor(editor){}

void Editor::VerticalScrollBar::paintEvent(QPaintEvent* event) {
    QScrollBar::paintEvent(event);

    QPainter painter(this);

    if(vScrollActive()) paintErrorsProportional(painter);
    else paintErrorsAbsolute(painter);
}

}

}
