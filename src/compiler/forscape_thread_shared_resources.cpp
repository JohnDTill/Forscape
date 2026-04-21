#include "forscape_thread_shared_resources.h"

#include "typeset_settings.h"

namespace Forscape {

ModuleSharedResources::ModuleSharedResources() noexcept
    : symbol_table(*this, parse_tree), compiler(*this) {}

ModuleSharedResources::~ModuleSharedResources() noexcept {
    if(cas_context) KiCAS2::freeContext(cas_context);
}

void ModuleSharedResources::updateParseTreeAndSymbolTableToUsePtrs() noexcept {
    parse_tree.finalise();
    symbol_table.finalize();

    return;  // TODO: work out member resolution and scope lookups

    for(ParseNode pn : lifted_source_nodes){
        const size_t src_str_view_index = parse_tree.getFlag(pn);
        assert(src_str_view_index < lifted_source_str_view.size());
        parse_tree.setFlag(pn, reinterpret_cast<size_t>(&lifted_source_str_view[src_str_view_index]));
    }

    for(StringViewWrapper& map : lifted_source_str_view)
        map.finalise(lifted_source.data());

    for(Symbol& sym : symbol_table.symbols)
        sym.lifted_source_index = reinterpret_cast<size_t>(&lifted_source_str_view[sym.lifted_source_index]);
}

const std::vector<Symbol>& ModuleSharedResources::symbols() noexcept {
    return symbol_table.symbols;
}

void ModuleSharedResources::addThreadsafeError(const Error& err) {
    error_list.addError(err);
}

std::string_view ModuleSharedResources::getSource(ParseNodePtr pn) noexcept {
    const auto [str, sze] = *reinterpret_cast<std::pair<const char*, size_t>*>(Code::ParseTree::getFlag(pn));
    return std::string_view(str, sze);
}

std::string_view ModuleSharedResources::getSource(const Symbol& sym) noexcept {
    const auto [str, sze] = *reinterpret_cast<std::pair<const char*, size_t>*>(sym.lifted_source_index);
    return std::string_view(str, sze);
}

void ModuleSharedResources::liftSourceAndLinkPn(ParseNode pn) {
    parse_tree.setFlag(pn, lifted_source_str_view.size());
    lifted_source_nodes.push_back(pn);

    std::string_view src = parse_tree.strView(pn);
    lifted_source_str_view.push_back(StringViewWrapper(lifted_source.size(), src.size()));
    lifted_source += src;
}

void ModuleSharedResources::liftSourcePhraseAndLinkPn(ParseNode pn) {
    parse_tree.setFlag(pn, lifted_source_str_view.size());
    lifted_source_nodes.push_back(pn);

    const std::string src = parse_tree.str(pn);
    lifted_source_str_view.push_back(StringViewWrapper(lifted_source.size(), src.size()));
    lifted_source += src;
}

size_t ModuleSharedResources::liftSource(const Typeset::Selection& sel) {
    const size_t index = lifted_source_str_view.size();
    if(sel.isTextSelection()){
        std::string_view src = sel.strView();
        lifted_source_str_view.push_back(StringViewWrapper(lifted_source.size(), src.size()));
        lifted_source += src;
    }else{
        const std::string src = sel.str();
        lifted_source_str_view.push_back(StringViewWrapper(lifted_source.size(), src.size()));
        lifted_source += src;
    }

    return index;
}

void ModuleSharedResources::writeSettings(const Typeset::SettingsConstruct& construct, ParseNode pn) {
    parse_tree.setFlag(pn, settings_buffer.size());
    settings_buffer.push_back(reinterpret_cast<size_t>(&construct));
    construct.updates.writeToBuffer(settings_buffer);
}

Typeset::SettingsConstruct* ModuleSharedResources::getSettingsConstruct(ParseNode pn) const noexcept {
    return reinterpret_cast<Typeset::SettingsConstruct*>(settings_buffer[parse_tree.getFlag(pn)]);
}

SettingsDiffView ModuleSharedResources::getSettingsDiff(ParseNodePtr pn) const noexcept {
    return SettingsDiffView::fromBuffer(&settings_buffer[Code::ParseTree::getFlag(pn)+1]);
}

void ModuleSharedResources::writeSimplifications(ParseNode pn, std::string& out) const {
    ParseNode simplification = parse_tree.getSimplification(pn);
    if(simplification == pn || simplification == NONE) return;

    out += "\n = ";
    switch(parse_tree.getOp(simplification)){
        case Code::OP_INTEGER_LITERAL: vs.writeString(parse_tree.getFlag(pn), out); break;
        default: out += "NOT IMPLEMENTED";
    }
}

KiCAS2::Context* ModuleSharedResources::getCasContext() {
    if(cas_context == nullptr) cas_context = KiCAS2::createContext();

    return cas_context;
}

}
