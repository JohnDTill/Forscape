#include "expr_this_member.h"

#include "forscape_program_data.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

ReadThisMember::ReadThisMember(std::string_view identifier) noexcept
    : identifier(identifier) {}

Value* ReadThisMember::interpret(ProgramData& runtime_env) {
    return runtime_env.activeObjectReference().accessOptional(runtime_env, identifier);
}

Value*& ReadThisMember::interpretLValue(ProgramData& runtime_env, ParseNodePtr) {
    return runtime_env.activeObjectReference().accessOptional(runtime_env, identifier);
}

}

}
