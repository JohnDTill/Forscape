#ifndef FORSCAPE_TYPE_ANY_H
#define FORSCAPE_TYPE_ANY_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class AnyType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern AnyType* ANY_TYPE;

}

}

#endif  // #define FORSCAPE_TYPE_ANY_H
