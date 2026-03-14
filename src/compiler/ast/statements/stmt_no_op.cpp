#include "stmt_no_op.h"

namespace Forscape {

namespace Ast {

NoOp* NO_OP = new NoOp();

Stmt* NoOp::compile(CompilerEnv& env) {
    return this;
}

void NoOp::interpreterExecute(ProgramData& runtime_env) {
    // DO NOTHING

    // DO THIS
    // assert(false);  // The compiler has not done a good job if it emits a program with no-ops
}

}

}
