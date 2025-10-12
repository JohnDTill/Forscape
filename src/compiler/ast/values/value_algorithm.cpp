#include "value_algorithm.h"

#include <type_algorithm.h>

namespace Forscape {

namespace Ast {

Algorithm::Algorithm(
        Stmt* body,
        const std::vector<Expr*>& parameters,
        const std::vector<Expr*>& referenceCaptures,
        const std::vector<Expr*>& valueCaptures)
    : body(body), parameters(parameters), referenceCaptures(referenceCaptures), valueCaptures(valueCaptures) {}

Type* Algorithm::type() const noexcept {
    return ALGORITHM_TYPE;
}

void Algorithm::toString(std::string& out) const noexcept {
    // DO THIS
}

}

}
