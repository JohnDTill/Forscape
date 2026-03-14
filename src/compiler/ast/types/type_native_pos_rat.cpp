#include "type_native_pos_rat.h"

#include <type_any.h>

namespace Forscape {

namespace Ast {

NativePosRatType* NATIVE_POS_RAT_TYPE = new NativePosRatType();

const Type* NativePosRatType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
