#ifndef FORSCAPE_VM_H
#define FORSCAPE_VM_H

#include "forscape_message.h"
#include "forscape_vm_value.h"
#include "readerwriterqueue/readerwriterqueue.h"
#include <cstddef>

namespace Forscape {

inline constexpr std::byte BOP_PRINT {0};
inline constexpr std::byte BOP_ADD {1};
inline constexpr std::byte BOP_LITERAL {2};

class VirtualMachine {
private:
    std::byte* ip;  // Instruction pointer
    std::vector<VmValue> stack;
    moodycamel::ReaderWriterQueue<Message>* msg_queue;  // Asynchronous communication to IDE

    void advance();
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_VM_H
