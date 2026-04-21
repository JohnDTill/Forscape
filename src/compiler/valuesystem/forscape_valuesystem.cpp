#include "forscape_valuesystem.h"

#include "forscape_common.h"

namespace Forscape {

ValueSystem::~ValueSystem() noexcept {
    for(fmpz to_free : big_ints) fmpz_clear(&to_free);
}

ValueType ValueSystem::getType(ValueIndex index) const noexcept {
    assert(isValidType(index));
    return static_cast<ValueType>(data[index]);
}

ValueIndex ValueSystem::createInteger(std::string_view str) {
    fmpz big_int;
    KiCAS2::fmpz_init_set_strview(&big_int, str);
    const bool must_free = !fmpz_fits_si(&big_int);
    if(must_free) big_ints.push_back(big_int);

    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_Int);
    data.push_back(big_int);

    return index;
}

fmpz ValueSystem::readInteger(ValueIndex index) const noexcept {
    assert(getType(index) == VT_Int);
    return data[index+1];
}

void ValueSystem::writeString(ValueIndex index, std::string& out) const {
    switch (getType(index)) {
        case VT_Int: KiCAS2::write_big_int(out, readInteger(index)); break;
        default: assert(false);
    }
}

}  // namespace Forscape
