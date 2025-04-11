#include "06_interpreter.h"

#include "forscape_message.h"
#include "forscape_project.h"

namespace Forscape {

namespace Interpreter {

Value interpretExpr(const AbstractSyntaxTree& ast, AstNode node) {
    const auto data = ast.getConstStruct(node);

    switch (data.op) {
        case Code::OP_INTEGER_LITERAL:
        case Code::OP_DECIMAL_LITERAL:
        case Code::OP_SCIENTIFIC_LITERAL:
        case Code::OP_STRING:
            return data.value;

        default:
            return VALUE_NONE;  // DO THIS
    }
}

void interpretStmt(ProgramData& program_data, const AbstractSyntaxTree& ast, AstNode node) {
    const auto data = ast.getConstStruct(node);

    switch(data.op){
        case Code::OP_PRINT:{
            Message msg(MT_Print);
            msg.payload.str = valueToString(interpretExpr(ast, data.children[0]));
            program_data.msg_queue.enqueue(msg);
            break;
        }

        case Code::OP_BLOCK:
            for(size_t i = 0; i < data.num_children; i++)
                interpretStmt(program_data, ast, data.children[i]);
            break;

        default:
            // DO THIS
            return;
    }
}

void run(std::shared_ptr<ProgramData> program_data) {
    const AbstractSyntaxTree& ast = program_data->ast;
    interpretStmt(*program_data, ast, ast.getRoot());
    program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
}

}

}
