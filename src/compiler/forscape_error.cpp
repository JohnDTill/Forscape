#include "forscape_error.h"

#include "forscape_code_model.h"

namespace Forscape {

Error::Error(const Typeset::Selection& sel, Code::ErrorCode code) noexcept
    : sel(sel), code(code) {}

void Error::populateContextMenu(QMenu& menu) const{
    switch(code){
        case Code::TRANSPOSE_T: CodeAction::setupFixitTransposeT(menu, *this); break;
        case Code::LEADING_DECIMAL: CodeAction::setupFixitLeadingDecimal(menu, *this); break;
        default: break;
    }
}


}
