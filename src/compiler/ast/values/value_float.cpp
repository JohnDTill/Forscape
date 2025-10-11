#include "value_float.h"

#include <type_float.h>

namespace Forscape {

namespace Ast {

Type* Float::type() const noexcept {
    return FLOAT_TYPE;
}

void Float::toString(std::string& out) const noexcept {
    out += std::to_string(val);
}

}

}
