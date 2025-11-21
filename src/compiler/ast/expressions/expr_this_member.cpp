#include "expr_this_member.h"

#include "forscape_program_data.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

ReadThisMember::ReadThisMember(size_t offset) noexcept
    : offset(offset) {}

Value* ReadThisMember::evaluate(ProgramData& runtime_env) {
    Object& object = runtime_env.activeObjectReference();

    return object.memberFromIndex(offset);
}

Value*& ReadThisMember::getLValue(ProgramData& runtime_env, ParseNodePtr pn) {
    Object& object = runtime_env.activeObjectReference();

    return object.memberLvalueFromIndex(offset);
}

}

}
