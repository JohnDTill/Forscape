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

Value* Algorithm::call(const std::vector<const Value*>& args) const {
    // DO THIS: supplement args with default args
    // DO THIS: parse keyword args
    // DO THIS: create a new stack frame
    // DO THIS: handle closures
    // DO THIS: invoke the call
    // DO THIS: remove the stack frame
}

}

}
