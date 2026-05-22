#include "06_interpreter.h"

#include "forscape_message.h"
#include "forscape_program_data.h"
#include "forscape_vm.h"

namespace Forscape {

namespace Interpreter {

void run(std::shared_ptr<ProgramData> program_data) {
    try {
        VirtualMachine vm(program_data->ast, program_data->ts, program_data->vs, *program_data);
        vm.run();

        program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
    }catch(const RuntimeError&){
        // DO NOTHING
        // Error reporting to the main thread is handled before throwing an exception.
        // The purpose of the exception is only to halt execution and unwind the stack
        // to call destructors and free allocated memory.
    }
}

}

}
