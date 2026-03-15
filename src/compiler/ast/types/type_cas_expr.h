#ifndef FORSCAPE_CAS_EXPR_TYPE_H
#define FORSCAPE_CAS_EXPR_TYPE_H

#include <type_any.h>

namespace Forscape {

namespace Ast {

class CasExprType : public Type {
public:
    virtual const Type* parentType() const noexcept override;
};

extern CasExprType* CAS_EXPR_TYPE;

}

}

#endif  // #define FORSCAPE_CAS_EXPR_TYPE_H
