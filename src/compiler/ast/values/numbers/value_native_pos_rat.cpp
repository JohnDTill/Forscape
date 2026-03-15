#include "value_native_pos_rat.h"

#include "type_native_pos_rat.h"
#include "value_float.h"

namespace Forscape {

namespace Ast {

Value* NativePosRat::fromDecimal(std::string_view str) {
    KiCAS2::NativeRational val;
    if(ckd_strdecimal2rat(&val, str) == false) return new NativePosRat(val);
    else return new Float(str);
}

Value* NativePosRat::fromScientific(std::string_view str) {
    KiCAS2::NativeRational val;
    if(ckd_strscientific2rat(&val, str) == false) return new NativePosRat(val);
    else return new Float(str);
}

Type* NativePosRat::type() const noexcept {
    return NATIVE_POS_RAT_TYPE;
}

void NativePosRat::toString(std::string& out) const noexcept {
    KiCAS2::write_native_rational(out, val);
}

double NativePosRat::toFloat() const noexcept {
    return val;
}

}

}
