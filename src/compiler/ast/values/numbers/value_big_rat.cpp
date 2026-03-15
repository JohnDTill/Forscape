#include "value_big_rat.h"

#include "type_big_rat.h"

namespace Forscape {

namespace Ast {

BigRat* BigRat::fromDecimal(std::string_view str) {
    return new BigRat(KiCAS2::fmpq_from_decimal_str(str));
}

BigRat* BigRat::fromScientific(std::string_view str) {
    return new BigRat(KiCAS2::fmpq_from_scientific_str(str));
}

Type* BigRat::type() const noexcept {
    return BIG_RAT_TYPE;
}

void BigRat::toString(std::string& out) const noexcept {
    KiCAS2::write_big_rational(out, &val);
}

double BigRat::toFloat() const noexcept {
    return fmpq_get_d(&val);
}

}

}
