#ifndef FORSCAPE_TYPE_ALGORITHM_H
#define FORSCAPE_TYPE_ALGORITHM_H

#include <type_any.h>

namespace Forscape {

namespace Ast {

class AlgorithmType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern AlgorithmType* ALGORITHM_TYPE;

}

}

#endif  // #define FORSCAPE_TYPE_ALGORITHM_H
