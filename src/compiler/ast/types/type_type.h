#ifndef FORSCAPE_TYPE_TYPE_H
#define FORSCAPE_TYPE_TYPE_H

#include <type_any.h>

namespace Forscape {

namespace Ast {

/// This is the type reached at the end of the `type()` chain.
class TypeType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern TypeType* TYPE_TYPE;

}

}

#endif  // #define FORSCAPE_TYPE_TYPE_H
