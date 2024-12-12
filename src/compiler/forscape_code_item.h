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

struct ConstructCodeItem {
    CodeItemType type;
    Typeset::Construct* construct;

    static constexpr CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_NONE; }
};

enum ScannerErrorCode {
    UnrecognisedCharacter,
    UnterminatedString,
    ExpectedModulePath,
    ModuleNotFound,
    CorruptedFile,
};

struct ScannerError : public CodeItem {
    ScannerErrorCode code;

    static constexpr CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_SCANNER_ERROR; }
};

}

#endif  // FORSCAPE_CODE_ITEM_H
