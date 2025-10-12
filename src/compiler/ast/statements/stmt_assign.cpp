#include "stmt_assign.h"

#include "forscape_common.h"
#include "forscape_project.h"

namespace Forscape {

namespace Ast {

Assign::Assign(Expr* lvalue, Expr* rvalue)
    : lvalue(lvalue), rvalue(rvalue) {}

void Assign::execute(ProgramData& runtime_env) {
    size_t value_index = lvalue->getLValue(runtime_env);
    runtime_env.symbol_instances[value_index].value =
        debug_cast<Expr*>(rvalue)->evaluate(runtime_env);
}

}

}
