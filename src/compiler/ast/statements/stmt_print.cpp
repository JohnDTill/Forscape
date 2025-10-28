#include "stmt_print.h"

#include <forscape_message.h>
#include <forscape_project.h>

namespace Forscape {

namespace Ast {

Print::Print(const std::vector<Expr*>& children)
    : children(children) {}

void Print::execute(ProgramData& runtime_env) {
    Message msg(MT_Print);
    // DO THIS: this should have an efficient design... which doesn't leak!
    std::string* str = new std::string;
    for(Expr* child : children){
        std::cout << "Child: " << child << std::endl;
        std::string out;
        const Ast::Value* val = child->evaluate(runtime_env);
        std::cout << "Val: " << val << std::endl;
        val->toString(out);
        std::cout << out << std::endl;
        child->evaluate(runtime_env)->toString(*str);
    }
    msg.payload.str = *str;
    runtime_env.msg_queue.enqueue(msg);
}

}

}
