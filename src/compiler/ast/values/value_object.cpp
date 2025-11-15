#include "value_object.h"

namespace Forscape {

namespace Ast {

Object::Object(const Class& class_declaration)
    : class_declaration(class_declaration) {}

Type* Object::type() const noexcept {
    return nullptr;  // DO THIS
}

void Object::toString(std::string& out) const noexcept {
    out += "object";  // DO THIS
}

const Value* Object::access(
        ProgramData& runtime_env,
        std::string_view field_name,
        const ParseNodePtr accessor_pn) const {
    // DO THIS
    return nullptr;
}

}

}
