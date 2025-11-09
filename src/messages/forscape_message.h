#ifndef FORSCAPE_MESSAGE_H
#define FORSCAPE_MESSAGE_H

#include <string>

namespace Forscape {

enum MessageType {
    MT_CompilationCompleted,
    MT_Error,
    MT_ProgramFinished,
    MT_Print,
};

union MessagePayload {
    void* nothing_to_allow_default_construction;
    std::string_view str;
};

// A class to generalise data passed from the computation thread to the GUI thread
struct Message {
    MessageType type;
    MessagePayload payload = { nullptr };

    Message() noexcept = default;
    Message(const Message&) noexcept = default;
    Message(Message&&) noexcept = default;
    Message& operator=(const Message&) noexcept = default;

    Message(MessageType type) noexcept : type(type) {}
};

}

#endif  // #ifndef FORSCAPE_MESSAGE_H
