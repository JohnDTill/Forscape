#include "expr_this_member_from_field.h"

#include "forscape_program_data.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

ReadThisMemberFromField::ReadThisMemberFromField(
        std::string_view field, const Typeset::Selection& sel, Expr* fallback) noexcept
    : field(field), sel(sel), fallback(fallback) {}

Expr* ReadThisMemberFromField::compile(CompilerEnv& env) {
    return this;  // TODO
}

Value* ReadThisMemberFromField::interpretValue(ProgramData& runtime_env) {
    Value* value = runtime_env.activeObjectReference().accessOptional(runtime_env, field);

    if(value == nullptr){
        if(fallback) return fallback->interpretValue(runtime_env);
        else runtime_env.terminateWithRuntimeError(Error(sel, Code::BAD_READ));
    }

    return value;
}

Value*& ReadThisMemberFromField::interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) {
    Value*& value = runtime_env.activeObjectReference().accessOptional(runtime_env, field);

    if(value == nullptr){
        if(fallback) return fallback->interpretLValue(runtime_env, pn);
        else runtime_env.terminateWithRuntimeError(Error(sel, Code::BAD_READ));
    }

    return value;
}

}

}
