#include "stmt_block.h"

#include "forscape_common.h"
#include "stmt_no_op.h"

namespace Forscape {

namespace Ast {

Block::Block(const std::vector<Stmt*>& children) : children(children) {}

Stmt* Block::compile(CompilerEnv& env) {
    for(size_t i = 0; i < children.size(); i++) children[i] = children[i]->compile(env);
    children.erase(std::remove(children.begin(), children.end(), NO_OP), children.end());

    switch (children.size()) {
        case 0: return NO_OP;
        case 1: return children.front();
        default: return this;
    }
}

void Block::interpreterExecute(ProgramData& runtime_env) {
    for(Stmt* stmt : children) stmt->interpreterExecute(runtime_env);
}

}

}
