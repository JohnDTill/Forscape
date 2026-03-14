#include "type_big_rat.h"

#include <type_any.h>

namespace Forscape {

namespace Ast {

BigRatType* BIG_RAT_TYPE = new BigRatType();

const Type* BigRatType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
