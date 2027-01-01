#ifndef FORSCAPE_MESSAGE_H
#define FORSCAPE_MESSAGE_H

#include "forscape_error.h"
#include <string>

namespace Forscape {

enum MessageType {
    MT_CompilationCompleted,
    MT_Error,
    MT_ProgramFinished,
    MT_ProgramStopped,
    MT_Print,
};

union MessagePayload {
    void* nothing_to_allow_default_construction;
    std::string* str;
    Error* error;
};

// A class to generalise data passed from the computation thread to the GUI thread
struct Message {
    MessageType type;
    MessagePayload payload = { .nothing_to_allow_default_construction = nullptr };

    Message() noexcept = default;
    Message(const Message&) noexcept = default;
    Message(Message&&) noexcept = default;
    Message& operator=(const Message&) noexcept = default;

    Message(MessageType type) noexcept : type(type) {}
    // ~Message() noexcept { if(type==MT_Error) delete payload.error; }
    // EVENTUALLY: memory handling is a pain here
};

}

#endif  // #ifndef FORSCAPE_MESSAGE_H
