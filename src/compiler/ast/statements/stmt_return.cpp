#include "stmt_return.h"

#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Return::Return(Expr* expr) : expr(expr) {}

void Return::execute(ProgramData& runtime_env) {
    const Ast::Value* val = expr->evaluate(runtime_env);
    runtime_env.ret_val = val;
}

}

}
