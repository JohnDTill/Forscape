#include "typeset_markerlink.h"

#include "forscape_module.h"
#include "typeset_controller.h"
#include "typeset_editor.h"
#include "typeset_line.h"

namespace Forscape {

namespace Typeset {

MarkerLink::MarkerLink(Line& line, Editor& editor, Module& module)
    : line_id(line.id), editor(editor), module(module) {}

char MarkerLink::constructCode() const noexcept { return MARKERLINK; }

void MarkerLink::writePrefix(std::string&) const noexcept { /* DO NOTHING */ }

size_t MarkerLink::serialChars() const noexcept {
    return std::string("Line :").size() + std::to_string(line_id).size();
}

void MarkerLink::writeString(std::string &out) const noexcept {
    out += "Line";
    out += std::to_string(line_id+1);
    out += ':';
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
    width = CHARACTER_WIDTHS[0] * (6 + std::to_string(line_id+1).size());
    above_center = prev()->aboveCenter();
    under_center = prev()->underCenter();
}

void MarkerLink::paintSpecific(Painter &painter) const {
    painter.setType(SEM_LINK);
    painter.drawText(x, y, "Line " + std::to_string(line_id+1) + ':');
    painter.drawLine(x, y+height(), width, 0);
}

}

}
