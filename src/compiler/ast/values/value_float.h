#ifndef FORSCAPE_FLOAT_ALGORITHM_H
#define FORSCAPE_FLOAT_ALGORITHM_H

#include <ast_template.h>

#include <iostream>

namespace Forscape {

namespace Ast {

class Float : public Value {
public:
    const double val;
    Float(double val) noexcept : val(val) {}
    Float(std::string_view val) : val(std::stod(val.data())) {}

    virtual Type* type() const noexcept override;

    virtual void toString(std::string& out) const noexcept override;
};

}

}

#endif  // #define FORSCAPE_FLOAT_ALGORITHM_H
