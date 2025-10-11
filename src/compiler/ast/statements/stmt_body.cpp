#include "stmt_body.h"

#include "forscape_common.h"

namespace Forscape {

namespace Ast {

AstNode* Body::compile() {
    for(AstNode*& node : children) node = node->compile();

    // Remove NO_OPs
    children.erase(std::remove(children.begin(), children.end(), nullptr), children.end());

    return this;
}

void Body::execute(ProgramData& runtime_env) {
    for(AstNode* node : children) debug_cast<Stmt*>(node)->execute(runtime_env);
}

}

}
