#ifndef FORSCAPE_TYPEKIND_H
#define FORSCAPE_TYPEKIND_H

#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <stddef.h>
#include <string>

namespace Forscape {

constexpr size_t _LOCAL_COUNTER_BASE = __COUNTER__ + 1;
#define LOCAL_COUNTER static_cast<uint8_t>(__COUNTER__ - _LOCAL_COUNTER_BASE);
constexpr uint8_t SCALAR_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t SPARSE_MATRIX_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t DENSE_MATRIX_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t MATRIX_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t NUMERIC_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t BOOL_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t SYMBOLIC_BOOL_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t SET_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t LIST_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t STRING_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t FUNCTION_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t FUNCTION_SET_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t CLASS_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t MODULE_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t VOID_BIT_INDEX = LOCAL_COUNTER;

constexpr uint8_t NOT_OBJECT_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t KNOWN_BIT_INDEX = LOCAL_COUNTER;

constexpr size_t NUM_TYPEKINDS = LOCAL_COUNTER;
static_assert(NUM_TYPEKINDS <= 32);  // Must work on 32-bit architecture

typedef uint32_t TypeKindInt;

constexpr TypeKindInt SCALAR_BIT_MASK = (TypeKindInt(1) << SCALAR_BIT_INDEX);
constexpr TypeKindInt SPARSE_MATRIX_BIT_MASK = (TypeKindInt(1) << SPARSE_MATRIX_BIT_INDEX);
constexpr TypeKindInt DENSE_MATRIX_BIT_MASK = (TypeKindInt(1) << DENSE_MATRIX_BIT_INDEX);
constexpr TypeKindInt MATRIX_BIT_MASK = (TypeKindInt(1) << MATRIX_BIT_INDEX);
constexpr TypeKindInt NUMERIC_BIT_MASK = (TypeKindInt(1) << NUMERIC_BIT_INDEX);
constexpr TypeKindInt BOOL_BIT_MASK = (TypeKindInt(1) << BOOL_BIT_INDEX);
constexpr TypeKindInt SYMBOLIC_BOOL_BIT_MASK = (TypeKindInt(1) << SYMBOLIC_BOOL_BIT_INDEX);
constexpr TypeKindInt SET_BIT_MASK = (TypeKindInt(1) << SET_BIT_INDEX);
constexpr TypeKindInt LIST_BIT_MASK = (TypeKindInt(1) << LIST_BIT_INDEX);
constexpr TypeKindInt STRING_BIT_MASK = (TypeKindInt(1) << STRING_BIT_INDEX);
constexpr TypeKindInt FUNCTION_BIT_MASK = (TypeKindInt(1) << FUNCTION_BIT_INDEX);
constexpr TypeKindInt FUNCTION_SET_BIT_MASK = (TypeKindInt(1) << FUNCTION_SET_BIT_INDEX);
constexpr TypeKindInt CLASS_BIT_MASK = (TypeKindInt(1) << CLASS_BIT_INDEX);
constexpr TypeKindInt MODULE_BIT_MASK = (TypeKindInt(1) << MODULE_BIT_INDEX);
constexpr TypeKindInt VOID_BIT_MASK = (TypeKindInt(1) << VOID_BIT_INDEX);
constexpr TypeKindInt NOT_OBJECT_BIT_MASK = (TypeKindInt(1) << NOT_OBJECT_BIT_INDEX);
constexpr TypeKindInt KNOWN_BIT_MASK = (TypeKindInt(1) << KNOWN_BIT_INDEX);

/// TypeKind as a consecutively ordered integer starting from 0
enum TypeKindIndex : uint8_t {
    TKI_Scalar,
    TKI_SparseMatrix,
    TKI_DenseMatrix,
    TKI_SymMatrix,
    TKI_Numeric,
    TKI_Bool,
    TKI_SymBool,
    TKI_Set,
    TKI_List,
    TKI_String,
    TKI_Function,
    TKI_FunctionSet,
    TKI_Class,
    TKI_Module,
    TKI_Void,

