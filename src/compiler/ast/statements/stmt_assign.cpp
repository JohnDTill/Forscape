#include "stmt_assign.h"

#include "forscape_common.h"
#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Assign::Assign(Expr* lvalue, Expr* rvalue)
    : lvalue(lvalue), rvalue(rvalue) {}

void Assign::execute(ProgramData& runtime_env) {
    const Value*& lval = lvalue->getLValue(runtime_env);
    lval = rvalue->evaluate(runtime_env);
}

}

}
