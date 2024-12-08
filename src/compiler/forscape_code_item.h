#ifndef FORSCAPE_CODE_ITEM_H
#define FORSCAPE_CODE_ITEM_H

#include <cstddef>
#include <cstdint>

namespace Forscape {

typedef uint16_t CodeItemType;

inline constexpr CodeItemType CODE_ITEM_TYPE_IDENTIFIER = 0u;
inline constexpr CodeItemType CODE_ITEM_TYPE_SYMBOL = 1u;

struct CodeItem {
    CodeItemType type;

    #ifndef NDEBUG
    static CodeItemType expectedType() noexcept;
    #endif
};

}

#endif  // FORSCAPE_CODE_ITEM_H
