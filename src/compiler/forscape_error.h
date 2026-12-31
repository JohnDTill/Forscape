#ifndef FORSCAPE_ERROR_H
#define FORSCAPE_ERROR_H

#include "code_error_types.h"
#include "forscape_common.h"
#include "typeset_selection.h"
class QMenu;

namespace Forscape {

struct Error {
    Typeset::Selection sel;
    Code::ErrorCode code;
    size_t flag = NONE;
    std::string msg;  // EVENTUALLY: this shouldn't leak memory

    Error(const Typeset::Selection& sel, Code::ErrorCode code) noexcept;
    Error(const Typeset::Selection& sel, const std::string& msg) noexcept;
    std::string_view getMessage() const noexcept;

    void populateContextMenu(QMenu& menu) const;
};

}

#endif  // #ifndef FORSCAPE_ERROR_H
