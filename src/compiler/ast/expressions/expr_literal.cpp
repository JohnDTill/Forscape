#include "expr_literal.h"

namespace Forscape {

namespace Ast {

Value* Literal::interpret(ProgramData& runtime_env) {
    return value;
}

}

}
