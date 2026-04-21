#ifndef FORSCAPE_VALUESYSTEM_H
#define FORSCAPE_VALUESYSTEM_H

#include <stddef.h>
#include <string_view>
#include <vector>

#include "ki_cas_big_num_wrapper.h"

#ifndef NDEBUG
#include <unordered_set>
#endif

namespace Forscape {

typedef size_t ValueIndex;

enum ValueType {
    VT_Unknown,
    VT_Int,
};

class ValueSystem {
public:
    ~ValueSystem() noexcept;

    ValueType getType(ValueIndex index) const noexcept;

    ValueIndex createInteger(std::string_view str);
    fmpz readInteger(ValueIndex index) const noexcept;

    void writeString(ValueIndex index, std::string& out) const;

    static constexpr ValueIndex UNKNOWN = 0;

private:
    std::vector<size_t> data = {
        VT_Unknown,
    };

    std::vector<fmpz> big_ints;

    #ifndef NDEBUG
    std::unordered_set<ValueIndex> valid_types;
    bool isValidType(ValueIndex index) const noexcept { return valid_types.find(index) != valid_types.cend(); }
    #endif
};

}  // namespace Forscape

#endif  // #define FORSCAPE_VALUESYSTEM_H
