#include "expr_literal.h"

namespace Forscape {

namespace Ast {

Expr* Literal::compile(CompilerEnv& env) {
    return this;
}

Value* Literal::interpretValue(ProgramData& runtime_env) {
    return value;
}

}

}
