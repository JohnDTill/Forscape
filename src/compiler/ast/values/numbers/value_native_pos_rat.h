#ifndef FORSCAPE_NATIVE_POS_RAT_H
#define FORSCAPE_NATIVE_POS_RAT_H

#include <ast_template.h>
#include <ki_cas_native_rational.h>

namespace Forscape {

namespace Ast {

class NativePosRat : public Value {
public:
    const KiCAS2::NativeRational val;
    NativePosRat(KiCAS2::NativeRational val) noexcept : val(val) {}
    static Value* fromDecimal(std::string_view str);
    static Value* fromScientific(std::string_view str);

    virtual Type* type() const noexcept override;

    virtual void toString(std::string& out) const noexcept override;

    virtual double toFloat() const noexcept override;
};

}

}

#endif  // #define FORSCAPE_NATIVE_POS_RAT_H
