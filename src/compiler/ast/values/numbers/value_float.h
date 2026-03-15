#ifndef FORSCAPE_VALUE_FLOAT_H
#define FORSCAPE_VALUE_FLOAT_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Float : public Value {
public:
    const double val;
    Float(double val) noexcept : val(val) {}
    Float(std::string_view str) noexcept;

    virtual Type* type() const noexcept override;

    virtual void toString(std::string& out) const noexcept override;

    virtual bool isAddable() const noexcept override { return true; }

    virtual double toFloat() const noexcept override;
};

}

}

#endif  // #define FORSCAPE_VALUE_FLOAT_H
