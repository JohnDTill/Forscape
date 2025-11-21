#ifndef FORSCAPE_VALUE_OBJECT_H
#define FORSCAPE_VALUE_OBJECT_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Class;

class Object : public Value {
private:
    const Class& class_declaration;
    std::vector<Value*> members;
    friend Class;

public:
    Object(const Class& class_declaration);
    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;

    virtual Value*& access(
        ProgramData& runtime_env,
        std::string_view field_name,
        const ParseNodePtr accessor_pn) override;

    Value*& accessOptional(const ProgramData& runtime_env, std::string_view field_name) noexcept;

    Value* memberFromIndex(MemberIndex index) noexcept;

    Value*& memberLvalueFromIndex(MemberIndex index) noexcept;
};

}

}

#endif  // #define FORSCAPE_VALUE_OBJECT_H
