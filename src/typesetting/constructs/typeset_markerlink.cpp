#include "typeset_markerlink.h"

#include "forscape_module.h"
#include "forscape_unicode.h"
#include "typeset_controller.h"
#include "typeset_editor.h"
#include "typeset_line.h"

namespace Forscape {

namespace Typeset {

MarkerLink::MarkerLink(Line& line, Editor& editor, Module& module)
    : line_id(line.id), editor(editor), module(module) {
    text = "Line " + std::to_string(line_id+1) + ':';
    width = CHARACTER_WIDTHS[0] * countGraphemes(text);
}

MarkerLink::MarkerLink(const std::string& text, size_t line_id, Editor& editor, Module& module)
    : text(text), line_id(line_id), editor(editor), module(module) {
    width = CHARACTER_WIDTHS[0] * countGraphemes(text);
}

char MarkerLink::constructCode() const noexcept { return MARKERLINK; }

void MarkerLink::writePrefix(std::string&) const noexcept { /* DO NOTHING */ }

size_t MarkerLink::serialChars() const noexcept {
    return text.size();
}

void MarkerLink::writeString(std::string& out) const noexcept {
    out += text;
}

bool MarkerLink::writeUnicode(std::string& out, int8_t script) const noexcept {
    assert(script == 0);
    writeString(out);
    return true;
}

void MarkerLink::onClick(Controller& controller, double, double) noexcept {
    controller.selectConstruct(this);
    controller.deselect();
    editor.setFocus(Qt::FocusReason::ShortcutFocusReason);
    editor.clickLink(&module.source_file_document, line_id);
}

void MarkerLink::updateSizeFromChildSizes() noexcept {
    assert(scriptDepth() == 0);
    above_center = prev()->aboveCenter();
    under_center = prev()->underCenter();
}

void MarkerLink::paintSpecific(Painter &painter) const {
    painter.setType(SEM_LINK);
    painter.drawText(x, y, text);
    painter.drawLine(x, y+height(), width, 0);
}

}

}