    TKI_TypeError,
    TKI_Object,

    TKI_Unknown = sizeof(TypeKindInt)*8,
};

/// Mask where high bits indicate supertypes, e.g. types which can be cast to.
enum TypeKindMask : TypeKindInt {
    TKM_Unknown = 0,
    TKM_TypeError = (KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_Object = (KNOWN_BIT_MASK),

    TKM_Scalar = (SCALAR_BIT_MASK|NUMERIC_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_SymMatrix = (MATRIX_BIT_MASK|NUMERIC_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_DenseMatrix = (TKM_SymMatrix|DENSE_MATRIX_BIT_MASK),
    TKM_SparseMatrix = (TKM_DenseMatrix|SPARSE_MATRIX_BIT_MASK),
    TKM_Numeric = (NUMERIC_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_SymBool = (SYMBOLIC_BOOL_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_Bool = (TKM_SymBool|BOOL_BIT_MASK),
    TKM_Set = (SET_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_List = (LIST_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_String = (STRING_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_FunctionSet = (FUNCTION_SET_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_Function = (TKM_FunctionSet|FUNCTION_BIT_MASK),
    TKM_Class = (CLASS_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_Module = (MODULE_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
    TKM_Void = (VOID_BIT_MASK|KNOWN_BIT_MASK|NOT_OBJECT_BIT_MASK),
};

/// Get type index from type mask
constexpr TypeKindIndex index(TypeKindMask mask) noexcept {
    assert(mask != std::numeric_limits<TypeKindInt>::max());  // Don't try to get index of ANY type

    // Convention requires that supertypes bits are more significant (left) of subtype bits.
    return static_cast<TypeKindIndex>(std::countr_zero(static_cast<TypeKindInt>(mask)));
}

/// Get mask used for type checking
constexpr TypeKindMask mask(TypeKindIndex index) noexcept {
    assert(index <= TKI_Unknown || index == TKI_Unknown);

    constexpr std::array<TypeKindMask, 33> masks {
        TKM_Scalar,
        TKM_SparseMatrix,
        TKM_DenseMatrix,
        TKM_SymMatrix,
        TKM_Numeric,
        TKM_Bool,
        TKM_SymBool,
        TKM_Set,
        TKM_List,
        TKM_String,
        TKM_Function,
        TKM_FunctionSet,
        TKM_Class,
        TKM_Module,
        TKM_Void,
        TKM_TypeError,
        TKM_Object,

        // Invalid range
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
        // End of invalid range

        TKM_Unknown
    };

    return masks[index];
}

/// Least common ancestor - return type which is intersection of argument parent types, inclusive of this type.
constexpr TypeKindMask lca(TypeKindMask a, TypeKindMask b) noexcept {
    // TypeError is not always propogated; it should be handled by the caller.
    assert(a != TKM_TypeError);
    assert(b != TKM_TypeError);

    return static_cast<TypeKindMask>(a&b);
}

constexpr size_t TK_SUPPORTS_ADD_OPERATOR =
    TKM_Scalar |
    TKM_SparseMatrix |
    TKM_Numeric |
    TKM_String |
    0;

constexpr size_t TK_SUPPORTS_NUMERIC_OPERATOR =
    TKM_Scalar |
    TKM_SparseMatrix |
    TKM_Numeric |
    0;

constexpr size_t TK_SUPPORTS_BOOL_OPERATOR =
    TKM_Bool |
    0;

constexpr bool isAddable(TypeKindMask tkm) noexcept {
    return (TK_SUPPORTS_ADD_OPERATOR & tkm) != TKM_TypeError;
}

constexpr bool isNumericOperand(TypeKindMask tkm) noexcept {
    return (TK_SUPPORTS_NUMERIC_OPERATOR & tkm) != TKM_TypeError;
}

constexpr bool isBoolOperand(TypeKindMask tkm) noexcept {
    return (TK_SUPPORTS_BOOL_OPERATOR & tkm) != TKM_TypeError;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// ScalarKind

constexpr size_t _SK_COUNTER_BASE = __COUNTER__ + 1;
#undef LOCAL_COUNTER
#define LOCAL_COUNTER static_cast<uint8_t>(__COUNTER__ - _SK_COUNTER_BASE);
constexpr uint8_t NOT_SYMBOLIC_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t NOT_COMPLEX_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t EXACT_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t RATIONAL_BIT_INDEX = LOCAL_COUNTER;
constexpr uint8_t INT_BIT_INDEX = LOCAL_COUNTER;

typedef uint8_t ScalarKindInt;

constexpr ScalarKindInt NOT_SYMBOLIC_BIT_MASK = (ScalarKindInt(1) << NOT_SYMBOLIC_BIT_INDEX);
constexpr ScalarKindInt NOT_COMPLEX_BIT_MASK = (ScalarKindInt(1) << NOT_COMPLEX_BIT_INDEX);
constexpr ScalarKindInt EXACT_BIT_MASK = (ScalarKindInt(1) << EXACT_BIT_INDEX);
constexpr ScalarKindInt RATIONAL_BIT_MASK = (ScalarKindInt(1) << RATIONAL_BIT_INDEX);
constexpr ScalarKindInt INT_BIT_MASK = (ScalarKindInt(1) << INT_BIT_INDEX);

enum ScalarKindCastMask : ScalarKindInt {
    SKCM_Float = (NOT_SYMBOLIC_BIT_MASK|NOT_COMPLEX_BIT_MASK),
    SKCM_Real = (NOT_SYMBOLIC_BIT_MASK|NOT_COMPLEX_BIT_MASK|EXACT_BIT_MASK),
    SKCM_Rational = (SKCM_Real|RATIONAL_BIT_MASK),
    SKCM_Int = (SKCM_Rational|INT_BIT_MASK),
    SKCM_ComplexFloat = (SKCM_Float&~NOT_COMPLEX_BIT_MASK),
    SKCM_Complex = (SKCM_Real&~NOT_COMPLEX_BIT_MASK),
    SKCM_ComplexRational = (SKCM_Rational&~NOT_COMPLEX_BIT_MASK),
    SKCM_ComplexInt = (SKCM_Int&~NOT_COMPLEX_BIT_MASK),

    SKCM_SymFloat = (SKCM_Float&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymReal = (SKCM_Real&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymRational = (SKCM_Rational&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymInt = (SKCM_Int&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymComplexFloat = (SKCM_ComplexFloat&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymComplex = (SKCM_Complex&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymComplexRational = (SKCM_ComplexRational&~NOT_SYMBOLIC_BIT_MASK),
    SKCM_SymComplexInt = (SKCM_ComplexInt&~NOT_SYMBOLIC_BIT_MASK),
};

/// Least common ancestor - return type which is intersection of argument parent types, inclusive of this type.
constexpr ScalarKindCastMask lca(ScalarKindCastMask a, ScalarKindCastMask b) noexcept {
    return static_cast<ScalarKindCastMask>(a&b);
}

constexpr bool isScalarKindStrictlyInteger(ScalarKindCastMask tkm) noexcept {
    return tkm & INT_BIT_MASK;
}

constexpr bool isComplex(ScalarKindCastMask tkm) noexcept {
    return !(tkm & NOT_COMPLEX_BIT_MASK);
}

constexpr ScalarKindCastMask complex(ScalarKindCastMask tkm) noexcept {
    assert(!isComplex(tkm));
    return static_cast<ScalarKindCastMask>(tkm&~NOT_COMPLEX_BIT_MASK);
}

constexpr bool isSymbolic(ScalarKindCastMask tkm) noexcept {
    return !(tkm & NOT_SYMBOLIC_BIT_MASK);
}

constexpr ScalarKindCastMask symbolic(ScalarKindCastMask tkm) noexcept {
    assert(!isSymbolic(tkm));
    return static_cast<ScalarKindCastMask>(tkm&~NOT_SYMBOLIC_BIT_MASK);
}

constexpr ScalarKindInt REAL_MASK = NOT_COMPLEX_BIT_MASK;
constexpr ScalarKindInt FLOAT_MASK = EXACT_BIT_MASK;

enum ScalarKindParentTypeMask : ScalarKindInt {
    SKPTM_Float = (SKCM_Float ^ FLOAT_MASK),
    SKPTM_Real = (SKCM_Real ^ FLOAT_MASK),
    SKPTM_Rational = (SKCM_Rational ^ FLOAT_MASK),
    SKPTM_Int = (SKCM_Int ^ FLOAT_MASK),
    SKPTM_ComplexFloat = (SKCM_ComplexFloat ^ FLOAT_MASK),
    SKPTM_Complex = (SKCM_Complex ^ FLOAT_MASK),
    SKPTM_ComplexRational = (SKCM_ComplexRational ^ FLOAT_MASK),
    SKPTM_ComplexInt = (SKCM_ComplexInt ^ FLOAT_MASK),

    SKPTM_SymFloat = (SKCM_SymFloat ^ FLOAT_MASK),
    SKPTM_SymReal = (SKCM_SymReal ^ FLOAT_MASK),
    SKPTM_SymRational = (SKCM_SymRational ^ FLOAT_MASK),
    SKPTM_SymInt = (SKCM_SymInt ^ FLOAT_MASK),
    SKPTM_SymComplexFloat = (SKCM_SymComplexFloat ^ FLOAT_MASK),
    SKPTM_SymComplex = (SKCM_SymComplex ^ FLOAT_MASK),
    SKPTM_SymComplexRational = (SKCM_SymComplexRational ^ FLOAT_MASK),
    SKPTM_SymComplexInt = (SKCM_SymComplexInt ^ FLOAT_MASK),
};

/// Least common ancestor - return type which is intersection of argument parent types, inclusive of this type.
constexpr ScalarKindParentTypeMask lca(ScalarKindParentTypeMask a, ScalarKindParentTypeMask b) noexcept {
    return static_cast<ScalarKindParentTypeMask>(a&b);
}

constexpr ScalarKindParentTypeMask parentTypeMask(ScalarKindCastMask cast_mask) noexcept {
    return static_cast<ScalarKindParentTypeMask>(cast_mask ^ EXACT_BIT_MASK);
}

constexpr ScalarKindCastMask castMask(ScalarKindParentTypeMask cast_mask) noexcept {
    return static_cast<ScalarKindCastMask>(cast_mask ^ FLOAT_MASK);
}

inline void writeScalarKind(ScalarKindCastMask cast_mask, std::string& out) noexcept {
    switch (cast_mask) {
        case SKCM_Int: out += "ℤ"; break;
        case SKCM_Rational: out += "ℚ"; break;
        case SKCM_Real: out += "ℝ"; break;
        case SKCM_Float: out += "𝔽"; break;

        case SKCM_ComplexInt: out += "ℂ<ℤ>"; break;
        case SKCM_ComplexRational: out += "ℂ<ℚ>"; break;
        case SKCM_Complex: out += "ℂ"; break;
        case SKCM_ComplexFloat: out += "ℂ<𝔽>"; break;

        case SKCM_SymInt: out += "sym<ℤ>"; break;
        case SKCM_SymRational: out += "sym<ℚ>"; break;
        case SKCM_SymReal: out += "sym<ℝ>"; break;
        case SKCM_SymFloat: out += "sym<𝔽>"; break;

        case SKCM_SymComplexInt: out += "sym<ℂ<ℤ>>"; break;
        case SKCM_SymComplexRational: out += "sym<ℂ<ℚ>>"; break;
        case SKCM_SymComplex: out += "sym<ℂ>"; break;
        case SKCM_SymComplexFloat: out += "sym<ℂ<𝔽>>"; break;

        default: assert(false);
    }
}

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_TYPEKIND_H
