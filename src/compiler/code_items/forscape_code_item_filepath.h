#ifndef FORSCAPE_CODE_ITEM_FILEPATH_H
#define FORSCAPE_CODE_ITEM_FILEPATH_H

#include "forscape_code_item.h"

#include "forscape_common.h"

namespace Forscape {

struct Filepath : public CodeItem {
    static constexpr CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_FILEPATH; }
    Module* module;
};

}

#endif  // FORSCAPE_CODE_ITEM_FILEPATH_H
