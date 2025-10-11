#include "type_any.h"

namespace Forscape {

namespace Ast {

AnyType* ANY_TYPE = new AnyType();

const Type* AnyType::parentType() const noexcept {
    return nullptr;
}

}

}
