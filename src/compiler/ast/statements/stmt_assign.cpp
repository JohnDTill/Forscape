#include "stmt_assign.h"

#include "forscape_common.h"
#include "forscape_project.h"

namespace Forscape {

namespace Ast {

Assign::Assign(AstNode* lvalue, AstNode* rvalue) {
    children.push_back(lvalue);
    children.push_back(rvalue);
}

AstNode* Assign::compile() {
    return this;  // DO THIS
}

void Assign::execute(ProgramData& runtime_env) {
    size_t value_index = debug_cast<Expr*>(children[0])->getLValue(runtime_env);
    runtime_env.symbol_instances[value_index].value =
        debug_cast<Expr*>(children[1])->evaluate(runtime_env);
}

}

}
