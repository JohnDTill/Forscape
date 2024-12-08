#ifndef TYPESET_CODE_MODEL_CACHE_H
#define TYPESET_CODE_MODEL_CACHE_H

#include "forscape_common.h"

namespace Forscape {

// These data structures are cached on the typeset document, to allow mapping from a cursor location
// to the code model information.

struct TextCodeModelCache {
    struct Entry {
        size_t text_start;
        size_t text_end;
        CodeItemIndex index;
    };

    std::vector<Entry> entries;

    void clear() noexcept { entries.clear(); }
};

struct ConstructCodeModelCache {
    CodeItemIndex index = NONE;

    void clear() noexcept { index = NONE; }
};

}

#endif  // TYPESET_CODE_MODEL_CACHE_H
