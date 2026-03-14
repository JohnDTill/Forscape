#include "value_big_rat.h"

#include "type_big_rat.h"

namespace Forscape {

namespace Ast {

BigRat::BigRat(std::string_view str) : val(KiCAS2::fmpq_from_decimal_str(str)) {}

Type* BigRat::type() const noexcept {
    return BIG_RAT_TYPE;
}

void BigRat::toString(std::string& out) const noexcept {
    KiCAS2::write_big_rational(out, &val);
}

}

}
