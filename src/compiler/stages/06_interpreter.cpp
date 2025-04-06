#include "06_interpreter.h"

#include "forscape_message.h"
#include "forscape_project.h"

namespace Forscape {

namespace Interpreter {

void run(std::shared_ptr<ProgramData> program_data) {

    // DO THIS

    program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
}

}

}
