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

#define STANDARD_PADDING uint8_t padding[sizeof(size_t) - sizeof(CodeItemType)];

struct MockItem : public CodeItem {
    CodeItemType padding[3];
};

}

#endif  // FORSCAPE_CODE_ITEM_H
