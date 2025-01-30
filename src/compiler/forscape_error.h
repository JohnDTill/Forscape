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

    Error(const Typeset::Selection& sel, Code::ErrorCode code) noexcept;

    void populateContextMenu(QMenu& menu) const;
};

}

#endif  // #ifndef FORSCAPE_ERROR_H
