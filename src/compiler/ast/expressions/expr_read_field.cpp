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

const Value* ReadField::evaluate(ProgramData& runtime_env) {
    const Symbol* preresolved_symbol = reinterpret_cast<Symbol*>(Code::ParseTree::getFlag(accessor));

    if(preresolved_symbol != nullptr)
        return runtime_env.workspace.getValue(*preresolved_symbol);

    Error error(selection, Code::ErrorCode::MODULE_FIELD_NOT_FOUND);
    runtime_env.terminateWithRuntimeError(error);

    // const Value* lhs_val = lhs->evaluate(runtime_env);

    return nullptr;
}

}

}
