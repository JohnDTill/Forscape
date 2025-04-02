#include "forscape_thread_shared_resources.h"

namespace Forscape {

ModuleSharedResources::ModuleSharedResources() noexcept
    : symbol_table(parse_tree) {}

void ModuleSharedResources::updateParseTreeAndSymbolTableToUsePtrs() noexcept {
    parse_tree.finalise();
    symbol_table.finalize();

    for(ParseNode pn : lifted_source_nodes){
        const size_t src_str_view_index = parse_tree.getFlag(pn);
        assert(src_str_view_index < lifted_source_str_view.size());
        parse_tree.setFlag(pn, reinterpret_cast<size_t>(&lifted_source_str_view[src_str_view_index]));
    }

    for(std::pair<size_t, size_t>& map : lifted_source_str_view)
        map.first = reinterpret_cast<size_t>(lifted_source.data() + map.first);
}

std::string_view ModuleSharedResources::getSource(ParseNodePtr pn) noexcept {
    const auto [str, sze] = *reinterpret_cast<std::pair<const char*, size_t>*>(Code::ParseTree::getFlag(pn));
    return std::string_view(str, sze);
}

void ModuleSharedResources::liftSource(ParseNode pn) {
    parse_tree.setFlag(pn, lifted_source_str_view.size());
    std::string_view src = parse_tree.strView(pn);
    lifted_source_str_view.push_back({lifted_source.size(), src.size()});
    lifted_source += src;
    lifted_source_nodes.push_back(pn);
}

void ModuleSharedResources::liftSourcePhrase(ParseNode pn) {
    parse_tree.setFlag(pn, lifted_source_str_view.size());
    const std::string src = parse_tree.str(pn);
    lifted_source_str_view.push_back({lifted_source.size(), src.size()});
    lifted_source += src;
    lifted_source_nodes.push_back(pn);
}

}
