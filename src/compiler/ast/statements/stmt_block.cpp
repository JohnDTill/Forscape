#include "stmt_block.h"

#include "forscape_common.h"

namespace Forscape {

namespace Ast {

Block::Block(const std::vector<Stmt*>& children) : children(children) {}

void Block::execute(ProgramData& runtime_env) {
    for(Stmt* stmt : children) stmt->execute(runtime_env);
}

}

}
