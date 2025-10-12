#include "expr_literal.h"

namespace Forscape {

namespace Ast {

const Value* Literal::evaluate(ProgramData& runtime_env) {
    return value;
}

}

}
