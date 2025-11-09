#include "06_interpreter.h"

#include "forscape_message.h"
#include "forscape_program_data.h"

namespace Forscape {

namespace Interpreter {

void run(std::shared_ptr<ProgramData> program_data) {    
    try {
        program_data->ast_root->execute(*program_data.get());
        program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
    }catch(const RuntimeError&){
        // DO NOTHING
        // Error reporting to the main thread is handled before throwing an exception.
        // The purpose of the exception is only to halt execution and unwind the stack.

        #ifndef NDEBUG
        std::cout << "Program halted due to user program error" << std::endl;
        #endif
    }
}

}

}
