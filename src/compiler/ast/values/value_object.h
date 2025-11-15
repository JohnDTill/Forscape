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

public:
    Object(const Class& class_declaration);
    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;

    virtual const Value* access(
        ProgramData& runtime_env,
        std::string_view field_name,
        const ParseNodePtr accessor_pn) const override;
};

}

}

#endif  // #define FORSCAPE_VALUE_OBJECT_H
