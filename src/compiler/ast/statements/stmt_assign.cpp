#include "stmt_assign.h"

#include "forscape_common.h"
#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Assign::Assign(ParseNodePtr lhs_pn, Expr* lvalue, Expr* rvalue)
    : lhs_pn(lhs_pn), lvalue(lvalue), rvalue(rvalue) {}

Stmt* Assign::compile(CompilerEnv& env) {
    // TODO: if LHS is unused or re-assigned before use, return an expression statement for the RHS

    // Simplify the RHS
    rvalue = rvalue->compile(env);

    return this;
}

void Assign::interpreterExecute(ProgramData& runtime_env) {
    Value*& lval = lvalue->interpretLValue(runtime_env, lhs_pn);
    lval = rvalue->interpretValue(runtime_env);
}

}

}
