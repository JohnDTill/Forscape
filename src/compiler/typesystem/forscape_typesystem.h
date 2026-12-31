#ifndef FORSCAPE_TYPESYSTEM_H
#define FORSCAPE_TYPESYSTEM_H

#include "code_parsenode_ops.h"
#include "forscape_common.h"
#include "forscape_settings.h"
#include "forscape_typekind.h"
#include <cstdint>
#include <stddef.h>
#include <string>
#include <vector>

#ifndef NDEBUG
#include <unordered_set>
#endif

namespace Forscape {

typedef uint32_t TypeIndex;

class ValueSystem;
typedef size_t ValueIndex;

class TypeSystem {
public:
    TypeSystem(ValueSystem& vs) noexcept;

    TypeKindIndex getTypeKindIndex(TypeIndex type_index) const noexcept;

    /// Returns true if the type is addable, including unknown types
    bool supportsAddOperator(TypeIndex type_index) const noexcept;
    bool supportsNumericOperator(TypeIndex type_index) const noexcept;
    bool supportsBoolOperator(TypeIndex type_index) const noexcept;
    bool isInteger(TypeIndex type_index) const noexcept;
    bool isSymbolic(TypeIndex type_index) const noexcept;

    /// Returns the result type of arithmetic ops, or the lowest possible type if arguments include Unknown type
    TypeIndex commonParent(TypeIndex a, TypeIndex b) noexcept;
    TypeIndex addResultType(TypeIndex a, TypeIndex b) noexcept;
    TypeIndex subResultType(TypeIndex a, TypeIndex b) noexcept;
    TypeIndex mulResultType(TypeIndex a, TypeIndex b) noexcept;
    TypeIndex divResultType(TypeIndex a, TypeIndex b, RationalConversionOption rat_opt) noexcept;
    TypeIndex transposeResultType(TypeIndex a) noexcept;
    TypeIndex pseudoInverseResultType(TypeIndex a) noexcept;
    TypeIndex dotResultType(TypeIndex a, TypeIndex b) noexcept;
    TypeIndex crossResultType(TypeIndex a, TypeIndex b) noexcept;
    bool is1x1Matrix(TypeIndex index) const noexcept;
    TypeIndex boolResultType(TypeIndex a, TypeIndex b) noexcept;
    TypeIndex unaryMathResultType(
        Code::Op op, TypeIndex a,
        ComplexSupportOption complex_opt = ComplexSupportOption::DISABLED) noexcept;
    TypeIndex binaryMathResultType(
        Code::Op op, TypeIndex a, TypeIndex b,
        ComplexSupportOption complex_opt = ComplexSupportOption::DISABLED,
        RationalConversionOption rat_opt = RationalConversionOption::CONVERT_ON_OVERFLOW,
        bool rhs_is_nonneg_int = false) noexcept;
    static constexpr TypeIndex typeFromScalarKind(ScalarKindCastMask a) noexcept;
    static constexpr TypeIndex commonParent(ScalarKindCastMask a, ScalarKindCastMask b) noexcept;
    bool isSubtype(TypeIndex sub_candidate, TypeIndex sup_candidate) noexcept;
    bool isEqual(TypeIndex a, TypeIndex b) const noexcept;
    bool isEqualMatrix(TypeIndex a, TypeIndex b) const noexcept;
    size_t hash(TypeIndex a) const noexcept;
    size_t hashMatrix(TypeIndex a) const noexcept;
    TypeIndex wrapComplex(TypeIndex child_index);
    TypeIndex wrapSymbolic(TypeIndex child_index);
    TypeIndex matrix(TypeIndex element_type, ValueIndex rows, ValueIndex cols, TypeKindMask tkm = TKM_DenseMatrix);
    bool isMatrix(TypeIndex index) const noexcept;
    TypeIndex matEType(TypeIndex mat_index) const noexcept;
    void setMatRows(TypeIndex mat_index, ValueIndex rows) noexcept;
    ValueIndex matRows(TypeIndex mat_index) const noexcept;
    void setMatCols(TypeIndex mat_index, ValueIndex cols) noexcept;
    ValueIndex matCols(TypeIndex mat_index) const noexcept;
    TypeIndex blockEType(TypeIndex index) const noexcept;
    TypeIndex blockRows(TypeIndex index) const noexcept;
    TypeIndex blockCols(TypeIndex index) const noexcept;
    TypeIndex list(TypeIndex child_index);
    TypeIndex listElementType(TypeIndex list_index) const noexcept;
    bool isClass(TypeIndex index) const noexcept;
    TypeIndex createClass(size_t class_ptr);
    size_t getClassPtr(TypeIndex class_index) const noexcept;
    TypeIndex createObject(TypeIndex class_index);
    TypeIndex getObjectClass(TypeIndex obj_index) const noexcept;
    TypeIndex getObjectClassPtr(TypeIndex obj_index) const noexcept;
    TypeIndex createFunction(ParseNode fn_ptr, size_t num_val_cap, size_t num_ref_cap);
    TypeIndex createFunctionSet(const std::vector<TypeIndex>& fns);
    size_t getFunctionSetSize(TypeIndex fn_set) const noexcept;
    TypeIndex getFunctionSetElement(TypeIndex fn_set, size_t index) const noexcept;
    ParseNode getFuncNode(TypeIndex function_index) const noexcept;
    void setReturnType(TypeIndex function_index, TypeIndex ret_type) noexcept;
    TypeIndex getReturnType(TypeIndex function_index) const noexcept;
    TypeIndex getNumValCap(TypeIndex function_index) const noexcept;
    TypeIndex getNumRefCap(TypeIndex function_index) const noexcept;
    TypeIndex getRefCapType(TypeIndex function_index, size_t index) const noexcept;
    void setRefCapType(TypeIndex function_index, size_t index, TypeIndex ref_cap_type) noexcept;
    TypeIndex getValCapType(TypeIndex function_index, size_t index) const noexcept;
    void setValCapType(TypeIndex function_index, size_t index, TypeIndex val_cap_type) noexcept;
    void writeType(TypeIndex type_index, std::string& out) const;
    #ifndef NDEBUG
    std::string toString(TypeIndex type_index) const;
    #endif
    void writeMatrix(TypeIndex type_index, std::string& out) const;
    bool noError() const noexcept;
    const std::string& errorMessage() const noexcept;
    void resetError() noexcept;

