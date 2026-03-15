#ifndef FORSCAPE_CAS_EXPR_H
#define FORSCAPE_CAS_EXPR_H

#include <ast_template.h>
#include <ki_cas_2.h>

namespace Forscape {

namespace Ast {

class KiCASExpr : public Value {
public:
    KiCAS2::Context* context;  // toString should also have access to resources, but caching this is easier for now
    const KiCAS2::NodeIndex node;
    KiCASExpr(KiCAS2::Context* context, KiCAS2::NodeIndex node) noexcept : context(context), node(node) {}
    static KiCASExpr* fromSymbol(KiCAS2::Context* context, std::string_view str);

    virtual Type* type() const noexcept override;

    virtual void toString(std::string& out) const noexcept override;
};

}

}

#endif  // #define FORSCAPE_VALUE_FLOAT_H
