#ifndef FORSCAPE_TYPE_BIG_INT_H
#define FORSCAPE_TYPE_BIG_INT_H

#include <type_any.h>

namespace Forscape {

namespace Ast {

class BigIntType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern BigIntType* BIG_INT_TYPE;

}

}

#endif  // #define FORSCAPE_TYPE_BIG_INT_H
