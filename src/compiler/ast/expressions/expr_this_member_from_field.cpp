#include "expr_this_member_from_field.h"

#include "forscape_program_data.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

ReadThisMemberFromField::ReadThisMemberFromField(
        std::string_view field, const Typeset::Selection& sel, Expr* fallback) noexcept
    : field(field), sel(sel), fallback(fallback) {}

Value* ReadThisMemberFromField::evaluate(ProgramData& runtime_env) {
    Value* value = runtime_env.activeObjectReference().accessOptional(runtime_env, field);

    if(value == nullptr){
        if(fallback) return fallback->evaluate(runtime_env);
        else runtime_env.terminateWithRuntimeError(Error(sel, Code::BAD_READ));
    }

    return value;
}

Value*& ReadThisMemberFromField::getLValue(ProgramData& runtime_env, ParseNodePtr pn) {
    Value*& value = runtime_env.activeObjectReference().accessOptional(runtime_env, field);

    if(value == nullptr){
        if(fallback) return fallback->getLValue(runtime_env, pn);
        else runtime_env.terminateWithRuntimeError(Error(sel, Code::BAD_READ));
    }

    return value;
}

}

}
