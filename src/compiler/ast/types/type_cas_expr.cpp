#include "type_cas_expr.h"

#include <type_any.h>

namespace Forscape {

namespace Ast {

CasExprType* CAS_EXPR_TYPE = new CasExprType();

const Type* CasExprType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
