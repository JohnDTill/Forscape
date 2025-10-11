#include "expr_literal.h"

namespace Forscape {

namespace Ast {

AstNode* Literal::compile() {
    return this;
}

const Value* Literal::evaluate(const ProgramData& runtime_env) {
    return value;
}

const Type* Literal::getTypeConstraint(const ProgramData& runtime_env){
    return value->type();
}

}

}
