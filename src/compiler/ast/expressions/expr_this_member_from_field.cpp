#include "expr_this_member_from_field.h"

#include "forscape_program_data.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

ReadThisMemberFromField::ReadThisMemberFromField(std::string_view field, const Typeset::Selection& sel) noexcept
    : field(field), sel(sel) {}

Value* ReadThisMemberFromField::evaluate(ProgramData& runtime_env) {
    Value* value = runtime_env.activeObjectReference().accessOptional(field);

    if(value == nullptr) runtime_env.terminateWithRuntimeError(Error(sel, Code::BAD_READ));

    return value;
}

Value*& ReadThisMemberFromField::getLValue(ProgramData& runtime_env, ParseNodePtr) {
    Value*& value = runtime_env.activeObjectReference().accessOptional(field);

    if(value == nullptr) runtime_env.terminateWithRuntimeError(Error(sel, Code::BAD_READ));

    return value;
}

}

}
