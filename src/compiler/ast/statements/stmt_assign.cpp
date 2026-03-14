#include "stmt_assign.h"

#include "forscape_common.h"
#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Assign::Assign(ParseNodePtr lhs_pn, Expr* lvalue, Expr* rvalue)
    : lhs_pn(lhs_pn), lvalue(lvalue), rvalue(rvalue) {}

void Assign::execute(ProgramData& runtime_env) {
    Value*& lval = lvalue->interpretLValue(runtime_env, lhs_pn);
    lval = rvalue->interpret(runtime_env);
}

}

}
