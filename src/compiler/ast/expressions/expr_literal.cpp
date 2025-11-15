#include "expr_literal.h"

namespace Forscape {

namespace Ast {

Value* Literal::evaluate(ProgramData& runtime_env) {
    return value;
}

}

}
