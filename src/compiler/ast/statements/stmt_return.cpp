#include "stmt_return.h"

#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Return::Return(Expr* expr) : expr(expr) {}

void Return::execute(ProgramData& runtime_env) {
    Ast::Value* val = expr->interpret(runtime_env);
    runtime_env.ret_val = val;
}

}

}
