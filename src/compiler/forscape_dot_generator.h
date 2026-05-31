#ifndef FORSCAPE_DOT_GENERATOR_H
#define FORSCAPE_DOT_GENERATOR_H

#include "forscape_parse_tree.h"
#include "forscape_project.h"
#include "forscape_token.h"
#include "forscape_typesystem.h"

namespace Forscape {

class DotGenerator {
private:
    const std::vector<Token> tokens;
    const Code::ParseTree& ast;
    const TypeSystem& ts;
    const ValueSystem& vs;

    union {
        const Code::SymbolTable* sym_table;
        const GlobalInfo* global_info;
    } sym_info;

    const bool is_module;

    std::unordered_map<ParseNode, size_t> parse_node_to_dot_node_map;
    size_t num_nodes = 0;

    std::string& dot_str;

    const Project& project;

public:
    DotGenerator(const ModuleSharedResources& rsc, std::string& dot_str) noexcept;
    DotGenerator(const Project& project, const ProgramData& data, const GlobalInfo& info, std::string& dot_str) noexcept;
    void write();

private:
    void buildDot(ParseNode pn);
    void writeType(ParseNode pn);
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_DOT_GENERATOR_H
