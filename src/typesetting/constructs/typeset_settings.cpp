#include "typeset_settings.h"

#include "forscape_serial.h"
#include "forscape_settings.h"
#include "qt_compatability.h"
#include "typeset_command_phrase.h"
#include "typeset_subphrase.h"

namespace Forscape {

namespace Typeset {

static constexpr double VSPACE = 4.5;
static constexpr double HSPACE = 3.5;

char SettingsConstruct::constructCode() const noexcept { return SETTINGS; }

void SettingsConstruct::writePrefix(std::string& out) const noexcept {
    out += SETTINGS_STR OPEN_STR;
    updates.writeString(out);
    out += CLOSE_STR;
}

#ifndef FORSCAPE_TYPESET_HEADLESS
static bool isInExpandBox(double local_x, double local_y, uint8_t script_depth) noexcept {
    return local_y <= CHARACTER_HEIGHTS[script_depth] && local_x <= 1.5*CHARACTER_WIDTHS[script_depth];
}

static bool isInFormBox(double local_x, double local_y, uint8_t script_depth) noexcept {
    return local_y <= CHARACTER_HEIGHTS[script_depth] &&
           local_x > 1.5*CHARACTER_WIDTHS[script_depth] &&
           local_x <= 3.5*CHARACTER_WIDTHS[script_depth];
}

void SettingsConstruct::onClick(Controller& controller, double local_x, double local_y) noexcept {
    local_x -= HSPACE;

    if(isInExpandBox(local_x, local_y, scriptDepth())) expandCollapse(this, controller);
    else if(isInFormBox(local_x, local_y, scriptDepth())) changeSettings(this, controller);
    else Construct::onClick(controller, local_x, local_y);
    controller.deselect();
}

void SettingsConstruct::onDoubleClick(Controller& controller, double local_x, double local_y) noexcept {
    local_x -= HSPACE;

    if(isInExpandBox(local_x, local_y, scriptDepth())) expandCollapse(this, controller);
    else changeSettings(this, controller);
    controller.deselect();
}

const std::vector<Construct::ContextAction> SettingsConstruct::actions {
    ContextAction("View/change settings", changeSettings),
    ContextAction("Expand/collapse", expandCollapse),
};

void SettingsConstruct::updateSizeFromChildSizes() noexcept {
    width = label_glyph_length * CHARACTER_WIDTHS[scriptDepth()] + 2*HSPACE;
    if(expanded) width = std::max(width,
        (chars_left+chars_right+3) * CHARACTER_WIDTHS[scriptDepth()] + 2*HSPACE);

    const double row_heights = expanded*(VSPACE + row_strs.size() * (VSPACE + CHARACTER_HEIGHTS[scriptDepth()]));
    above_center = ABOVE_CENTER[scriptDepth()] + row_heights/2;
    under_center = UNDER_CENTER[scriptDepth()] + row_heights/2;
}

void SettingsConstruct::paintSpecific(Painter& painter) const {
    painter.setTypeIfAppropriate(SEM_KEYWORD);

    painter.drawText(x+HSPACE, y-1, "⃞ ⃞");

    if(isExpanded()){
        painter.drawText(x+HSPACE, y, "-  Settings");
        double y_paint = y;
        const double y_paint_incr = VSPACE+CHARACTER_HEIGHTS[scriptDepth()];
        for(const QString& str : row_strs){
            y_paint += y_paint_incr;
            painter.drawQText(x+HSPACE, y_paint, str);
        }

        if(row_strs.empty()) return;
        painter.drawDashedLine(x + HSPACE/2, y + y_paint_incr - VSPACE/2, 0, height() - y_paint_incr + VSPACE/2);
        painter.drawDashedLine(x + HSPACE/2, y + y_paint_incr - VSPACE/2, width-HSPACE, 0);
        painter.drawDashedLine(x + width - HSPACE/2, y + y_paint_incr - VSPACE/2, 0, height() - y_paint_incr + VSPACE/2);
        painter.drawDashedLine(x + HSPACE/2, y + height(), width-HSPACE, 0);
    }else{
        painter.drawText(x+HSPACE, y, "+  Settings");
    }
}

void SettingsConstruct::changeSettings(Construct* con, Controller& c, Subphrase*){
    changeSettings(con, c);
}

static double colourDistance(const QColor& a, const QColor& b) {
    const auto red_diff = a.redF() - b.redF();
    const auto green_diff = a.greenF() - b.greenF();
    const auto blue_diff = a.blueF() - b.blueF();

    return std::sqrt(red_diff*red_diff + green_diff*green_diff + blue_diff*blue_diff) / 1.73205;
}

static QColor optimalForegroundColour(const QColor& proposed, const QColor& background) {
    if(colourDistance(proposed, background) > 0.7) return proposed;
    else if(colourDistance(QColor(0,0,0), background) > 0.7) return QColor(0,0,0);
    else return QColor(255,255,255);
}

template<bool construction> void SettingsConstruct::changeSettings(Construct* con, Controller& c) {
    c.deselect();
    SettingsConstruct* settings = debug_cast<SettingsConstruct*>(con);
    settings->expanded = true;

    const SettingsDiff backup = settings->updates;
    SettingsPalettes palette;
    palette.symbolic.background = getColour(COLOUR_SYMBOLIC);
    palette.symbolic.foreground = optimalForegroundColour(getColour(COLOUR_TEXT), palette.symbolic.background);
    palette.semi_symbolic.background = getColour(COLOUR_SEMISYMBOLIC);
    palette.semi_symbolic.foreground = optimalForegroundColour(getColour(COLOUR_TEXT), palette.semi_symbolic.background);
    palette.numeric.background = getColour(COLOUR_NUMBER);
    palette.numeric.foreground = optimalForegroundColour(getColour(COLOUR_TEXT), palette.numeric.background);
    palette.warn.background = getColour(COLOUR_WARNINGBACKGROUND);
    palette.warn.foreground = optimalForegroundColour(getColour(COLOUR_TEXT), palette.warn.background);
    palette.error.background = getColour(COLOUR_ERRORBACKGROUND);
    palette.error.foreground = optimalForegroundColour(getColour(COLOUR_ERRORTEXT), palette.error.background);
    palette.ignore.background = getColour(COLOUR_BACKGROUND);
    palette.ignore.foreground = optimalForegroundColour(getColour(COLOUR_TEXT), palette.ignore.background);
    setSettingsColourPalette(palette);
    const SettingsDiff new_diff = SettingsDiffDialog::execute(settings->updates);

    Model* m = c.getModel();
    if(construction && new_diff.empty()){
        m->undo(c);
        m->redo_stack.pop_back();
    }else if(new_diff.empty()){
        m->mutate(CommandPhrase::remove(con->prev(), con->prev()->numChars(), con->next(), 0), c);
    }else if(!(new_diff == settings->updates)){
        m->mutate(new CommandChangeSettings(settings, new_diff), c);
        c.deselect();
    }
}
template void SettingsConstruct::changeSettings<true>(Construct* con, Controller& c);

void SettingsConstruct::expandCollapse(Construct* con, Controller& c, Subphrase*){
    expandCollapse(con, c);
}

void SettingsConstruct::expandCollapse(Construct* con, Controller& c) noexcept {
    c.deselect();
    SettingsConstruct* settings = debug_cast<SettingsConstruct*>(con);
    settings->expanded = !settings->expanded;
    c.getModel()->postmutate();
}

const std::vector<Construct::ContextAction>& SettingsConstruct::getContextActions(Subphrase*) const noexcept {
    return actions;
}

QString SettingsConstruct::getTooltip(double x_local, double y_local) const alloc_except {
    if(!expanded) return str;

    x_local -= x;
    y_local -= y;

    if(y_local <= CHARACTER_HEIGHTS[scriptDepth()] + VSPACE/2 || y_local >= height()) return "";
    const int row = (y_local - VSPACE/2) / (VSPACE + CHARACTER_HEIGHTS[scriptDepth()]) - 1;
    if(row < 0 || static_cast<size_t>(row) >= updates.size()) return "";

    const double midline = width - HSPACE - chars_right * CHARACTER_WIDTHS[scriptDepth()];

    if(x_local > HSPACE && x_local <= HSPACE + updates.getSettingText(row).size() * CHARACTER_WIDTHS[scriptDepth()]){
        return updates.getIdTooltip(row);
    }else if(x_local <= midline + updates.getOptionText(row).size() * CHARACTER_WIDTHS[scriptDepth()] && x_local > midline){
        return updates.getOptionTooltip(row);
    }else{
        return "";
    }
}

bool SettingsConstruct::isExpanded() const noexcept {
    return expanded;
}

void SettingsConstruct::expand() noexcept {
    expanded = true;
}

void SettingsConstruct::updateString() alloc_except {
    str.clear();
    row_strs.clear();
    if(updates.empty()){
        str = "No update";
        row_strs.push_back("No update");
    }

    chars_left = updates.maxSettingChars();
    chars_right = updates.maxOptionChars();

    bool subsequent = false;
    for(size_t i = 0; i < updates.size(); i++){
        if(subsequent) str += '\n';
        subsequent = true;

        QString row_str;
        const QString& setting = updates.getSettingText(i);
        row_str += setting;
        for(size_t j = setting.size()-1; j < chars_left; j++) row_str += ' ';
        row_str += '=';
        row_str += ' ';
        row_str += updates.getOptionText(i);
        row_strs.append(row_str);
        str += row_str;
    }
}
#endif

}

}
