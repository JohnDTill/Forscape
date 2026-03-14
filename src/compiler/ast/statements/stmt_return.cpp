#include "stmt_return.h"

#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Return::Return(Expr* expr) : expr(expr) {}

Stmt* Return::compile(CompilerEnv& env) {
    expr = expr->compile(env);

    return this;
}

void Return::interpreterExecute(ProgramData& runtime_env) {
    Ast::Value* val = expr->interpretValue(runtime_env);
    runtime_env.ret_val = val;
}

}

}
