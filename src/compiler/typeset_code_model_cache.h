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
        size_t index;

        Entry() noexcept = default;
        Entry(size_t text_start, size_t text_end, size_t index) noexcept
            : text_start(text_start), text_end(text_end), index(index) {}
    };

    std::vector<Entry> entries;

    void clear() noexcept { entries.clear(); }

    void addEntry(size_t text_start, size_t text_end, size_t index) {
        if(text_end == text_start) return;
        assert(text_end > text_start);
        assert(entries.empty() || text_start >= entries.back().text_end);

        entries.push_back(Entry(text_start, text_end, index));
    }
};

struct ConstructCodeModelCache {
    size_t index = NONE;

    void clear() noexcept { index = NONE; }
};

}

#endif  // TYPESET_CODE_MODEL_CACHE_H
