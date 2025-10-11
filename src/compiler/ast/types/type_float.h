#ifndef FORSCAPE_TYPE_FLOAT_H
#define FORSCAPE_TYPE_FLOAT_H

#include <type_any.h>

namespace Forscape {

namespace Ast {

class FloatType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern FloatType* FLOAT_TYPE;

}

}

#endif  // #define FORSCAPE_TYPE_FLOAT_H
