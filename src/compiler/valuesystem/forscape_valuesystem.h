#ifndef FORSCAPE_VALUESYSTEM_H
#define FORSCAPE_VALUESYSTEM_H

#include <memory>
#include <span>
#include <stddef.h>
#include <string_view>
#include <vector>

#include "code_parsenode_ops.h"
#include "forscape_settings.h"
// FLINT 3.x typedefs `ulong` as `mp_limb_t` (`unsigned long long` on Win64),
// which collides with Qt6's `typedef unsigned long ulong` in <QtCore/qtypes.h>.
#define ulong flint_ulong
#define slong flint_slong
#include "ki_cas_big_num_wrapper.h"
#undef ulong
#undef slong
#undef TRUE
#undef FALSE
#include "ki_cas_native_float.h"
#include "ki_cas_native_rational.h"

namespace KiCAS2::Node {
struct Metadata;
struct NodePool;
struct NodeStack;
}

namespace Forscape {

typedef size_t ValueIndex;

enum ValueType {
    VT_Unknown,

    VT_CasNode,     // const KiCAS2::Node::Metadata* (scalars, Booleans, matrices — concrete & symbolic)
    VT_String,
    VT_Closure,
    VT_Matrix,
    VT_Dual,        // Forward-mode AD dual number (val, dot)
    VT_AutoIdentity,// Autosized identity matrix scaled by a scalar (resolved on matrix binary op)

    VT_AutoDim,     // The dimension is entirely dependent on the context
    VT_DefaultDim,  // The dimension has a default which will yield to the context needs
    VT_DynamicDim,  // The dimension can vary at runtime, so is represented by a symbolic variable
};

enum ValStringContext {
    ContextTooltip,
    ContextPrint,
    ContextOther,
};

class ValueSystem {
public:
    ValueSystem() noexcept;
    ValueSystem(const ValueSystem& other);
    ~ValueSystem() noexcept;

    ValueType getType(ValueIndex index) const noexcept;

    ValueIndex createInteger(std::string_view str);
    ValueIndex createIntegerScientific(std::string_view str);
    ValueIndex createInteger(fmpz big_int);
    ValueIndex createInt64(int64_t val);

    ValueIndex createRationalFromDecimal(std::string_view str);
    ValueIndex createRationalFromScientificDecimal(std::string_view str);
    ValueIndex createRational(fmpq big_rat);

    ValueIndex createFloatFromDecimal(std::string_view str,
                                      RationalConversionOption opt = RationalConversionOption::CONVERT_ON_OVERFLOW);
    ValueIndex createFloatFromScientificDecimal(std::string_view str,
                                                RationalConversionOption opt = RationalConversionOption::CONVERT_ON_OVERFLOW);
    ValueIndex createFloat(KiCAS2::FloatingPoint val);

    ValueIndex createString(std::string_view str);
    ValueIndex concatStrings(ValueIndex a, ValueIndex b);
    ValueIndex concatStrings(std::span<const ValueIndex> vals);
    std::string_view readString(ValueIndex index) const noexcept;

    struct ClosureData {
        const void* fn = nullptr;
        std::vector<ValueIndex> val_caps;
        std::vector<size_t> ref_cells;
    };
    ValueIndex createClosure(const void* fn, std::vector<ValueIndex> val_caps, std::vector<size_t> ref_cells);
    const ClosureData& readClosure(ValueIndex index) const noexcept;

    struct MatrixData {
        size_t rows = 0;
        size_t cols = 0;
        std::vector<ValueIndex> elems;
    };
    ValueIndex createMatrix(size_t rows, size_t cols, std::vector<ValueIndex> elems);
    ValueIndex createIdentityMatrix(size_t rows, size_t cols);
    ValueIndex createZeroMatrix(size_t rows, size_t cols);
    ValueIndex createBlockMatrix(size_t grid_rows, size_t grid_cols, std::span<const ValueIndex> blocks);
    const MatrixData& readMatrix(ValueIndex index) const noexcept;

