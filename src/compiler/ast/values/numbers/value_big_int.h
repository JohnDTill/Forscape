#ifndef FORSCAPE_BIG_INT_H
#define FORSCAPE_BIG_INT_H

#include <ast_template.h>
#include <ki_cas_big_num_wrapper.h>

namespace Forscape {

namespace Ast {

class BigInt : public Value {
public:
    const fmpz val;
    BigInt(const fmpz val) noexcept : val(val) {}
    static BigInt* fromString(std::string_view str);

    virtual Type* type() const noexcept override;

    virtual void toString(std::string& out) const noexcept override;

    virtual double toFloat() const noexcept override;
};

}

}

#endif  // #define FORSCAPE_BIG_INT_H
