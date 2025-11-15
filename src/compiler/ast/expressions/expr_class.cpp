#include "expr_class.h"

#include "value_class.h"

namespace Forscape {

namespace Ast {

ClassExpr::ClassExpr(
        const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map)
    : member_map(member_map) {}

Value* ClassExpr::evaluate(ProgramData& runtime_env){
    // DO THIS: resolve inheritance
    return new Class(member_map);
}

}

}
