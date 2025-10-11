#include "type_float.h"

#include <type_any.h>

namespace Forscape {

namespace Ast {

FloatType* FLOAT_TYPE = new FloatType();

const Type* FloatType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
