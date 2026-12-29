#include "forscape_thread_shared_resources.h"

#include "typeset_settings.h"
#include <cstring>

namespace Forscape {

ModuleSharedResources::ModuleSharedResources() noexcept
    : symbol_table(*this, parse_tree), compiler(*this), ts(vs) {}

ModuleSharedResources::~ModuleSharedResources() noexcept = default;

void ModuleSharedResources::finalizeLocalStage() noexcept {
    symbol_table.finalize();
}

const std::vector<Symbol*>& ModuleSharedResources::symbols() noexcept {
    return symbol_table.symbols;
}

void ModuleSharedResources::addThreadsafeError(const Error& err) {
    error_list.addError(err);
}

void ModuleSharedResources::addThreadsafeWarning(const Error& err) {
    warning_list.addError(err);
}

std::string_view ModuleSharedResources::getSource(ParseNode pn) const noexcept {
    return lifted_source_views[parse_tree.getLiftedSourceIndex(pn)];
}

std::string_view ModuleSharedResources::getSource(const Symbol& sym) const noexcept {
    return lifted_source_views[sym.lifted_source_index];
}

size_t ModuleSharedResources::liftSourceView(std::string_view src) {
    const size_t index = lifted_source_views.size();
    if(src.empty()){
        lifted_source_views.emplace_back();
        return index;
    }
    char* buf = static_cast<char*>(lifted_source_arena.allocate(src.size(), 1));
    std::memcpy(buf, src.data(), src.size());
    lifted_source_views.emplace_back(buf, src.size());
    return index;
}

void ModuleSharedResources::liftSourceAndLinkPn(ParseNode pn) {
    parse_tree.setLiftedSourceIndex(pn, liftSourceView(parse_tree.strView(pn)));
}

void ModuleSharedResources::liftSourcePhraseAndLinkPn(ParseNode pn) {
    const std::string src = parse_tree.str(pn);
    parse_tree.setLiftedSourceIndex(pn, liftSourceView(src));
}

size_t ModuleSharedResources::liftSource(const Typeset::Selection& sel) {
    if(sel.isTextSelection()) return liftSourceView(sel.strView());
    const std::string src = sel.str();
    return liftSourceView(src);
}

void ModuleSharedResources::writeSettings(const Typeset::SettingsConstruct& construct, ParseNode pn) {
    parse_tree.setSettingsOffset(pn, settings_buffer.size());
    settings_buffer.push_back(reinterpret_cast<size_t>(&construct));
    construct.updates.writeToBuffer(settings_buffer);
}

Typeset::SettingsConstruct* ModuleSharedResources::getSettingsConstruct(ParseNode pn) const noexcept {
    return reinterpret_cast<Typeset::SettingsConstruct*>(settings_buffer[parse_tree.getSettingsOffset(pn)]);
}

SettingsDiffView ModuleSharedResources::getSettingsDiff(ParseNode pn) const noexcept {
    return SettingsDiffView::fromBuffer(&settings_buffer[parse_tree.getSettingsOffset(pn)+1]);
}

void ModuleSharedResources::writeValueTooltip(ParseNode pn, std::string& out) const {
    assert(pn != nullptr);
    ParseNode simplification = parse_tree.getSimplification(pn);
    if(simplification == nullptr) return;
    assert(simplification != nullptr);
    if(parse_tree.getOp(simplification) != Code::OP_VALUE) return;

    out += "\n = ";
    vs.writeValue(parse_tree.getValueIndex(simplification), out, ContextTooltip);
}

}
