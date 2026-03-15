#include "value_cas_expr.h"

#include "type_cas_expr.h"

namespace Forscape {

namespace Ast {

KiCASExpr* KiCASExpr::fromSymbol(KiCAS2::Context* context, std::string_view str){
    const KiCAS2::NodeIndex node = KiCAS2::createSymbol(context);
    return new KiCASExpr(context, node);
}

Type* KiCASExpr::type() const noexcept {
    return CAS_EXPR_TYPE;
}

void KiCASExpr::toString(std::string& out) const noexcept {
    KiCAS2::writeString(context, out, node);
}

}

}
