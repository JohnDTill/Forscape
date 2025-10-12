#include "type_algorithm.h"

namespace Forscape {

namespace Ast {

AlgorithmType* ALGORITHM_TYPE = new AlgorithmType();

const Type* AlgorithmType::parentType() const noexcept {
    return ANY_TYPE;
}

}

}
