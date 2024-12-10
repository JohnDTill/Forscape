#ifndef FORSCAPE_CODE_ITEM_H
#define FORSCAPE_CODE_ITEM_H

#include "code_item_type.h"
#include "typeset_selection.h"

namespace Forscape {

typedef uint16_t CodeItemType;

inline constexpr CodeItemType CODE_ITEM_TYPE_SYMBOL = 1u;
inline constexpr CodeItemType CODE_ITEM_TYPE_NONE = std::numeric_limits<uint16_t>::max();

struct CodeItem {
    CodeItemType type;
    Typeset::Selection selection;

    static constexpr CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_NONE; }
};

struct ConstructCodeItem : public CodeItem {
    CodeItemType type;
    Typeset::Construct* construct;

    static constexpr CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_NONE; }
};

}

#endif  // FORSCAPE_CODE_ITEM_H