    ValueIndex addMatrix(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex subMatrix(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex negMatrix(ValueIndex a,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex mulMatrix(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex mulScalarMatrix(ValueIndex scalar, ValueIndex mat,
                               RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex divMatrixScalar(ValueIndex mat, ValueIndex scalar,
                               RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex transposeMatrix(ValueIndex a);
    ValueIndex dotMatrix(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex crossMatrix(ValueIndex a, ValueIndex b,
                           RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex invertMatrix(ValueIndex a,
                            RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex determinantMatrix(ValueIndex a,
                                 RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex expMatrix(ValueIndex a);
    ValueIndex scalarPowMatrix(ValueIndex base, ValueIndex mat);
    ValueIndex pseudoInverseMatrix(ValueIndex a);
    ValueIndex powerMatrix(ValueIndex a, int64_t exp,
                           RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex compareApprox(ValueIndex a, ValueIndex b, bool is_approx, double tol = 1e-6);

    struct SliceSpec {
        bool has_start = false;
        int64_t start = 0;
        bool has_stop = false;
        int64_t stop = 0;
        int64_t step = 1;
    };
    static bool resolveSliceIndices(size_t dim, const SliceSpec& spec, std::vector<size_t>& out);
    ValueIndex sliceMatrix(ValueIndex mat, std::span<const size_t> row_indices,
                           std::span<const size_t> col_indices, bool scalar_result);
    ValueIndex assignMatrixSlice(ValueIndex mat, std::span<const size_t> row_indices,
                                 std::span<const size_t> col_indices, ValueIndex rhs);
    ValueIndex normMatrix(ValueIndex a, Code::Op norm_op, ValueIndex p_val = UNKNOWN,
                          RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);

    struct DualData {
        ValueIndex val = UNKNOWN;
        ValueIndex dot = UNKNOWN;
    };
    ValueIndex createDual(ValueIndex val, ValueIndex dot);
    const DualData& readDual(ValueIndex index) const noexcept;
    ValueIndex dualVal(ValueIndex index) const noexcept;
    ValueIndex dualDot(ValueIndex index);
    ValueIndex extractTangent(ValueIndex index);

    ValueIndex createAutoIdentity(ValueIndex scale = ONE);
    ValueIndex readAutoIdentityScale(ValueIndex index) const noexcept;
    ValueIndex addAutoIdentity(ValueIndex mat, ValueIndex scale,
                               RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);

    ValueIndex deriveSymbolic(ValueIndex expr, ValueIndex wrt);

    template<Code::Op op> ValueIndex createIrrationalNumber();
    ValueIndex createSymbol(const std::string_view id);
    ValueIndex wrapCasNode(const KiCAS2::Node::Metadata* cas_node);
    const KiCAS2::Node::Metadata* readCasNode(ValueIndex index) const noexcept;

    ValueIndex createDefaultDim(ValueIndex default_value);
    ValueIndex dimDefaultValue(ValueIndex default_index) const noexcept;

    void writeValue(ValueIndex index, std::string& out, ValStringContext context = ContextOther) const;
    static void writeCasNode(const KiCAS2::Node::Metadata& node, std::string& out, ValStringContext context = ContextOther);
    template<bool is_negative=false>
    static void writeWordRat(KiCAS2::NativeRational rat, std::string& out, ValStringContext context = ContextOther);
    static void writeCommas(size_t start, std::string& out);

    bool isEqual(ValueIndex a, ValueIndex b) const noexcept;
    bool isZero(ValueIndex a) const noexcept;
    bool isNumericZero(ValueIndex a) const noexcept;
    bool isOne(ValueIndex a) const noexcept;
    bool isTrue(ValueIndex a) const noexcept;
    bool isFalse(ValueIndex a) const noexcept;
    bool isNan(ValueIndex a) const noexcept;
    bool isNegativeNumeric(ValueIndex a) const noexcept;
    bool isNonNegativeIntegerNumeric(ValueIndex a) const noexcept;
    bool extractInt64(ValueIndex a, int64_t& out) const noexcept;
    bool extractDouble(ValueIndex a, double& out) const noexcept;
    const char* checkBinomialDomain(ValueIndex n, ValueIndex k) const noexcept;
    const char* checkUnaryMathDomain(Code::Op op, ValueIndex a, ComplexSupportOption complex_opt) const noexcept;
    const char* checkBinaryMathDomain(
        Code::Op op, ValueIndex a, ValueIndex b,
        ComplexSupportOption complex_opt,
        ZeroToZeroPowerOption zero_pow_opt = ZeroToZeroPowerOption::UNDEFINED) const noexcept;
    size_t hash(ValueIndex a) const noexcept;

    ValueIndex unifyDims(ValueIndex a, ValueIndex b) const noexcept;
    ValueIndex addDim(ValueIndex a, ValueIndex b);
    ValueIndex subDim(ValueIndex a, ValueIndex b);

    ValueIndex addScalar(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex addScalars(std::span<const ValueIndex> vals,
                          RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex subScalar(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex negScalar(ValueIndex a,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex mulScalar(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex mulScalars(std::span<const ValueIndex> vals,
                          RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex divScalar(ValueIndex a, ValueIndex b,
                         RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);

    ValueIndex logicalNot(ValueIndex a);
    ValueIndex logicalAnd(ValueIndex a, ValueIndex b);
    ValueIndex logicalAnd(std::span<const ValueIndex> vals);
    ValueIndex logicalOr(ValueIndex a, ValueIndex b);
    ValueIndex logicalOr(std::span<const ValueIndex> vals);

    ValueIndex compareEquality(ValueIndex a, ValueIndex b, bool is_equal);
    ValueIndex compareOrder(ValueIndex a, ValueIndex b, bool is_greater, bool allow_equal);

    ValueIndex unaryScalarMath(Code::Op op, ValueIndex a,
                               RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex binaryScalarMath(Code::Op op, ValueIndex a, ValueIndex b,
                                RationalConversionOption opt = RationalConversionOption::ARBITRARY_PRECISION,
                                ZeroToZeroPowerOption zero_pow_opt = ZeroToZeroPowerOption::UNDEFINED);
    ValueIndex convertIrrationalToFloat(ValueIndex a);

    KiCAS2::Node::NodePool& getCasPool();
    KiCAS2::Node::NodeStack& getCasStack();

    ValueIndex clone(const ValueSystem& other_vs, ValueIndex other_val);

    static constexpr ValueIndex UNKNOWN = 0;
    static constexpr ValueIndex FALSE = UNKNOWN + 1;
    static constexpr ValueIndex TRUE = FALSE + 2;
    static constexpr ValueIndex AUTODIM = TRUE + 2;
    static constexpr ValueIndex ONE = AUTODIM + 1;
    static constexpr ValueIndex DEFAULT_SCALAR_DIM = ONE + 2;

private:
    std::vector<size_t> data;
    std::string str_buffer;
    std::vector<ClosureData> closures;
    std::vector<MatrixData> matrices;
    std::vector<DualData> duals;

    #ifndef NDEBUG
    std::vector<uint8_t> valid_types = [](){
        std::vector<uint8_t> v;
        for(ValueIndex idx : {UNKNOWN, FALSE, TRUE, AUTODIM, ONE, DEFAULT_SCALAR_DIM}){
            if(idx >= v.size()) v.resize(idx + 1, 0);
            v[idx] = 1;
        }
        return v;
    }();
    void markValidType(ValueIndex index) {
        if(index >= valid_types.size()) valid_types.resize(index + 1, 0);
        valid_types[index] = 1;
    }
    bool isValidType(ValueIndex index) const noexcept {
        return index < valid_types.size() && valid_types[index] != 0;
    }
    #endif

    std::shared_ptr<KiCAS2::Node::NodePool> cas_pool;
    std::unique_ptr<KiCAS2::Node::NodeStack> cas_stack;

    const KiCAS2::Node::Metadata& fmpzToCasNode(fmpz val);
    int compareScalars(const KiCAS2::Node::Metadata& a, const KiCAS2::Node::Metadata& b);
    static void formatIntDigits(size_t start, std::string& out);
};

}  // namespace Forscape

#endif  // #define FORSCAPE_VALUESYSTEM_H
