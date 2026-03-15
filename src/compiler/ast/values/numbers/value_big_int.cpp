#include "value_big_int.h"

#include "type_big_int.h"

namespace Forscape {

namespace Ast {

BigInt* BigInt::fromString(std::string_view str) {
    return new BigInt(KiCAS2::fmpz_from_strview(str));
}

Type* BigInt::type() const noexcept {
    return BIG_INT_TYPE;
}

void BigInt::toString(std::string& out) const noexcept {
    KiCAS2::write_big_int(out, &val);
}

double BigInt::toFloat() const noexcept {
    return fmpz_get_d(&val);
}

}

}