    static constexpr TypeIndex ERROR = 0;
    static constexpr TypeIndex SCALARS_START = 1;
    static constexpr TypeIndex SCALAR_SIZE = 2;

    static constexpr TypeIndex INT = SCALARS_START;
    static constexpr TypeIndex RATIONAL = INT + SCALAR_SIZE;
    static constexpr TypeIndex REAL = RATIONAL + SCALAR_SIZE;
    static constexpr TypeIndex FLOAT = REAL + SCALAR_SIZE;
    static constexpr TypeIndex COMPLEX_INT = FLOAT + SCALAR_SIZE;
    static constexpr TypeIndex COMPLEX_RATIONAL = COMPLEX_INT + SCALAR_SIZE;
    static constexpr TypeIndex COMPLEX = COMPLEX_RATIONAL + SCALAR_SIZE;
    static constexpr TypeIndex COMPLEX_FLOAT = COMPLEX + SCALAR_SIZE;

    static constexpr TypeIndex SYM_INT = COMPLEX_FLOAT + SCALAR_SIZE;
    static constexpr TypeIndex SYM_RATIONAL = SYM_INT + SCALAR_SIZE;
    static constexpr TypeIndex SYM_REAL = SYM_RATIONAL + SCALAR_SIZE;
    static constexpr TypeIndex SYM_FLOAT = SYM_REAL + SCALAR_SIZE;
    static constexpr TypeIndex SYM_COMPLEX_INT = SYM_FLOAT + SCALAR_SIZE;
    static constexpr TypeIndex SYM_COMPLEX_RATIONAL = SYM_COMPLEX_INT + SCALAR_SIZE;
    static constexpr TypeIndex SYM_COMPLEX = SYM_COMPLEX_RATIONAL + SCALAR_SIZE;
    static constexpr TypeIndex SYM_COMPLEX_FLOAT = SYM_COMPLEX + SCALAR_SIZE;

