#ifndef FORSCAPE_CODE_ITEM_IDENTIFIER_H
#define FORSCAPE_CODE_ITEM_IDENTIFIER_H

#include "forscape_code_item.h"

#include "forscape_common.h"

namespace Forscape {

struct Identifier : public CodeItem {
    #ifndef NDEBUG
    static CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_IDENTIFIER; }
    #endif

    //DocumentSelection selection;
    CodeItemIndex prev_occurence;
    CodeItemIndex referenced_variable;
};

}

#endif  // FORSCAPE_CODE_ITEM_IDENTIFIER_H
