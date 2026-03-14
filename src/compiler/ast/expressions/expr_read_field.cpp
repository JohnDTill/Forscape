#include "expr_read_field.h"

#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

ReadField::ReadField(
        Expr* lhs,
        const ParseNodePtr accessor,
        const std::string_view& field_name,
        const Typeset::Selection& selection) noexcept
    : lhs(lhs), accessor(accessor), field_name(field_name), selection(selection) {}

Expr* ReadField::compile(CompilerEnv& env) {
    return this;  // TODO
}

Value* ReadField::interpretValue(ProgramData& runtime_env) {
    const Symbol* preresolved_symbol = reinterpret_cast<Symbol*>(Code::ParseTree::getFlag(accessor));
    // DO THIS: pick one condition!
    if(preresolved_symbol != nullptr
       && preresolved_symbol != reinterpret_cast<Symbol*>(NONE))
        return runtime_env.workspace.getValue(*preresolved_symbol);

    Value* lhs_val = lhs->interpretValue(runtime_env);

    return lhs_val->access(runtime_env, field_name, accessor);
}

Value*& ReadField::interpretLValue(ProgramData& runtime_env, ParseNodePtr) {
    const Symbol* preresolved_symbol = reinterpret_cast<Symbol*>(Code::ParseTree::getFlag(accessor));
    if(preresolved_symbol != nullptr) return runtime_env.workspace.getLValue(*preresolved_symbol);

    Value* lhs_val = lhs->interpretValue(runtime_env);

    return lhs_val->access(runtime_env, field_name, accessor);
}

}

}
