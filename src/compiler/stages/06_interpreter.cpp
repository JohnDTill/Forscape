#include "06_interpreter.h"

#include "forscape_message.h"
#include "forscape_program_data.h"

namespace Forscape {

namespace Interpreter {

void run(std::shared_ptr<ProgramData> program_data) {
    program_data->ast_root->execute(*program_data.get());
    program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
}

}

}
