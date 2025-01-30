#include "forscape_error.h"

#include "forscape_code_model.h"

namespace Forscape {

Error::Error(const Typeset::Selection& sel, Code::ErrorCode code) noexcept
    : sel(sel), code(code) {}

void Error::populateContextMenu(QMenu& menu) const{
    switch(code){
        case Code::TRANSPOSE_T: CodeAction::setupFixitTransposeT(menu, *this); break;
        case Code::LEADING_DECIMAL: CodeAction::setupFixitLeadingDecimal(menu, *this); break;
        case Code::SHADOWING_VAR: CodeAction::setupShadowedGoto(menu, (this+1)->sel); break;
        case Code::SHADOWED_VAR: CodeAction::setupShadowingGoto(menu, (this-1)->sel); break;
        default: break;
    }
}


}
