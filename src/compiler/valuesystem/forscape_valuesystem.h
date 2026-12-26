#ifndef FORSCAPE_VALUESYSTEM_H
#define FORSCAPE_VALUESYSTEM_H

#include <memory>
#include <stddef.h>
#include <string_view>
#include <vector>

#include "code_parsenode_ops.h"
#include "ki_cas_big_num_wrapper.h"
#undef ulong
#undef slong
#include "ki_cas_native_float.h"
#include "ki_cas_native_rational.h"

namespace KiCAS2::Node {
struct Metadata;
struct NodePool;
struct NodeStack;
}

#ifndef NDEBUG
#include <unordered_set>
#endif

namespace Forscape {

typedef size_t ValueIndex;

enum ValueType {
    VT_Unknown,

    VT_Int,
    VT_Rational,
    VT_Float,
    VT_PosWordRat,
    VT_NegWordRat,
    VT_String,

    VT_KiCAS_Number,
    VT_KiCAS_Expr,

    VT_True,
    VT_False,

    VT_AutoDim,  // The dimension is entirely dependent on the context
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
    fmpz readInteger(ValueIndex index) const noexcept;

    ValueIndex createRationalFromDecimal(std::string_view str);
    ValueIndex createRationalFromScientificDecimal(std::string_view str);
    ValueIndex createRational(fmpq big_rat);
    fmpq readRational(ValueIndex index) const noexcept;

    ValueIndex createFloatFromDecimal(std::string_view str);
    ValueIndex createFloatFromScientificDecimal(std::string_view str);
    ValueIndex createFloat(KiCAS2::FloatingPoint val);
    template<bool is_positive = true> ValueIndex createExactFloat(KiCAS2::NativeRational rat);
    KiCAS2::NativeRational readNatRat(ValueIndex index) const noexcept;
    KiCAS2::FloatingPoint readFloat(ValueIndex index) const noexcept;

    ValueIndex createString(std::string_view str);
    ValueIndex createString(const std::string& str);
    std::string_view readString(ValueIndex index) const noexcept;

    template<Code::Op op> ValueIndex createIrrationalNumber();
    ValueIndex createSymbol(const std::string_view id);
    ValueIndex wrapCasExpr(const KiCAS2::Node::Metadata* cas_node);
    const KiCAS2::Node::Metadata* readCasNode(ValueIndex index) const noexcept;

    ValueIndex createDefaultDim(ValueIndex default_value);
    ValueIndex dimDefaultValue(ValueIndex default_index) const noexcept;

    void writeValue(ValueIndex index, std::string& out, ValStringContext context = ContextOther) const;
    void writeInt(ValueIndex index, std::string& out) const;
    void writeRational(ValueIndex index, std::string& out, ValStringContext context = ContextOther) const;
    template<bool is_negative=false> void writeWordRat(ValueIndex index, std::string& out, ValStringContext context = ContextOther) const;
    template<bool is_negative=false> void writeWordRat(KiCAS2::NativeRational rat, std::string& out, ValStringContext context = ContextOther) const;
    static void writeCommas(size_t start, std::string& out);

    bool isEqual(ValueIndex a, ValueIndex b) const noexcept;
    size_t hash(ValueIndex a) const noexcept;

    ValueIndex unifyDims(ValueIndex a, ValueIndex b) const noexcept;

    ValueIndex add(ValueIndex a, ValueIndex b);
    ValueIndex sub(ValueIndex a, ValueIndex b);

    ValueIndex clone(const ValueSystem& other_vs, ValueIndex other_val);

    static constexpr ValueIndex UNKNOWN = 0;
    static constexpr ValueIndex FALSE = UNKNOWN + 1;
    static constexpr ValueIndex TRUE = FALSE + 1;
    static constexpr ValueIndex AUTODIM = TRUE + 1;
    static constexpr ValueIndex ONE = AUTODIM + 1;
    static constexpr ValueIndex DEFAULT_SCALAR_DIM = ONE + 2;

private:
    std::vector<size_t> data = {
        VT_Unknown,
        VT_False,
        VT_True,
        VT_AutoDim,
        VT_Int, 1,
        VT_DefaultDim, ONE,
    };

    std::vector<fmpz> big_ints;
    std::vector<fmpq> big_rats;
    std::vector<KiCAS2::NativeRational> natrat;
    std::vector<KiCAS2::FloatingPoint> fp;
    std::string str_buffer;

    #ifndef NDEBUG
    std::unordered_set<ValueIndex> valid_types = {
        UNKNOWN,
        FALSE,
        TRUE,
        AUTODIM,
        ONE,
        DEFAULT_SCALAR_DIM,
    };
    bool isValidType(ValueIndex index) const noexcept { return valid_types.find(index) != valid_types.cend(); }
    #endif

    std::shared_ptr<KiCAS2::Node::NodePool> cas_pool;
    std::unique_ptr<KiCAS2::Node::NodeStack> cas_stack;

    KiCAS2::Node::NodePool& getCasPool();
    KiCAS2::Node::NodeStack& getCasStack();
    const KiCAS2::Node::Metadata& fmpzToCasNode(fmpz val);
};

}  // namespace Forscape

#endif  // #define FORSCAPE_VALUESYSTEM_H
