#ifndef FORSCAPE_BIG_RAT_H
#define FORSCAPE_BIG_RAT_H

#include <ast_template.h>
#include <ki_cas_big_num_wrapper.h>

namespace Forscape {

namespace Ast {

class BigRat : public Value {
public:
    const fmpq val;
    BigRat(const fmpq val) noexcept : val(val) {}
    static BigRat* fromDecimal(std::string_view str);
    static BigRat* fromScientific(std::string_view str);

    virtual Type* type() const noexcept override;

    virtual void toString(std::string& out) const noexcept override;

    virtual double toFloat() const noexcept override;
};

}

}

#endif  // #define FORSCAPE_BIG_RAT_H
