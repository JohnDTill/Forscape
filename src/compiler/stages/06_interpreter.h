#ifndef FORSCAPE_INTERPRETER_H
#define FORSCAPE_INTERPRETER_H

#include <forscape_common.h>

namespace Forscape {

struct ProgramData;

namespace Interpreter {

void run(std::shared_ptr<ProgramData> program_data);

}

}

#endif  // #ifndef FORSCAPE_INTERPRETER_H