    static constexpr TypeIndex STRING = SYM_COMPLEX_FLOAT + SCALAR_SIZE;
    static constexpr TypeIndex BOOLEAN = STRING + 1;
    static constexpr TypeIndex UNKNOWN = BOOLEAN + 1;
    static constexpr TypeIndex UNINITIALISED = UNKNOWN + 1;
    static constexpr TypeIndex MODULE = UNINITIALISED + 1;
    static constexpr TypeIndex VOID = MODULE + 1;

    static constexpr TypeIndex SYMBOLIC_BOOL = VOID + 1;

    static constexpr TypeIndex INVALID = std::numeric_limits<TypeIndex>::max();

    static constexpr TypeIndex ALG_NOT_COMPILED = INVALID;

private:
    ValueSystem& vs;

    std::vector<uint32_t> data = {
        TKM_TypeError,

        TKM_Scalar, SKCM_Int,
        TKM_Scalar, SKCM_Rational,
        TKM_Scalar, SKCM_Real,
        TKM_Scalar, SKCM_Float,
        TKM_Scalar, SKCM_ComplexInt,
        TKM_Scalar, SKCM_ComplexRational,
        TKM_Scalar, SKCM_Complex,
        TKM_Scalar, SKCM_ComplexFloat,

        TKM_Scalar, SKCM_SymInt,
        TKM_Scalar, SKCM_SymRational,
        TKM_Scalar, SKCM_SymReal,
        TKM_Scalar, SKCM_SymFloat,
        TKM_Scalar, SKCM_SymComplexInt,
        TKM_Scalar, SKCM_SymComplexRational,
        TKM_Scalar, SKCM_SymComplex,
        TKM_Scalar, SKCM_SymComplexFloat,

        TKM_String,
        TKM_Bool,
        TKM_Unknown,
        TKM_Unknown,
        TKM_Module,
        TKM_Void,
        TKM_SymBool,
    };

    #ifndef NDEBUG
    std::unordered_set<TypeIndex> type_indices = {
        ERROR,

        INT,
        RATIONAL,
        REAL,
        FLOAT,
        COMPLEX_INT,
        COMPLEX_RATIONAL,
        COMPLEX,
        COMPLEX_FLOAT,

        SYM_INT,
        SYM_RATIONAL,
        SYM_REAL,
        SYM_FLOAT,
        SYM_COMPLEX_INT,
        SYM_COMPLEX_RATIONAL,
        SYM_COMPLEX,
        SYM_COMPLEX_FLOAT,

        STRING,
        BOOLEAN,
        UNKNOWN,
        UNINITIALISED,
        MODULE,
        VOID,
        SYMBOLIC_BOOL,
    };

    bool isValidIndex(TypeIndex type_index) const noexcept {
        return type_indices.find(type_index) != type_indices.cend();
    }
    #endif

    std::string error_msg;

    TypeKindMask getTypeKindMask(TypeIndex type_index) const noexcept;
    ScalarKindCastMask getScalarKindMask(TypeIndex type_index) const noexcept;
    TypeIndex unary(TypeKindMask type_kind_mask, TypeIndex child_type_index);
    TypeIndex unifyFunctions(TypeIndex a, TypeIndex b);
    void writeFunction(TypeIndex fn_index, std::string& out) const;
    void writeMatDims(TypeIndex mat_index, std::string& out) const;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_TYPESYSTEM_H
