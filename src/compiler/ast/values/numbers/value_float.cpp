#include "value_float.h"

#include "ki_cas_native_float.h"
#include <type_float.h>

namespace Forscape {

namespace Ast {

Float::Float(std::string_view str) noexcept : val(KiCAS2::strdecimal2floatingpoint(str)) {
    std::cout << "Constructed " << str << " => " << val << std::endl;
}

Type* Float::type() const noexcept {
    return FLOAT_TYPE;
}

void Float::toString(std::string& out) const noexcept {
    KiCAS2::write_float(out, val);
}

double Float::toFloat() const noexcept {
    return val;
}

}

}
