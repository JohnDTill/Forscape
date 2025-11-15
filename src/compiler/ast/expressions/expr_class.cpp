#include "expr_class.h"

#include "value_class.h"

namespace Forscape {

namespace Ast {

ClassExpr::ClassExpr(const std::vector<Stmt*>& members) : members(members) {}

const Value* ClassExpr::evaluate(ProgramData& runtime_env){
    // DO THIS
    FORSCAPE_UNORDERED_MAP<std::string_view, Symbol*> members;
    return new Class(members);
}

}

}
