#ifndef FORSCAPE_VALUE_CLASS_H
#define FORSCAPE_VALUE_CLASS_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Class : public Value {
public:
    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;
};

}

}

#endif  // #define FORSCAPE_VALUE_CLASS_H
