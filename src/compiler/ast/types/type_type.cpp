#include "type_type.h"

namespace Forscape {

namespace Ast {

TypeType* TYPE_TYPE = new TypeType();

const Type* TypeType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
