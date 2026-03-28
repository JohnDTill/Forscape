#ifndef FORSCAPE_TYPEKIND_H
#define FORSCAPE_TYPEKIND_H

#include <cstdint>
#include <stddef.h>

#include <qalgorithms.h>  // Using Qt here since switching to C++20 for <bit> is hard

namespace Forscape {

typedef uint32_t TypeKindInt;

constexpr size_t _LOCAL_COUNTER_BASE = __COUNTER__ + 1;
#define LOCAL_COUNTER static_cast<uint8_t>(__COUNTER__ - _LOCAL_COUNTER_BASE);

constexpr uint8_t UNKNOWN_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt UNKNOWN_BIT_MASK = (TypeKindInt(1) << UNKNOWN_BIT_INDEX);

constexpr uint8_t SCALAR_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt SCALAR_BIT_MASK = (TypeKindInt(1) << SCALAR_BIT_INDEX);

constexpr uint8_t MATRIX_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt MATRIX_BIT_MASK = (TypeKindInt(1) << MATRIX_BIT_INDEX);

constexpr uint8_t NUMERIC_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt NUMERIC_BIT_MASK = (TypeKindInt(1) << NUMERIC_BIT_INDEX);

constexpr uint8_t BOOL_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt BOOL_BIT_MASK = (TypeKindInt(1) << BOOL_BIT_INDEX);

constexpr uint8_t SET_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt SET_BIT_MASK = (TypeKindInt(1) << SET_BIT_INDEX);

constexpr uint8_t LIST_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt LIST_BIT_MASK = (TypeKindInt(1) << LIST_BIT_INDEX);

constexpr uint8_t STRING_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt STRING_BIT_MASK = (TypeKindInt(1) << STRING_BIT_INDEX);

constexpr uint8_t FUNCTION_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt FUNCTION_BIT_MASK = (TypeKindInt(1) << FUNCTION_BIT_INDEX);

constexpr uint8_t CLASS_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt CLASS_BIT_MASK = (TypeKindInt(1) << CLASS_BIT_INDEX);

constexpr uint8_t OBJECT_BIT_INDEX = LOCAL_COUNTER;
constexpr TypeKindInt OBJECT_BIT_MASK = (TypeKindInt(1) << OBJECT_BIT_INDEX);

constexpr size_t NUM_TYPEKINDS = LOCAL_COUNTER;
static_assert(NUM_TYPEKINDS <= 32);  // Must work on 32-bit architecture

/// TypeKind as a consecutively ordered integer starting from 0
enum TypeKindIndex : uint8_t {
    TKI_Unknown,

    TKI_Scalar,
    TKI_Matrix,
    TKI_Numeric,
    TKI_Bool,
    TKI_Set,
    TKI_List,
    TKI_String,
    TKI_Function,
    TKI_Class,
    TKI_Object,

    TKI_TypeError = 32,
};

/// Mask where high bits indicate supertypes, e.g. types which can be cast to.
enum TypeKindMask : TypeKindInt {
    TKM_Unknown = std::numeric_limits<TypeKindInt>::max(),

    TKM_Scalar = (SCALAR_BIT_MASK|NUMERIC_BIT_MASK),
    TKM_Matrix = (MATRIX_BIT_MASK|NUMERIC_BIT_MASK),
    TKM_Numeric = NUMERIC_BIT_MASK,
    TKM_Bool = BOOL_BIT_MASK,
    TKM_Set = SET_BIT_MASK,
    TKM_List = LIST_BIT_MASK,
    TKM_String = STRING_BIT_MASK,
    TKM_Function = FUNCTION_BIT_MASK,
    TKM_Class = CLASS_BIT_MASK,
    TKM_Object = OBJECT_BIT_MASK,

    TKM_TypeError = 0,
};

/// Get type index from type mask
constexpr TypeKindIndex index(TypeKindMask mask) noexcept {
    // Convention requires that supertypes bits are more significant (left) of subtype bits.
    return static_cast<TypeKindIndex>(qCountTrailingZeroBits(mask));
}

/// Get mask used for type checking
constexpr TypeKindMask mask(TypeKindIndex index) noexcept {
    constexpr std::array<TypeKindMask, 33> masks {
        TKM_Unknown,

        TKM_Scalar,
        TKM_Matrix,
        TKM_Numeric,
        TKM_Bool,
        TKM_Set,
        TKM_List,
        TKM_String,
        TKM_Function,
        TKM_Class,
        TKM_Object,

        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError,
        TKM_TypeError
    };

    return masks[index];
}

/// Least common ancestor - return type which is intersection of argument parent types, inclusive of this type.
constexpr TypeKindMask lca(TypeKindMask a, TypeKindMask b) noexcept {
    return static_cast<TypeKindMask>(a&b);
}

}

#endif  // #ifndef FORSCAPE_TYPEKIND_H
