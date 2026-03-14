#include "type_big_int.h"

#include <type_any.h>

namespace Forscape {

namespace Ast {

BigIntType* BIG_INT_TYPE = new BigIntType();

const Type* BigIntType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
