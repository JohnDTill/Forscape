#include "forscape_thread_shared_resources.h"

namespace Forscape {

ModuleSharedResources::ModuleSharedResources() noexcept
    : symbol_table(parse_tree) {}

std::string_view ModuleSharedResources::getSource(ParseNodePtr pn) const noexcept {
    const size_t index = Code::ParseTree::getFlag(pn);
    const auto [offset, sze] = number_literal_str_view[index];
    return std::string_view(&number_literals[offset], sze);
}

void ModuleSharedResources::liftSource(ParseNode pn) {
    parse_tree.setFlag(pn, number_literal_str_view.size());
    std::string_view src = parse_tree.strView(pn);
    number_literal_str_view.push_back({number_literals.size(), src.size()});
    number_literals += src;
}

void ModuleSharedResources::liftSourcePhrase(ParseNode pn) {
    parse_tree.setFlag(pn, number_literal_str_view.size());
    const std::string src = parse_tree.str(pn);
    number_literal_str_view.push_back({number_literals.size(), src.size()});
    number_literals += src;
}

}
