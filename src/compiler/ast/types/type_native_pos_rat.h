#ifndef FORSCAPE_TYPE_NATIVE_POS_RAT_H
#define FORSCAPE_TYPE_NATIVE_POS_RAT_H

#include <type_any.h>

namespace Forscape {

namespace Ast {

class NativePosRatType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern NativePosRatType* NATIVE_POS_RAT_TYPE;

}

}

#endif  // #define FORSCAPE_TYPE_NATIVE_POS_RAT_H
