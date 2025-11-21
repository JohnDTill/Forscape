#include "value_object.h"

#include "forscape_program_data.h"
#include "value_class.h"

namespace Forscape {

namespace Ast {

Object::Object(const Class& class_declaration)
    : class_declaration(class_declaration) {
    members.resize(class_declaration.numMembers());
}

Type* Object::type() const noexcept {
    return nullptr;  // DO THIS
}

void Object::toString(std::string& out) const noexcept {
    out += "object";  // DO THIS
}

Value*& Object::access(
        ProgramData& runtime_env,
        std::string_view field_name,
        const ParseNodePtr accessor_pn) {
    const MemberIndex index = class_declaration.getMemberIndex(field_name);
    if(index == NONE) runtime_env.terminateWithRuntimeError(
        Error(Code::ParseTree::getSelection(accessor_pn), Code::ErrorCode::MODULE_FIELD_NOT_FOUND));

    return members[index];
}

Value*& Object::accessOptional(std::string_view field_name) noexcept {
    const MemberIndex index = class_declaration.getMemberIndex(field_name);
    static Value* NOT_FOUND = nullptr;

    return (index == NONE) ? NOT_FOUND : members[index];
}

Value* Object::memberFromIndex(MemberIndex index) noexcept {
    assert(index < members.size());
    return members[index];
}

Value*& Object::memberLvalueFromIndex(MemberIndex index) noexcept {
    assert(index < members.size());
    return members[index];
}

}

}
