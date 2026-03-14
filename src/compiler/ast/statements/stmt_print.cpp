#include "stmt_print.h"

#include <forscape_message.h>
#include <forscape_project.h>
#include "stmt_no_op.h"

namespace Forscape {

namespace Ast {

Print::Print(const std::vector<Expr*>& children)
    : children(children) {}

Stmt* Print::compile(CompilerEnv& env) {
    for(size_t i = 0; i < children.size(); i++) children[i] = children[i]->compile(env);

    // TODO
    // children.erase(std::remove(children.begin(), children.end(), EMPTY_STRING), children.end());

    switch (children.size()) {
        case 0: return NO_OP;
        default: return this;
    }
}

void Print::interpreterExecute(ProgramData& runtime_env) {
    Message msg(MT_Print);
    // DO THIS: this should have an efficient design... which doesn't leak!
    std::string* str = new std::string;
    for(Expr* child : children)
        child->interpretValue(runtime_env)->toString(*str);
    *str += '\n';  // DO THIS: remove
    msg.payload.str = *str;
    runtime_env.msg_queue.enqueue(msg);
}

}

}
