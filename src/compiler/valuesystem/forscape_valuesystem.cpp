#include "forscape_valuesystem.h"

#include "forscape_common.h"
#include "forscape_serial.h"
#include "ki_cas.h"
#include "ki_cas_native_float.h"
#include "ki_cas_native_integer.h"
#include "ki_cas_native_rational.h"
#include <Eigen/Dense>
#include <cmath>
#include <numbers>

namespace Forscape {

static constexpr KiCAS2::RationalPolicy toCasRationalPolicy(RationalConversionOption opt) noexcept {
    switch(opt){
        case RationalConversionOption::ARBITRARY_PRECISION: return KiCAS2::RationalPolicy::ArbitraryPrecision;
        case RationalConversionOption::CONVERT_ON_OVERFLOW: return KiCAS2::RationalPolicy::ConvertOnOverflow;
        case RationalConversionOption::CONVERT_TO_FLOAT:    return KiCAS2::RationalPolicy::ConvertToFloat;
    }
    return KiCAS2::RationalPolicy::ArbitraryPrecision;
}

static bool isIntegerCasNode(const KiCAS2::Node::Metadata& node) noexcept {
    switch(node.type){
        case KiCAS2::Node::TypeZero:
        case KiCAS2::Node::TypeIntNativePos:
        case KiCAS2::Node::TypeIntNativeNeg:
        case KiCAS2::Node::TypeIntBig:
            return true;
        default:
            return false;
    }
}

ValueSystem::ValueSystem() noexcept
    : data{
        VT_Unknown,
        VT_CasNode, reinterpret_cast<size_t>(&KiCAS2::Node::FALSE),
        VT_CasNode, reinterpret_cast<size_t>(&KiCAS2::Node::TRUE),
        VT_AutoDim,
        VT_CasNode, reinterpret_cast<size_t>(&KiCAS2::Node::Integer::getStaticMemoisedPositive(1).metadata),
        VT_DefaultDim, ONE,
    } {}

ValueSystem::ValueSystem(const ValueSystem& other)
    : data(other.data),
      str_buffer(other.str_buffer),
      closures(other.closures),
      matrices(other.matrices),
      duals(other.duals),
      #ifndef NDEBUG
      valid_types(other.valid_types),
      #endif
      cas_pool(other.cas_pool) {}

ValueSystem::~ValueSystem() noexcept = default;

ValueType ValueSystem::getType(ValueIndex index) const noexcept {
    assert(isValidType(index));
    return static_cast<ValueType>(data[index]);
}

ValueIndex ValueSystem::createInteger(std::string_view str) {
    mpz_t val;
    KiCAS2::mpz_init_set_strview(val, str);
    return wrapCasNode(&KiCAS2::Node::Integer::memoiseIntWithOwnership(*val, getCasPool()));
}

ValueIndex ValueSystem::createIntegerScientific(std::string_view str) {
    return createInteger(KiCAS2::fmpz_from_scientific_str(str));
}

ValueIndex ValueSystem::createInteger(fmpz big_int) {
    const KiCAS2::Node::Metadata& node = fmpzToCasNode(big_int);
    fmpz_clear(&big_int);
    return wrapCasNode(&node);
}

ValueIndex ValueSystem::createInt64(int64_t val) {
    KiCAS2::Node::NodePool& pool = getCasPool();
    if(val >= 0) return wrapCasNode(&KiCAS2::Node::Integer::memoiseIntPositive(static_cast<uint64_t>(val), pool).metadata);
    const uint64_t mag = static_cast<uint64_t>(-(val + 1)) + 1u;
    return wrapCasNode(&KiCAS2::Node::Integer::memoiseIntNegative(mag, pool).metadata);
}

ValueIndex ValueSystem::createRationalFromDecimal(std::string_view str) {
    return createRational(KiCAS2::fmpq_from_decimal_str(str));
}

ValueIndex ValueSystem::createRationalFromScientificDecimal(std::string_view str) {
    return createRational(KiCAS2::fmpq_from_scientific_str(str));
}

ValueIndex ValueSystem::createRational(fmpq big_rat) {
    mpq_t q;
    mpq_init(q);
    fmpq_get_mpq(q, &big_rat);
    fmpq_clear(&big_rat);
    return wrapCasNode(&KiCAS2::Node::Rational::memoiseRatWithOwnership(*q, getCasPool()));
}

ValueIndex ValueSystem::createFloatFromDecimal(std::string_view str, RationalConversionOption opt) {
    if(opt == RationalConversionOption::CONVERT_ON_OVERFLOW){
        KiCAS2::NativeRational rat;
        if(KiCAS2::ckd_strdecimal2rat(&rat, str) == false)
            return wrapCasNode(&KiCAS2::Node::Rational::memoiseRationalPositive(rat, getCasPool()));
    }

    auto parsed = KiCAS2::strdecimal2floatingpoint(str);
    assert(parsed.has_value());
    return wrapCasNode(&KiCAS2::Node::Float::memoiseFloat(*parsed, getCasPool()));
}

ValueIndex ValueSystem::createFloatFromScientificDecimal(std::string_view str, RationalConversionOption opt) {
    if(opt == RationalConversionOption::CONVERT_ON_OVERFLOW){
        KiCAS2::NativeRational rat;
        if(KiCAS2::ckd_strscientific2rat(&rat, str) == false)
            return wrapCasNode(&KiCAS2::Node::Rational::memoiseRationalPositive(rat, getCasPool()));
    }

    auto parsed = KiCAS2::strdecimal2floatingpoint(str);
    assert(parsed.has_value());
    return wrapCasNode(&KiCAS2::Node::Float::memoiseFloat(*parsed, getCasPool()));
}

ValueIndex ValueSystem::createFloat(KiCAS2::FloatingPoint val) {
    return wrapCasNode(&KiCAS2::Node::Float::memoiseFloat(val, getCasPool()));
}

ValueIndex ValueSystem::createString(std::string_view str) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( markValidType(index); )
    data.push_back(VT_String);
    data.push_back(str_buffer.size());
    data.push_back(str.size());

    str_buffer += str;

    return index;
}

ValueIndex ValueSystem::concatStrings(ValueIndex a, ValueIndex b) {
    const ValueIndex pair[2] = {a, b};
    return concatStrings(pair);
}

ValueIndex ValueSystem::concatStrings(std::span<const ValueIndex> vals) {
    assert(!vals.empty());
    if(vals.size() == 1) return vals[0];

    size_t total_len = 0;
    for(ValueIndex v : vals){
        assert(getType(v) == VT_String);
        total_len += data[v+2];
    }

    const size_t start = str_buffer.size();
    str_buffer.reserve(start + total_len);
    for(ValueIndex v : vals){
        // Safe: reserve() guarantees str_buffer will not reallocate during append
        str_buffer.append(str_buffer.data() + data[v+1], data[v+2]);
    }

    const ValueIndex index = data.size();
    DEBUG_ONLY( markValidType(index); )
    data.push_back(VT_String);
    data.push_back(start);
    data.push_back(total_len);
    return index;
}

std::string_view ValueSystem::readString(ValueIndex index) const noexcept {
    assert(getType(index) == VT_String);
    return std::string_view(str_buffer.data() + data[index+1], data[index+2]);
}

ValueIndex ValueSystem::createClosure(
        const void* fn, std::vector<ValueIndex> val_caps, std::vector<size_t> ref_cells) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( markValidType(index); )
    data.push_back(VT_Closure);
    data.push_back(closures.size());
    closures.push_back(ClosureData{fn, std::move(val_caps), std::move(ref_cells)});
    return index;
}

const ValueSystem::ClosureData& ValueSystem::readClosure(ValueIndex index) const noexcept {
    assert(getType(index) == VT_Closure);
    return closures[data[index + 1]];
}

template<Code::Op op>
ValueIndex ValueSystem::createIrrationalNumber() {
    switch (op) {
        case Code::OP_EULERS_NUMBER: return wrapCasNode(&KiCAS2::Node::E);
        case Code::OP_PI: return wrapCasNode(&KiCAS2::Node::PI);
        default: assert(false); return UNKNOWN;
    }
}
template ValueIndex ValueSystem::createIrrationalNumber<Code::OP_EULERS_NUMBER>();
template ValueIndex ValueSystem::createIrrationalNumber<Code::OP_PI>();

ValueIndex ValueSystem::createSymbol(const std::string_view id) {
    return wrapCasNode(&KiCAS2::Node::Symbol::createSymbol(id, getCasPool()).metadata);
}

ValueIndex ValueSystem::wrapCasNode(const KiCAS2::Node::Metadata* cas_node) {
    assert(cas_node != nullptr);
    const ValueIndex index = data.size();
    DEBUG_ONLY( markValidType(index); )
    data.push_back(VT_CasNode);
    data.push_back(reinterpret_cast<size_t>(cas_node));

    return index;
}

const KiCAS2::Node::Metadata* ValueSystem::readCasNode(ValueIndex index) const noexcept {
    assert(getType(index) == VT_CasNode);
    return reinterpret_cast<const KiCAS2::Node::Metadata*>(data[index+1]);
}

ValueIndex ValueSystem::createDefaultDim(ValueIndex default_value) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( markValidType(index); )
    data.push_back(VT_DefaultDim);
    data.push_back(default_value);

    return index;
}

ValueIndex ValueSystem::dimDefaultValue(ValueIndex default_index) const noexcept {
    assert(getType(default_index) == VT_DefaultDim);
    return data[default_index+1];
}

void ValueSystem::writeValue(ValueIndex index, std::string& out, ValStringContext context) const {
    switch (getType(index)) {
        case VT_AutoDim: out += "AutoDim"; break;
        case VT_CasNode: writeCasNode(*readCasNode(index), out, context); break;
        case VT_Closure: out += "Function"; break;
        case VT_DefaultDim: out += "Default<"; writeValue(dimDefaultValue(index), out); out += '>'; break;
        case VT_DynamicDim: out += "DynamicDim"; break;
        case VT_Matrix: {
            const MatrixData& m = readMatrix(index);
            if(m.rows == 1 && m.cols == 1 && context == ContextPrint){
                writeValue(m.elems[0], out, context);
            }else if((context == ContextTooltip && (m.rows > 6 || m.cols > 6)) ||
                     m.rows > 255 || m.cols > 255){
                out += "Matrix (";
                KiCAS2::write_native_int(out, m.rows);
                out += "×";
                KiCAS2::write_native_int(out, m.cols);
                out += ')';
            }else{
                out += "⁜[";
                KiCAS2::write_native_int(out, m.rows);
                out += 'x';
                KiCAS2::write_native_int(out, m.cols);
                out += ']';
                const ValStringContext elem_ctx = (context == ContextTooltip) ? ContextOther : context;
                for(ValueIndex e : m.elems){
                    out += "⏴";
                    writeValue(e, out, elem_ctx);
                    out += "⏵";
                }
            }
            break;
        }
        case VT_String:
            if(context == ContextPrint){
                removeEscapes(readString(index), out);
            }else{
                out += '"'; out += readString(index); out += '"';
            }
            break;
        case VT_Unknown: out += "Unknown"; break;
        default: assert(false);
    }
}

void ValueSystem::formatIntDigits(size_t start, std::string& out) {
    const size_t last = out.size() - 1;
    size_t num_zeros = 0;
    while(last - num_zeros > start && out[last - num_zeros] == '0') num_zeros++;

    if(num_zeros > 7){
        out.resize(out.size() - num_zeros);
        writeCommas(start, out);
        out += 'e';
        KiCAS2::write_native_int(out, num_zeros);
    }else{
        writeCommas(start, out);
    }
}

void ValueSystem::writeCasNode(const KiCAS2::Node::Metadata& node, std::string& out, ValStringContext context) {
    switch(node.type){
        case KiCAS2::Node::TypeLiteralFalse:
            out += "false";
            return;

        case KiCAS2::Node::TypeLiteralTrue:
            out += "true";
            return;

        case KiCAS2::Node::TypeZero:
            out += '0';
            return;

        case KiCAS2::Node::TypeIntNativePos: {
            const size_t start = out.size();
            KiCAS2::write_native_int(out, KiCAS2::Node::NativeIntegerNode::downcast(node).payload);
            if(context != ContextPrint) formatIntDigits(start, out);
            return;
        }

        case KiCAS2::Node::TypeIntNativeNeg: {
            out += '-';
            const size_t start = out.size();
            KiCAS2::write_native_int(out, KiCAS2::Node::NativeIntegerNode::downcast(node).payload);
            if(context != ContextPrint) formatIntDigits(start, out);
            return;
        }

        case KiCAS2::Node::TypeIntBig: {
            const __mpz_struct& z = KiCAS2::Node::BigIntegerNode::downcast(node).payload;
            const size_t start = out.size() + (z._mp_size < 0 ? 1 : 0);
            KiCAS2::write_big_int(out, &z);
            if(context != ContextPrint) formatIntDigits(start, out);
            return;
        }

        case KiCAS2::Node::TypeRatNativePos:
            writeWordRat<false>(KiCAS2::Node::NativeRationalNode::downcast(node).payload, out, context);
            return;

        case KiCAS2::Node::TypeRatNativeNeg:
            writeWordRat<true>(KiCAS2::Node::NativeRationalNode::downcast(node).payload, out, context);
            return;

        case KiCAS2::Node::TypeRatBig: {
            const __mpq_struct& q = KiCAS2::Node::BigRationalNode::downcast(node).payload;
            KiCAS2::write_big_rational(out, &q);
            if(context == ContextTooltip){
                out += "\n ≈ ";
                KiCAS2::write_float(out, mpq_get_d(&q));
            }
            return;
        }

        case KiCAS2::Node::TypeFloat:
            KiCAS2::write_float(out, KiCAS2::Node::FloatNode::downcast(node).payload);
            return;

        default:
            KiCAS2::appendStringTypeset(out, node);
            return;
    }
}

template<bool is_negative>
void ValueSystem::writeWordRat(KiCAS2::NativeRational rat, std::string& out, ValStringContext context) {
    rat.reduceInPlace();
    if(rat.den == 1){
        if(is_negative) out += '-';
        KiCAS2::write_native_int(out, rat.num);
    }else if(context == ContextPrint){
        if(is_negative) out += '-';
        KiCAS2::write_float(out, static_cast<KiCAS2::FloatingPoint>(rat));
    }else{
        if(is_negative) out += '-';
        KiCAS2::write_native_rational(out, rat);
        if(context != ContextTooltip) return;
        out += "\n ";
        std::string decimal_str;
        if(KiCAS2::write_native_rational_in_decimal_fmt(decimal_str, rat)){
            if(is_negative) out += "= -";
            else out += "= ";
            out += decimal_str;
        }else{
            if(is_negative) out += "≈ -";
            else out += "≈ ";
            KiCAS2::write_float(out, static_cast<KiCAS2::FloatingPoint>(rat));
        }
    }
}
template void ValueSystem::writeWordRat<false>(KiCAS2::NativeRational rat, std::string& out, ValStringContext context);
template void ValueSystem::writeWordRat<true>(KiCAS2::NativeRational rat, std::string& out, ValStringContext context);

void ValueSystem::writeCommas(size_t start, std::string& out) {
    const size_t len = out.size() - start;
    assert(len >= 1);
    size_t num_commas = (len-1) / 3;
    size_t pre_index = out.size()-1;
    out.resize(out.size() + num_commas);
    size_t post_index = out.size()-1;
    while(num_commas --> 0){
        out[post_index--] = out[pre_index--];
        out[post_index--] = out[pre_index--];
        out[post_index--] = out[pre_index--];
        out[post_index--] = ',';
    }
}

bool ValueSystem::isEqual(ValueIndex a, ValueIndex b) const noexcept {
    const ValueType type = getType(a);
    if(getType(b) != type) return false;

    switch(type){
        case VT_AutoDim: return true;
        case VT_DefaultDim: return isEqual(dimDefaultValue(a), dimDefaultValue(b));
        case VT_DynamicDim: return true;
        case VT_CasNode: return readCasNode(a) == readCasNode(b);
        case VT_Matrix: {
            const MatrixData& ma = readMatrix(a);
            const MatrixData& mb = readMatrix(b);
            if(ma.rows != mb.rows || ma.cols != mb.cols) return false;
            for(size_t i = 0; i < ma.elems.size(); i++){
                if(!isEqual(ma.elems[i], mb.elems[i])) return false;
            }
            return true;
        }
        case VT_String: return readString(a) == readString(b);
        case VT_Unknown: return true;
    }
    return false;
}

bool ValueSystem::isZero(ValueIndex a) const noexcept {
    return getType(a) == VT_CasNode && readCasNode(a)->type == KiCAS2::Node::TypeZero;
}

bool ValueSystem::isNumericZero(ValueIndex a) const noexcept {
    if(getType(a) == VT_Dual) return isNumericZero(dualVal(a));
    if(getType(a) != VT_CasNode) return false;
    const KiCAS2::Node::Metadata* node = readCasNode(a);
    if(node->type == KiCAS2::Node::TypeZero) return true;
    if(node->type == KiCAS2::Node::TypeFloat)
        return KiCAS2::Node::FloatNode::downcast(*node).payload == static_cast<KiCAS2::FloatingPoint>(0.0);
    return false;
}

bool ValueSystem::isOne(ValueIndex a) const noexcept {
    if(getType(a) != VT_CasNode) return false;
    const KiCAS2::Node::Metadata* node = readCasNode(a);
    return node == &KiCAS2::Node::Integer::getStaticMemoisedPositive(1).metadata;
}

bool ValueSystem::isTrue(ValueIndex a) const noexcept {
    return getType(a) == VT_CasNode && readCasNode(a)->type == KiCAS2::Node::TypeLiteralTrue;
}

bool ValueSystem::isFalse(ValueIndex a) const noexcept {
    return getType(a) == VT_CasNode && readCasNode(a)->type == KiCAS2::Node::TypeLiteralFalse;
}

bool ValueSystem::isNan(ValueIndex a) const noexcept {
    if(getType(a) == VT_Dual) return isNan(readDual(a).val) || isNan(readDual(a).dot);
    if(getType(a) != VT_CasNode) return false;
    const KiCAS2::Node::Metadata* node = readCasNode(a);
    if(node->type == KiCAS2::Node::TypeFloat)
        return std::isnan(KiCAS2::Node::FloatNode::downcast(*node).payload);
    return false;
}

bool ValueSystem::isNegativeNumeric(ValueIndex a) const noexcept {
    if(getType(a) != VT_CasNode) return false;
    const KiCAS2::Node::Metadata& node = *readCasNode(a);
    switch(node.type){
        case KiCAS2::Node::TypeIntNativeNeg:
        case KiCAS2::Node::TypeRatNativeNeg:
            return true;
        case KiCAS2::Node::TypeIntBig:
            return mpz_sgn(&KiCAS2::Node::BigIntegerNode::downcast(node).payload) < 0;
        case KiCAS2::Node::TypeRatBig:
            return mpq_sgn(&KiCAS2::Node::BigRationalNode::downcast(node).payload) < 0;
        case KiCAS2::Node::TypeFloat:
            return KiCAS2::Node::FloatNode::downcast(node).payload < static_cast<KiCAS2::FloatingPoint>(0.0);
        default:
            return false;
    }
}

bool ValueSystem::isNonNegativeIntegerNumeric(ValueIndex a) const noexcept {
    if(getType(a) != VT_CasNode) return false;
    const KiCAS2::Node::Metadata& node = *readCasNode(a);
    switch(node.type){
        case KiCAS2::Node::TypeIntBig: return mpz_sgn(&KiCAS2::Node::BigIntegerNode::downcast(node).payload) >= 0;
        case KiCAS2::Node::TypeIntNativePos: return true;
        case KiCAS2::Node::TypeZero: return true;
        default: return false;
    }
}

bool ValueSystem::extractInt64(ValueIndex a, int64_t& out) const noexcept {
    if(getType(a) != VT_CasNode) return false;
    const KiCAS2::Node::Metadata& node = *readCasNode(a);
    switch(node.type){
        case KiCAS2::Node::TypeIntBig: {
            const __mpz_struct& z = KiCAS2::Node::BigIntegerNode::downcast(node).payload;
            if(!mpz_fits_slong_p(&z)) return false;
            out = static_cast<int64_t>(mpz_get_si(&z));
            return true;
        }
        case KiCAS2::Node::TypeIntNativeNeg: {
            const uint64_t mag = KiCAS2::Node::NativeIntegerNode::downcast(node).payload;
            constexpr uint64_t max_neg_mag = static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + 1u;
            if(mag > max_neg_mag) return false;
            out = (mag == max_neg_mag) ? std::numeric_limits<int64_t>::min() : -static_cast<int64_t>(mag);
            return true;
        }
        case KiCAS2::Node::TypeIntNativePos: {
            const uint64_t mag = KiCAS2::Node::NativeIntegerNode::downcast(node).payload;
            if(mag > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) return false;
            out = static_cast<int64_t>(mag);
            return true;
        }
        case KiCAS2::Node::TypeZero: out = 0; return true;
        default: return false;
    }
}

static bool evalCasNodeToFloat(const KiCAS2::Node::Metadata& node, KiCAS2::FloatingPoint& out) noexcept;

static constexpr const char* kComplexResultError =
    "Complex result in real-only mode\n(Choose setting \"Complex Support\" as \"Enabled\" if complex results are intended.)";
static constexpr const char* kComplexNotImplementedError =
    "Complex arithmetic is not yet implemented";
static constexpr const char* kZeroToZeroError =
    "0⁰ is undefined\n(Choose setting \"Zero To Zero Power\" as \"Zero\" or \"One\" if a convention is intended.)";

static bool isIntegerCasValue(const KiCAS2::Node::Metadata& node) noexcept {
    switch(node.type){
        case KiCAS2::Node::TypeFloat: {
            const KiCAS2::FloatingPoint f = KiCAS2::Node::FloatNode::downcast(node).payload;
            return std::isfinite(f) && std::trunc(f) == f;
        }
        case KiCAS2::Node::TypeIntBig: return true;
        case KiCAS2::Node::TypeIntNativeNeg: return true;
        case KiCAS2::Node::TypeIntNativePos: return true;
        case KiCAS2::Node::TypeZero: return true;
        default: return false;
    }
}

static const char* checkLogDomain(KiCAS2::FloatingPoint x, const char* complex_err) noexcept {
    if(x == 0.0) return "Logarithm of zero is undefined";
    return (x < 0.0) ? complex_err : nullptr;
}

static const char* checkArcSecCscDomain(KiCAS2::FloatingPoint x, const char* complex_err) noexcept {
    if(x == 0.0) return "Math domain error";
    return (x > -1.0 && x < 1.0) ? complex_err : nullptr;
}

static const char* checkArctanhDomain(KiCAS2::FloatingPoint x, const char* complex_err) noexcept {
    if(x == -1.0 || x == 1.0) return "Math domain error";
    return (x < -1.0 || x > 1.0) ? complex_err : nullptr;
}

static const char* checkArccothDomain(KiCAS2::FloatingPoint x, const char* complex_err) noexcept {
    if(x == -1.0 || x == 1.0) return "Math domain error";
    return (x > -1.0 && x < 1.0) ? complex_err : nullptr;
}

static const char* checkArcsechDomain(KiCAS2::FloatingPoint x, const char* complex_err) noexcept {
    if(x == 0.0) return "Math domain error";
    return (x < 0.0 || x > 1.0) ? complex_err : nullptr;
}

const char* ValueSystem::checkUnaryMathDomain(
        Code::Op op, ValueIndex a, ComplexSupportOption complex_opt) const noexcept {
    if(getType(a) == VT_Dual) a = dualVal(a);
    if(getType(a) != VT_CasNode) return nullptr;
    const KiCAS2::Node::Metadata& node = *readCasNode(a);

    if(op == Code::OP_FACTORIAL)
        return isNegativeNumeric(a) ? "Factorial requires non-negative operand" : nullptr;

    KiCAS2::FloatingPoint x = 0.0;
    if(!evalCasNodeToFloat(node, x) || std::isnan(x)) return nullptr;

    const char* complex_err = (complex_opt == ComplexSupportOption::ENABLED)
        ? kComplexNotImplementedError : kComplexResultError;

    switch(op){
        case Code::OP_ARCCOSECANT: return checkArcSecCscDomain(x, complex_err);
        case Code::OP_ARCCOSINE: return (x < -1.0 || x > 1.0) ? complex_err : nullptr;
        case Code::OP_ARCSECANT: return checkArcSecCscDomain(x, complex_err);
        case Code::OP_ARCSINE: return (x < -1.0 || x > 1.0) ? complex_err : nullptr;
        case Code::OP_HYPERBOLIC_ARCCOSINE: return (x < 1.0) ? complex_err : nullptr;
        case Code::OP_HYPERBOLIC_ARCCOTANGENT: return checkArccothDomain(x, complex_err);
        case Code::OP_HYPERBOLIC_ARCSECANT: return checkArcsechDomain(x, complex_err);
        case Code::OP_HYPERBOLIC_ARCTANGENT: return checkArctanhDomain(x, complex_err);
        case Code::OP_LOGARITHM: return checkLogDomain(x, complex_err);
        case Code::OP_NATURAL_LOG: return checkLogDomain(x, complex_err);
        case Code::OP_SQRT: return (x < 0.0) ? complex_err : nullptr;
        default: return nullptr;
    }
}

const char* ValueSystem::checkBinaryMathDomain(
        Code::Op op, ValueIndex a, ValueIndex b,
        ComplexSupportOption complex_opt,
        ZeroToZeroPowerOption zero_pow_opt) const noexcept {
    if(getType(a) == VT_Dual) a = dualVal(a);
    if(getType(b) == VT_Dual) b = dualVal(b);
    if(op == Code::OP_BINOMIAL) return checkBinomialDomain(a, b);
    if(getType(a) != VT_CasNode || getType(b) != VT_CasNode) return nullptr;

    const KiCAS2::Node::Metadata& lhs = *readCasNode(a);
    const KiCAS2::Node::Metadata& rhs = *readCasNode(b);
    const char* complex_err = (complex_opt == ComplexSupportOption::ENABLED)
        ? kComplexNotImplementedError : kComplexResultError;

    switch(op){
        case Code::OP_LOGARITHM_BASE: {
            KiCAS2::FloatingPoint x = 0.0, base = 0.0;
            if(!evalCasNodeToFloat(lhs, x) || !evalCasNodeToFloat(rhs, base)) return nullptr;
            if(x == 0.0 || base == 0.0 || base == 1.0) return "Math domain error";
            return (x < 0.0 || base < 0.0) ? complex_err : nullptr;
        }
        case Code::OP_MODULUS: return isNumericZero(b) ? "Division by zero" : nullptr;
        case Code::OP_POWER: {
            const bool a_zero = isNumericZero(a);
            const bool b_zero = isNumericZero(b);
            if(a_zero && b_zero)
                return (zero_pow_opt == ZeroToZeroPowerOption::UNDEFINED) ? kZeroToZeroError : nullptr;
            if(a_zero && isNegativeNumeric(b)) return "Division by zero";
            KiCAS2::FloatingPoint base = 0.0;
            return (evalCasNodeToFloat(lhs, base) && base < 0.0 && !isIntegerCasValue(rhs)) ? complex_err : nullptr;
        }
        case Code::OP_ROOT: {
            if(isNumericZero(b)) return "Division by zero";
            KiCAS2::FloatingPoint x = 0.0;
            return (evalCasNodeToFloat(lhs, x) && x < 0.0) ? complex_err : nullptr;
        }
        default: return nullptr;
    }
}

const char* ValueSystem::checkBinomialDomain(ValueIndex n, ValueIndex k) const noexcept {
    if(getType(n) != VT_CasNode || getType(k) != VT_CasNode) return nullptr;
    const KiCAS2::Node::Metadata& n_node = *readCasNode(n);
    const KiCAS2::Node::Metadata& k_node = *readCasNode(k);

    auto isNeg = [](const KiCAS2::Node::Metadata& m) noexcept -> bool {
        if(m.type == KiCAS2::Node::TypeIntNativeNeg) return true;
        if(m.type == KiCAS2::Node::TypeIntBig)
            return mpz_sgn(&KiCAS2::Node::BigIntegerNode::downcast(m).payload) < 0;
        return false;
    };

    if(isNeg(n_node)) return "Binomial coefficient requires n ≥ 0";
    if(isNeg(k_node)) return "Binomial coefficient requires k ≥ 0";

    if(n_node.type == KiCAS2::Node::TypeZero){
        if(k_node.type != KiCAS2::Node::TypeZero) return "Binomial coefficient requires k ≤ n";
    }else if(n_node.type == KiCAS2::Node::TypeIntNativePos && k_node.type == KiCAS2::Node::TypeIntNativePos){
        if(KiCAS2::Node::NativeIntegerNode::downcast(k_node).payload >
           KiCAS2::Node::NativeIntegerNode::downcast(n_node).payload)
            return "Binomial coefficient requires k ≤ n";
    }else if(n_node.type == KiCAS2::Node::TypeIntNativePos && k_node.type == KiCAS2::Node::TypeIntBig){
        return "Binomial coefficient requires k ≤ n";
    }else if(n_node.type == KiCAS2::Node::TypeIntBig && k_node.type == KiCAS2::Node::TypeIntBig){
        if(mpz_cmp(&KiCAS2::Node::BigIntegerNode::downcast(k_node).payload,
                   &KiCAS2::Node::BigIntegerNode::downcast(n_node).payload) > 0)
            return "Binomial coefficient requires k ≤ n";
    }
    return nullptr;
}

size_t ValueSystem::hash(ValueIndex a) const noexcept {
    switch(getType(a)){
        case VT_AutoDim: return std::hash<size_t>{}(VT_AutoDim);
        case VT_DefaultDim: return std::hash<size_t>{}(VT_DefaultDim) ^ hash(dimDefaultValue(a));
        case VT_DynamicDim: return std::hash<size_t>{}(VT_DynamicDim);
        case VT_CasNode: return std::hash<const KiCAS2::Node::Metadata*>{}(readCasNode(a));
        case VT_Matrix: {
            const MatrixData& m = readMatrix(a);
            size_t h = (m.rows * 1315423911uLL) ^ (m.cols * 2654435761uLL);
            for(ValueIndex e : m.elems) h ^= (h << 5) ^ (h >> 2) ^ hash(e);
            return h;
        }
        case VT_String: return std::hash<std::string_view>{}(readString(a));
        case VT_Unknown: return std::hash<size_t>{}(VT_Unknown);
    }
    return 0;
}

ValueIndex ValueSystem::unifyDims(ValueIndex a, ValueIndex b) const noexcept {
    ValueType a_type = getType(a);
    ValueType b_type = getType(b);
    if(a_type == VT_AutoDim) return b;
    if(b_type == VT_AutoDim) return a;
    if(a_type == VT_DefaultDim) return b;
    if(b_type == VT_DefaultDim) return a;
    if(a_type == VT_CasNode && !isIntegerCasNode(*readCasNode(a))) return b;

    return a;
}

ValueIndex ValueSystem::addDim(ValueIndex a, ValueIndex b) {
    ValueType a_type = getType(a);
    ValueType b_type = getType(b);

    if(a_type == VT_Unknown || b_type == VT_Unknown) return UNKNOWN;
    if(a_type == VT_AutoDim || b_type == VT_AutoDim) return AUTODIM;
    if(a_type == VT_DefaultDim && b_type == VT_DefaultDim)
        return createDefaultDim(addDim(dimDefaultValue(a), dimDefaultValue(b)));
    if(a_type == VT_DefaultDim) return createDefaultDim(addDim(dimDefaultValue(a), b));
    if(b_type == VT_DefaultDim) return createDefaultDim(addDim(a, dimDefaultValue(b)));

    return addScalar(a, b);
}

ValueIndex ValueSystem::subDim(ValueIndex a, ValueIndex b) {
    ValueType a_type = getType(a);
    ValueType b_type = getType(b);

    if(a_type == VT_Unknown || b_type == VT_Unknown) return UNKNOWN;
    if(a_type == VT_AutoDim || b_type == VT_AutoDim) return AUTODIM;
    if(a_type == VT_DefaultDim) return createDefaultDim(subDim(dimDefaultValue(a), b));
    if(b_type == VT_DefaultDim) return createDefaultDim(subDim(a, dimDefaultValue(b)));

    return subScalar(a, b);
}

ValueIndex ValueSystem::addScalar(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    if(getType(a) == VT_Dual || getType(b) == VT_Dual){
        const ValueIndex v = addScalar(dualVal(a), dualVal(b), opt);
        const ValueIndex d = addScalar(dualDot(a), dualDot(b), opt);
        return createDual(v, d);
    }
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    return wrapCasNode(&KiCAS2::Node::scalarAdd(*readCasNode(a), *readCasNode(b), stack, getCasPool()));
}

ValueIndex ValueSystem::addScalars(std::span<const ValueIndex> vals, RationalConversionOption opt) {
    assert(!vals.empty());
    if(vals.size() == 1) return vals[0];
    if(vals.size() == 2) return addScalar(vals[0], vals[1], opt);

    bool has_dual = false;
    for(ValueIndex v : vals){
        if(getType(v) == VT_Dual){ has_dual = true; break; }
    }
    if(has_dual){
        ValueIndex acc = vals[0];
        for(size_t i = 1; i < vals.size(); i++) acc = addScalar(acc, vals[i], opt);
        return acc;
    }

    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    KiCAS2::Node::NodeStack::Frame frame(stack);
    for(ValueIndex v : vals){
        assert(getType(v) == VT_CasNode);
        frame.push(*readCasNode(v));
    }
    return wrapCasNode(&KiCAS2::Node::scalarAdd(frame, stack, getCasPool()));
}

ValueIndex ValueSystem::subScalar(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    if(getType(a) == VT_Dual || getType(b) == VT_Dual){
        const ValueIndex v = subScalar(dualVal(a), dualVal(b), opt);
        const ValueIndex d = subScalar(dualDot(a), dualDot(b), opt);
        return createDual(v, d);
    }
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    return wrapCasNode(&KiCAS2::Node::scalarSub(*readCasNode(a), *readCasNode(b), stack, getCasPool()));
}

ValueIndex ValueSystem::negScalar(ValueIndex a, RationalConversionOption opt) {
    if(getType(a) == VT_Dual){
        const ValueIndex v = negScalar(dualVal(a), opt);
        const ValueIndex d = negScalar(dualDot(a), opt);
        return createDual(v, d);
    }
    assert(getType(a) == VT_CasNode);
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    return wrapCasNode(&KiCAS2::Node::scalarNeg(*readCasNode(a), stack, getCasPool()));
}

ValueIndex ValueSystem::mulScalar(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    if(getType(a) == VT_Dual || getType(b) == VT_Dual){
        const ValueIndex av = dualVal(a), ad = dualDot(a);
        const ValueIndex bv = dualVal(b), bd = dualDot(b);
        const ValueIndex v = mulScalar(av, bv, opt);
        const ValueIndex d = addScalar(mulScalar(ad, bv, opt), mulScalar(av, bd, opt), opt);
        return createDual(v, d);
    }
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    return wrapCasNode(&KiCAS2::Node::scalarMul(*readCasNode(a), *readCasNode(b), stack, getCasPool()));
}

ValueIndex ValueSystem::mulScalars(std::span<const ValueIndex> vals, RationalConversionOption opt) {
    assert(!vals.empty());
    if(vals.size() == 1) return vals[0];
    if(vals.size() == 2) return mulScalar(vals[0], vals[1], opt);

    bool has_dual = false;
    for(ValueIndex v : vals){
        if(getType(v) == VT_Dual){ has_dual = true; break; }
    }
    if(has_dual){
        ValueIndex acc = vals[0];
        for(size_t i = 1; i < vals.size(); i++) acc = mulScalar(acc, vals[i], opt);
        return acc;
    }

    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    KiCAS2::Node::NodeStack::Frame frame(stack);
    for(ValueIndex v : vals){
        assert(getType(v) == VT_CasNode);
        frame.push(*readCasNode(v));
    }
    return wrapCasNode(&KiCAS2::Node::scalarMul(frame, stack, getCasPool()));
}

ValueIndex ValueSystem::divScalar(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    if(getType(a) == VT_Dual || getType(b) == VT_Dual){
        const ValueIndex av = dualVal(a), ad = dualDot(a);
        const ValueIndex bv = dualVal(b), bd = dualDot(b);
        const ValueIndex v = divScalar(av, bv, opt);
        const ValueIndex num = subScalar(mulScalar(ad, bv, opt), mulScalar(av, bd, opt), opt);
        const ValueIndex d = divScalar(num, mulScalar(bv, bv, opt), opt);
        return createDual(v, d);
    }
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));
    return wrapCasNode(&KiCAS2::Node::scalarDiv(*readCasNode(a), *readCasNode(b), stack, getCasPool()));
}

ValueIndex ValueSystem::logicalNot(ValueIndex a) {
    assert(getType(a) == VT_CasNode);
    return wrapCasNode(&KiCAS2::Node::logicalNot(*readCasNode(a), getCasPool()));
}

ValueIndex ValueSystem::logicalAnd(ValueIndex a, ValueIndex b) {
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    return wrapCasNode(&KiCAS2::Node::logicalAnd(*readCasNode(a), *readCasNode(b), getCasPool()));
}

ValueIndex ValueSystem::logicalAnd(std::span<const ValueIndex> vals) {
    assert(!vals.empty());
    if(vals.size() == 1){
        assert(getType(vals[0]) == VT_CasNode);
        return vals[0];
    }
    if(vals.size() == 2) return logicalAnd(vals[0], vals[1]);

    KiCAS2::Node::NodeStack::Frame frame(getCasStack());
    for(ValueIndex v : vals){
        assert(getType(v) == VT_CasNode);
        frame.push(*readCasNode(v));
    }
    return wrapCasNode(&KiCAS2::Node::logicalAnd(frame, getCasPool()));
}

ValueIndex ValueSystem::logicalOr(ValueIndex a, ValueIndex b) {
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    return wrapCasNode(&KiCAS2::Node::logicalOr(*readCasNode(a), *readCasNode(b), getCasPool()));
}

ValueIndex ValueSystem::logicalOr(std::span<const ValueIndex> vals) {
    assert(!vals.empty());
    if(vals.size() == 1){
        assert(getType(vals[0]) == VT_CasNode);
        return vals[0];
    }
    if(vals.size() == 2) return logicalOr(vals[0], vals[1]);

    KiCAS2::Node::NodeStack::Frame frame(getCasStack());
    for(ValueIndex v : vals){
        assert(getType(v) == VT_CasNode);
        frame.push(*readCasNode(v));
    }
    return wrapCasNode(&KiCAS2::Node::logicalOr(frame, getCasPool()));
}

ValueIndex ValueSystem::unaryScalarMath(Code::Op op, ValueIndex a, RationalConversionOption opt) {
    if(getType(a) == VT_Dual){
        const ValueIndex av = dualVal(a);
        const ValueIndex ad = dualDot(a);
        const ValueIndex fv = unaryScalarMath(op, av, opt);
        ValueIndex df = UNKNOWN;
        switch(op){
            case Code::OP_ABS:
                df = mulScalar(unaryScalarMath(Code::OP_SIGN_FUNCTION, av, opt), ad, opt);
                break;
            case Code::OP_ARCCOSINE:
                df = divScalar(negScalar(ad, opt), unaryScalarMath(Code::OP_SQRT, subScalar(ONE, mulScalar(av, av, opt), opt), opt), opt);
                break;
            case Code::OP_ARCSINE:
                df = divScalar(ad, unaryScalarMath(Code::OP_SQRT, subScalar(ONE, mulScalar(av, av, opt), opt), opt), opt);
                break;
            case Code::OP_ARCTANGENT:
                df = divScalar(ad, addScalar(ONE, mulScalar(av, av, opt), opt), opt);
                break;
            case Code::OP_COSINE:
                df = mulScalar(negScalar(unaryScalarMath(Code::OP_SINE, av, opt), opt), ad, opt);
                break;
            case Code::OP_EXP:
                df = mulScalar(fv, ad, opt);
                break;
            case Code::OP_HYPERBOLIC_COSINE:
                df = mulScalar(unaryScalarMath(Code::OP_HYPERBOLIC_SINE, av, opt), ad, opt);
                break;
            case Code::OP_HYPERBOLIC_SINE:
                df = mulScalar(unaryScalarMath(Code::OP_HYPERBOLIC_COSINE, av, opt), ad, opt);
                break;
            case Code::OP_HYPERBOLIC_TANGENT: {
                const ValueIndex ch = unaryScalarMath(Code::OP_HYPERBOLIC_COSINE, av, opt);
                df = divScalar(ad, mulScalar(ch, ch, opt), opt);
                break;
            }
            case Code::OP_LOGARITHM:
                df = divScalar(ad, mulScalar(av, unaryScalarMath(Code::OP_NATURAL_LOG, createInt64(10), opt), opt), opt);
                break;
            case Code::OP_NATURAL_LOG:
                df = divScalar(ad, av, opt);
                break;
            case Code::OP_SINE:
                df = mulScalar(unaryScalarMath(Code::OP_COSINE, av, opt), ad, opt);
                break;
            case Code::OP_SQRT:
                df = divScalar(ad, mulScalar(createInt64(2), fv, opt), opt);
                break;
            case Code::OP_TANGENT: {
                const ValueIndex c = unaryScalarMath(Code::OP_COSINE, av, opt);
                df = divScalar(ad, mulScalar(c, c, opt), opt);
                break;
            }
            default:
                df = createInt64(0);
                break;
        }
        return createDual(fv, df);
    }
    assert(getType(a) == VT_CasNode);
    const KiCAS2::Node::Metadata& arg = *readCasNode(a);
    KiCAS2::Node::NodePool& pool = getCasPool();
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));

    switch(op){
        case Code::OP_ABS:                     return wrapCasNode(&KiCAS2::Node::scalarAbs(arg, stack, pool));
        case Code::OP_ARCCOSECANT:             return wrapCasNode(&KiCAS2::Node::scalarArccsc(arg, stack, pool));
        case Code::OP_ARCCOSINE:               return wrapCasNode(&KiCAS2::Node::scalarArccos(arg, stack, pool));
        case Code::OP_ARCCOTANGENT:            return wrapCasNode(&KiCAS2::Node::scalarArccot(arg, stack, pool));
        case Code::OP_ARCSECANT:               return wrapCasNode(&KiCAS2::Node::scalarArcsec(arg, stack, pool));
        case Code::OP_ARCSINE:                 return wrapCasNode(&KiCAS2::Node::scalarArcsin(arg, stack, pool));
        case Code::OP_ARCTANGENT:              return wrapCasNode(&KiCAS2::Node::scalarArctan(arg, stack, pool));
        case Code::OP_CEIL:                    return wrapCasNode(&KiCAS2::Node::scalarCeil(arg, pool));
        case Code::OP_COMP_ERR_FUNC: {
            if(isNumericZero(a)) return ONE;
            KiCAS2::FloatingPoint x = 0.0;
            return evalCasNodeToFloat(arg, x) ? createFloat(std::erfc(x)) : UNKNOWN;
        }
        case Code::OP_COSECANT:                return wrapCasNode(&KiCAS2::Node::scalarCsc(arg, stack, pool));
        case Code::OP_COSINE:                  return wrapCasNode(&KiCAS2::Node::scalarCos(arg, stack, pool));
        case Code::OP_COTANGENT:               return wrapCasNode(&KiCAS2::Node::scalarCot(arg, stack, pool));
        case Code::OP_ERROR_FUNCTION: {
            if(isNumericZero(a)) return wrapCasNode(&KiCAS2::Node::Integer::memoiseIntPositive(0, pool).metadata);
            KiCAS2::FloatingPoint x = 0.0;
            return evalCasNodeToFloat(arg, x) ? createFloat(std::erf(x)) : UNKNOWN;
        }
        case Code::OP_EXP:                     return wrapCasNode(&KiCAS2::Node::scalarExp(arg, stack, pool));
        case Code::OP_FACTORIAL:               return wrapCasNode(&KiCAS2::Node::scalarFactorial(arg, pool));
        case Code::OP_FLOOR:                   return wrapCasNode(&KiCAS2::Node::scalarFloor(arg, pool));
        case Code::OP_HYPERBOLIC_ARCCOSECANT:  return wrapCasNode(&KiCAS2::Node::scalarArccsch(arg, stack, pool));
        case Code::OP_HYPERBOLIC_ARCCOSINE:    return wrapCasNode(&KiCAS2::Node::scalarArccosh(arg, stack, pool));
        case Code::OP_HYPERBOLIC_ARCCOTANGENT: return wrapCasNode(&KiCAS2::Node::scalarArccoth(arg, stack, pool));
        case Code::OP_HYPERBOLIC_ARCSECANT:    return wrapCasNode(&KiCAS2::Node::scalarArcsech(arg, stack, pool));
        case Code::OP_HYPERBOLIC_ARCSINE:      return wrapCasNode(&KiCAS2::Node::scalarArcsinh(arg, stack, pool));
        case Code::OP_HYPERBOLIC_ARCTANGENT:   return wrapCasNode(&KiCAS2::Node::scalarArctanh(arg, stack, pool));
        case Code::OP_HYPERBOLIC_COSECANT:     return wrapCasNode(&KiCAS2::Node::scalarCsch(arg, stack, pool));
        case Code::OP_HYPERBOLIC_COSINE:       return wrapCasNode(&KiCAS2::Node::scalarCosh(arg, stack, pool));
        case Code::OP_HYPERBOLIC_COTANGENT:    return wrapCasNode(&KiCAS2::Node::scalarCoth(arg, stack, pool));
        case Code::OP_HYPERBOLIC_SECANT:       return wrapCasNode(&KiCAS2::Node::scalarSech(arg, stack, pool));
        case Code::OP_HYPERBOLIC_SINE:         return wrapCasNode(&KiCAS2::Node::scalarSinh(arg, stack, pool));
        case Code::OP_HYPERBOLIC_TANGENT:      return wrapCasNode(&KiCAS2::Node::scalarTanh(arg, stack, pool));
        case Code::OP_LOGARITHM:               return wrapCasNode(&KiCAS2::Node::scalarLog(arg, KiCAS2::Node::Integer::getStaticMemoisedPositive(10).metadata, stack, pool));
        case Code::OP_NATURAL_LOG:             return wrapCasNode(&KiCAS2::Node::scalarLn(arg, stack, pool));
        case Code::OP_SECANT:                  return wrapCasNode(&KiCAS2::Node::scalarSec(arg, stack, pool));
        case Code::OP_SIGN_FUNCTION:           return wrapCasNode(&KiCAS2::Node::scalarSgn(arg, stack, pool));
        case Code::OP_SINE:                    return wrapCasNode(&KiCAS2::Node::scalarSin(arg, stack, pool));
        case Code::OP_SQRT:                    return wrapCasNode(&KiCAS2::Node::scalarSqrt(arg, stack, pool));
        case Code::OP_TANGENT:                 return wrapCasNode(&KiCAS2::Node::scalarTan(arg, stack, pool));
        default: assert(false); return UNKNOWN;
    }
}

ValueIndex ValueSystem::binaryScalarMath(
        Code::Op op, ValueIndex a, ValueIndex b,
        RationalConversionOption opt, ZeroToZeroPowerOption zero_pow_opt) {
    if(getType(a) == VT_Dual || getType(b) == VT_Dual){
        const ValueIndex av = dualVal(a), ad = dualDot(a);
        const ValueIndex bv = dualVal(b), bd = dualDot(b);
        if(op == Code::OP_POWER){
            const ValueIndex fv = binaryScalarMath(op, av, bv, opt, zero_pow_opt);
            if(isZero(bd)){
                // Fast path for a(t)^c: c * a^(c-1) * a' (safe even when a == 0 or a < 0)
                const ValueIndex exp_m1 = subScalar(bv, ONE, opt);
                const ValueIndex pow_m1 = binaryScalarMath(op, av, exp_m1, opt, zero_pow_opt);
                const ValueIndex df = mulScalar(mulScalar(bv, pow_m1, opt), ad, opt);
                return createDual(fv, df);
            }
            const ValueIndex term1 = mulScalar(bd, unaryScalarMath(Code::OP_NATURAL_LOG, av, opt), opt);
            const ValueIndex term2 = isZero(ad) ? createInt64(0) : divScalar(mulScalar(bv, ad, opt), av, opt);
            const ValueIndex df = mulScalar(fv, addScalar(term1, term2, opt), opt);
            return createDual(fv, df);
        }
        return binaryScalarMath(op, av, bv, opt, zero_pow_opt);
    }
    assert(getType(a) == VT_CasNode && getType(b) == VT_CasNode);
    const KiCAS2::Node::Metadata& lhs = *readCasNode(a);
    const KiCAS2::Node::Metadata& rhs = *readCasNode(b);
    KiCAS2::Node::NodePool& pool = getCasPool();
    KiCAS2::Node::NodeStack& stack = getCasStack();
    KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(opt));

    switch(op){
        case Code::OP_BINOMIAL:       return wrapCasNode(&KiCAS2::Node::scalarBinomial(lhs, rhs, pool));
        case Code::OP_LOGARITHM_BASE: return wrapCasNode(&KiCAS2::Node::scalarLog(lhs, rhs, stack, pool));
        case Code::OP_MODULUS:        return wrapCasNode(&KiCAS2::Node::scalarMod(lhs, rhs, stack, pool));
        case Code::OP_POWER:
            if(isNumericZero(a) && isNumericZero(b)){
                if(zero_pow_opt == ZeroToZeroPowerOption::ZERO)
                    return wrapCasNode(&KiCAS2::Node::Integer::memoiseIntPositive(0, pool).metadata);
                if(zero_pow_opt == ZeroToZeroPowerOption::ONE) return ONE;
                return createFloat(std::numeric_limits<KiCAS2::FloatingPoint>::quiet_NaN());
            }
            return wrapCasNode(&KiCAS2::Node::scalarPow(lhs, rhs, stack, pool));
        case Code::OP_ROOT:           return wrapCasNode(&KiCAS2::Node::scalarPow(lhs, KiCAS2::Node::scalarReciprocal(rhs, stack, pool), stack, pool));
        default: assert(false); return UNKNOWN;
    }
}

static bool evalCasNodeToFloat(const KiCAS2::Node::Metadata& node, KiCAS2::FloatingPoint& out) noexcept {
    using namespace KiCAS2::Node;
    switch(node.type){
        case TypeZero:         out = 0.0; return true;
        case TypeIntNativePos: out = static_cast<KiCAS2::FloatingPoint>(NativeIntegerNode::downcast(node).payload); return true;
        case TypeIntNativeNeg: out = -static_cast<KiCAS2::FloatingPoint>(NativeIntegerNode::downcast(node).payload); return true;
        case TypeIntBig:       out = static_cast<KiCAS2::FloatingPoint>(mpz_get_d(&BigIntegerNode::downcast(node).payload)); return true;
        case TypeRatNativePos: out = static_cast<KiCAS2::FloatingPoint>(NativeRationalNode::downcast(node).payload); return true;
        case TypeRatNativeNeg: out = -static_cast<KiCAS2::FloatingPoint>(NativeRationalNode::downcast(node).payload); return true;
        case TypeRatBig:       out = static_cast<KiCAS2::FloatingPoint>(mpq_get_d(&BigRationalNode::downcast(node).payload)); return true;
        case TypeFloat:        out = FloatNode::downcast(node).payload; return true;
        case TypeLiteralPi:    out = std::numbers::pi_v<KiCAS2::FloatingPoint>; return true;
        case TypeLiteralE:     out = std::numbers::e_v<KiCAS2::FloatingPoint>; return true;

        case TypeCos: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::cos(a);
            return true;
        }
        case TypeArccos: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::acos(a);
            return true;
        }
        case TypeArctan: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::atan(a);
            return true;
        }
        case TypeLn: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::log(a);
            return true;
        }
        case TypeSgn: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = (a > 0.0) ? 1.0 : ((a < 0.0) ? -1.0 : 0.0);
            return true;
        }
        case TypeFactorial: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::tgamma(a + 1.0);
            return true;
        }
        case TypeCeil: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::ceil(a);
            return true;
        }
        case TypeFloor: {
            KiCAS2::FloatingPoint a;
            if(!evalCasNodeToFloat(UnaryNode::getChild(node), a)) return false;
            out = std::floor(a);
            return true;
        }
        case TypeScalarPower: {
            const BinaryNode& b = BinaryNode::downcast(node);
            KiCAS2::FloatingPoint lhs, rhs;
            if(!evalCasNodeToFloat(*b.lhs, lhs) || !evalCasNodeToFloat(*b.rhs, rhs)) return false;
            out = std::pow(lhs, rhs);
            return true;
        }
        case TypeScalarFrac: {
            const BinaryNode& b = BinaryNode::downcast(node);
            KiCAS2::FloatingPoint lhs, rhs;
            if(!evalCasNodeToFloat(*b.lhs, lhs) || !evalCasNodeToFloat(*b.rhs, rhs)) return false;
            out = lhs / rhs;
            return true;
        }
        case TypeMod: {
            const BinaryNode& b = BinaryNode::downcast(node);
            KiCAS2::FloatingPoint lhs, rhs;
            if(!evalCasNodeToFloat(*b.lhs, lhs) || !evalCasNodeToFloat(*b.rhs, rhs)) return false;
            out = std::fmod(lhs, rhs);
            return true;
        }
        case TypeScalarAdd: {
            const NaryNode& n = NaryNode::downcast(node);
            KiCAS2::FloatingPoint sum = 0.0;
            for(const Metadata* kid : n.kids()){
                KiCAS2::FloatingPoint v;
                if(!evalCasNodeToFloat(*kid, v)) return false;
                sum += v;
            }
            out = sum;
            return true;
        }
        case TypeScalarMul: {
            const NaryNode& n = NaryNode::downcast(node);
            KiCAS2::FloatingPoint prod = 1.0;
            for(const Metadata* kid : n.kids()){
                KiCAS2::FloatingPoint v;
                if(!evalCasNodeToFloat(*kid, v)) return false;
                prod *= v;
            }
            out = prod;
            return true;
        }
        default:
            return false;
    }
}

ValueIndex ValueSystem::convertIrrationalToFloat(ValueIndex a) {
    if(getType(a) == VT_Matrix){
        const size_t rows = readMatrix(a).rows;
        const size_t cols = readMatrix(a).cols;
        const size_t n = rows * cols;
        std::vector<ValueIndex> elems(n);
        bool changed = false;
        for(size_t i = 0; i < n; i++){
            const ValueIndex orig = readMatrix(a).elems[i];
            const ValueIndex conv = convertIrrationalToFloat(orig);
            elems[i] = conv;
            if(conv != orig) changed = true;
        }
        return changed ? createMatrix(rows, cols, std::move(elems)) : a;
    }
    if(getType(a) != VT_CasNode) return a;
    const KiCAS2::Node::Metadata& node = *readCasNode(a);
    if(KiCAS2::Node::isNumber(node.type)) return a;
    KiCAS2::FloatingPoint val = 0.0;
    if(!evalCasNodeToFloat(node, val)) return a;
    return createFloat(val);
}

int ValueSystem::compareScalars(const KiCAS2::Node::Metadata& a, const KiCAS2::Node::Metadata& b) {
    const bool a_nan = (a.type == KiCAS2::Node::TypeFloat && std::isnan(KiCAS2::Node::FloatNode::downcast(a).payload));
    const bool b_nan = (b.type == KiCAS2::Node::TypeFloat && std::isnan(KiCAS2::Node::FloatNode::downcast(b).payload));
    if(a_nan || b_nan) return 2;

    if(&a == &b && KiCAS2::Node::isNumber(a.type)) return 0;

    if(KiCAS2::Node::isNumber(a.type) && KiCAS2::Node::isNumber(b.type)){
        KiCAS2::Node::NodeStack& stack = getCasStack();
        KiCAS2::Node::NodeStack::ScopedRationalPolicy policy_guard(stack, toCasRationalPolicy(RationalConversionOption::ARBITRARY_PRECISION));
        const KiCAS2::Node::Metadata& diff = KiCAS2::Node::scalarSub(a, b, stack, getCasPool());
        switch(diff.type){
            case KiCAS2::Node::TypeZero: return 0;
            case KiCAS2::Node::TypeIntNativePos:
            case KiCAS2::Node::TypeRatNativePos: return 1;
            case KiCAS2::Node::TypeIntNativeNeg:
            case KiCAS2::Node::TypeRatNativeNeg: return -1;
            case KiCAS2::Node::TypeIntBig:
                return mpz_sgn(&KiCAS2::Node::BigIntegerNode::downcast(diff).payload);
            case KiCAS2::Node::TypeRatBig:
                return mpq_sgn(&KiCAS2::Node::BigRationalNode::downcast(diff).payload);
            case KiCAS2::Node::TypeFloat: {
                const KiCAS2::FloatingPoint f = KiCAS2::Node::FloatNode::downcast(diff).payload;
                if(std::isnan(f)) return 2;
                return f < 0.0 ? -1 : (f > 0.0 ? 1 : 0);
            }
            default: break;
        }
    }

    KiCAS2::FloatingPoint fa = 0.0, fb = 0.0;
    if(evalCasNodeToFloat(a, fa) && evalCasNodeToFloat(b, fb)){
        if(std::isnan(fa) || std::isnan(fb)) return 2;
        return fa < fb ? -1 : (fa > fb ? 1 : 0);
    }
    return 3;
}

ValueIndex ValueSystem::compareEquality(ValueIndex a, ValueIndex b, bool is_equal) {
    const ValueType ta = getType(a);
    const ValueType tb = getType(b);
    if(ta == VT_String && tb == VT_String){
        const bool eq = (readString(a) == readString(b));
        return (eq == is_equal) ? TRUE : FALSE;
    }
    if(ta == VT_CasNode && tb == VT_CasNode){
        const KiCAS2::Node::Metadata& na = *readCasNode(a);
        const KiCAS2::Node::Metadata& nb = *readCasNode(b);
        const bool a_bool = (na.type == KiCAS2::Node::TypeLiteralTrue || na.type == KiCAS2::Node::TypeLiteralFalse);
        const bool b_bool = (nb.type == KiCAS2::Node::TypeLiteralTrue || nb.type == KiCAS2::Node::TypeLiteralFalse);
        if(a_bool && b_bool){
            const bool eq = (na.type == nb.type);
            return (eq == is_equal) ? TRUE : FALSE;
        }
        const int cmp = compareScalars(na, nb);
        if(cmp == 3) return UNKNOWN;
        const bool eq = (cmp == 0);
        return (eq == is_equal) ? TRUE : FALSE;
    }
    if(ta == VT_Matrix && tb == VT_Matrix){
        const MatrixData& ma = readMatrix(a);
        const MatrixData& mb = readMatrix(b);
        if(ma.rows != mb.rows || ma.cols != mb.cols) return is_equal ? FALSE : TRUE;
        for(size_t i = 0; i < ma.elems.size(); i++){
            const ValueIndex eq = compareEquality(ma.elems[i], mb.elems[i], true);
            if(eq == UNKNOWN) return UNKNOWN;
            if(eq == FALSE) return is_equal ? FALSE : TRUE;
        }
        return is_equal ? TRUE : FALSE;
    }
    if(ta == VT_Matrix && tb == VT_CasNode){
        const MatrixData& ma = readMatrix(a);
        if(ma.rows == 1 && ma.cols == 1) return compareEquality(ma.elems[0], b, is_equal);
        return is_equal ? FALSE : TRUE;
    }
    if(ta == VT_CasNode && tb == VT_Matrix){
        const MatrixData& mb = readMatrix(b);
        if(mb.rows == 1 && mb.cols == 1) return compareEquality(a, mb.elems[0], is_equal);
        return is_equal ? FALSE : TRUE;
    }
    return UNKNOWN;
}

ValueIndex ValueSystem::compareOrder(ValueIndex a, ValueIndex b, bool is_greater, bool allow_equal) {
    if(getType(a) == VT_Dual) a = dualVal(a);
    if(getType(b) == VT_Dual) b = dualVal(b);
    if(getType(a) != VT_CasNode || getType(b) != VT_CasNode) return UNKNOWN;
    const int cmp = compareScalars(*readCasNode(a), *readCasNode(b));
    if(cmp == 3) return UNKNOWN;
    if(cmp == 2) return FALSE;
    const bool ok = is_greater ? (allow_equal ? cmp >= 0 : cmp > 0) : (allow_equal ? cmp <= 0 : cmp < 0);
    return ok ? TRUE : FALSE;
}

ValueIndex ValueSystem::clone(const ValueSystem& other_vs, ValueIndex other_val) {
    switch(other_vs.getType(other_val)){
        case VT_Unknown: return UNKNOWN;
        case VT_CasNode:
            return wrapCasNode(&KiCAS2::Node::importNode(*other_vs.readCasNode(other_val), getCasPool()));
        case VT_String: return createString(other_vs.readString(other_val));
        case VT_Matrix: {
            const MatrixData& src = other_vs.readMatrix(other_val);
            std::vector<ValueIndex> cloned_elems;
            cloned_elems.reserve(src.elems.size());
            for(ValueIndex e : src.elems) cloned_elems.push_back(clone(other_vs, e));
            return createMatrix(src.rows, src.cols, std::move(cloned_elems));
        }
        case VT_AutoDim: return AUTODIM;
        case VT_DefaultDim: return createDefaultDim(clone(other_vs, other_vs.dimDefaultValue(other_val)));
        case VT_DynamicDim: return UNKNOWN;
        default: assert(false); return UNKNOWN;
    }
}

KiCAS2::Node::NodePool& ValueSystem::getCasPool() {
    if(!cas_pool) cas_pool = std::make_shared<KiCAS2::Node::NodePool>();
    return *cas_pool;
}

KiCAS2::Node::NodeStack& ValueSystem::getCasStack() {
    if(!cas_stack) cas_stack = std::make_unique<KiCAS2::Node::NodeStack>();
    return *cas_stack;
}

const KiCAS2::Node::Metadata& ValueSystem::fmpzToCasNode(fmpz val) {
    KiCAS2::Node::NodePool& pool = getCasPool();
    if(fmpz_fits_si(&val)){
        const auto s = fmpz_get_si(&val);
        if(s >= 0) return KiCAS2::Node::Integer::memoiseIntPositive(static_cast<uint64_t>(s), pool).metadata;
        return KiCAS2::Node::Integer::memoiseIntNegative(static_cast<uint64_t>(-(s + 1)) + 1u, pool).metadata;
    }
    mpz_t tmp;
    mpz_init(tmp);
    fmpz_get_mpz(tmp, &val);
    return KiCAS2::Node::Integer::memoiseIntWithOwnership(*tmp, pool);
}

ValueIndex ValueSystem::createMatrix(size_t rows, size_t cols, std::vector<ValueIndex> elems) {
    assert(elems.size() == rows * cols);
    const ValueIndex index = data.size();
    #ifndef NDEBUG
    markValidType(index);
    #endif
    const size_t mat_idx = matrices.size();
    matrices.push_back(MatrixData{rows, cols, std::move(elems)});
    data.push_back(VT_Matrix);
    data.push_back(mat_idx);
    return index;
}

ValueIndex ValueSystem::createIdentityMatrix(size_t rows, size_t cols) {
    const ValueIndex zero = createInt64(0);
    std::vector<ValueIndex> elems(rows * cols, zero);
    const size_t diag = std::min(rows, cols);
    for(size_t i = 0; i < diag; i++) elems[i * cols + i] = ONE;
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::createZeroMatrix(size_t rows, size_t cols) {
    const ValueIndex zero = createInt64(0);
    return createMatrix(rows, cols, std::vector<ValueIndex>(rows * cols, zero));
}

ValueIndex ValueSystem::createBlockMatrix(size_t grid_rows, size_t grid_cols, std::span<const ValueIndex> blocks) {
    assert(blocks.size() == grid_rows * grid_cols);
    std::vector<size_t> row_heights(grid_rows, 1);
    std::vector<size_t> col_widths(grid_cols, 1);
    for(size_t r = 0; r < grid_rows; r++){
        for(size_t c = 0; c < grid_cols; c++){
            const ValueIndex b = blocks[r * grid_cols + c];
            if(getType(b) == VT_Matrix){
                const MatrixData& bm = readMatrix(b);
                row_heights[r] = std::max(row_heights[r], bm.rows);
                col_widths[c] = std::max(col_widths[c], bm.cols);
            }
        }
    }

    size_t total_rows = 0, total_cols = 0;
    for(size_t h : row_heights) total_rows += h;
    for(size_t w : col_widths) total_cols += w;

    const ValueIndex zero = createInt64(0);
    std::vector<ValueIndex> elems(total_rows * total_cols, zero);
    size_t r_off = 0;
    for(size_t r = 0; r < grid_rows; r++){
        size_t c_off = 0;
        for(size_t c = 0; c < grid_cols; c++){
            const ValueIndex b = blocks[r * grid_cols + c];
            if(getType(b) == VT_Matrix){
                const MatrixData& bm = readMatrix(b);
                for(size_t br = 0; br < bm.rows; br++){
                    for(size_t bc = 0; bc < bm.cols; bc++){
                        elems[(r_off + br) * total_cols + (c_off + bc)] = bm.elems[br * bm.cols + bc];
                    }
                }
            }else{
                for(size_t br = 0; br < row_heights[r]; br++){
                    for(size_t bc = 0; bc < col_widths[c]; bc++){
                        elems[(r_off + br) * total_cols + (c_off + bc)] = b;
                    }
                }
            }
            c_off += col_widths[c];
        }
        r_off += row_heights[r];
    }
    return createMatrix(total_rows, total_cols, std::move(elems));
}

const ValueSystem::MatrixData& ValueSystem::readMatrix(ValueIndex index) const noexcept {
    assert(getType(index) == VT_Matrix);
    return matrices[data[index + 1]];
}

ValueIndex ValueSystem::addMatrix(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    const size_t rows = readMatrix(a).rows;
    const size_t cols = readMatrix(a).cols;
    if(readMatrix(b).rows != rows || readMatrix(b).cols != cols) return UNKNOWN;
    const size_t n = rows * cols;
    std::vector<ValueIndex> elems(n);
    for(size_t i = 0; i < n; i++)
        elems[i] = addScalar(readMatrix(a).elems[i], readMatrix(b).elems[i], opt);
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::subMatrix(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    const size_t rows = readMatrix(a).rows;
    const size_t cols = readMatrix(a).cols;
    if(readMatrix(b).rows != rows || readMatrix(b).cols != cols) return UNKNOWN;
    const size_t n = rows * cols;
    std::vector<ValueIndex> elems(n);
    for(size_t i = 0; i < n; i++)
        elems[i] = subScalar(readMatrix(a).elems[i], readMatrix(b).elems[i], opt);
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::negMatrix(ValueIndex a, RationalConversionOption opt) {
    const size_t rows = readMatrix(a).rows;
    const size_t cols = readMatrix(a).cols;
    const size_t n = rows * cols;
    std::vector<ValueIndex> elems(n);
    for(size_t i = 0; i < n; i++)
        elems[i] = negScalar(readMatrix(a).elems[i], opt);
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::mulMatrix(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    const size_t m = readMatrix(a).rows;
    const size_t k = readMatrix(a).cols;
    const size_t n = readMatrix(b).cols;
    if(readMatrix(b).rows != k) return UNKNOWN;
    std::vector<ValueIndex> elems(m * n);
    std::vector<ValueIndex> products(k);
    for(size_t i = 0; i < m; i++){
        for(size_t j = 0; j < n; j++){
            for(size_t p = 0; p < k; p++)
                products[p] = mulScalar(readMatrix(a).elems[i * k + p], readMatrix(b).elems[p * n + j], opt);
            elems[i * n + j] = (k == 1) ? products[0] : addScalars(products, opt);
        }
    }
    return createMatrix(m, n, std::move(elems));
}

ValueIndex ValueSystem::mulScalarMatrix(ValueIndex scalar, ValueIndex mat, RationalConversionOption opt) {
    const size_t rows = readMatrix(mat).rows;
    const size_t cols = readMatrix(mat).cols;
    const size_t n = rows * cols;
    std::vector<ValueIndex> elems(n);
    for(size_t i = 0; i < n; i++)
        elems[i] = mulScalar(scalar, readMatrix(mat).elems[i], opt);
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::divMatrixScalar(ValueIndex mat, ValueIndex scalar, RationalConversionOption opt) {
    const size_t rows = readMatrix(mat).rows;
    const size_t cols = readMatrix(mat).cols;
    const size_t n = rows * cols;
    std::vector<ValueIndex> elems(n);
    for(size_t i = 0; i < n; i++)
        elems[i] = divScalar(readMatrix(mat).elems[i], scalar, opt);
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::transposeMatrix(ValueIndex a) {
    const MatrixData& ma = readMatrix(a);
    const size_t rows = ma.rows;
    const size_t cols = ma.cols;
    std::vector<ValueIndex> elems(rows * cols);
    for(size_t r = 0; r < rows; r++){
        for(size_t c = 0; c < cols; c++)
            elems[c * rows + r] = ma.elems[r * cols + c];
    }
    return createMatrix(cols, rows, std::move(elems));
}

ValueIndex ValueSystem::dotMatrix(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    const size_t na = readMatrix(a).elems.size();
    const size_t nb = readMatrix(b).elems.size();
    if(na != nb || na == 0) return UNKNOWN;
    std::vector<ValueIndex> products(na);
    for(size_t i = 0; i < na; i++)
        products[i] = mulScalar(readMatrix(a).elems[i], readMatrix(b).elems[i], opt);
    return (na == 1) ? products[0] : addScalars(products, opt);
}

ValueIndex ValueSystem::crossMatrix(ValueIndex a, ValueIndex b, RationalConversionOption opt) {
    const size_t ra = readMatrix(a).rows;
    const size_t ca = readMatrix(a).cols;
    const size_t rb = readMatrix(b).rows;
    const size_t cb = readMatrix(b).cols;
    if(ra * ca != 3 || rb * cb != 3) return UNKNOWN;
    const ValueIndex a0 = readMatrix(a).elems[0], a1 = readMatrix(a).elems[1], a2 = readMatrix(a).elems[2];
    const ValueIndex b0 = readMatrix(b).elems[0], b1 = readMatrix(b).elems[1], b2 = readMatrix(b).elems[2];
    const ValueIndex c0 = subScalar(mulScalar(a1, b2, opt), mulScalar(a2, b1, opt), opt);
    const ValueIndex c1 = subScalar(mulScalar(a2, b0, opt), mulScalar(a0, b2, opt), opt);
    const ValueIndex c2 = subScalar(mulScalar(a0, b1, opt), mulScalar(a1, b0, opt), opt);
    return createMatrix(ra, ca, {c0, c1, c2});
}

ValueIndex ValueSystem::invertMatrix(ValueIndex a, RationalConversionOption opt) {
    const size_t n = readMatrix(a).rows;
    if(n == 0 || readMatrix(a).cols != n) return UNKNOWN;

    if(n == 1){
        const ValueIndex e0 = readMatrix(a).elems[0];
        if(isNumericZero(e0)) return UNKNOWN;
        return createMatrix(1, 1, {divScalar(ONE, e0, opt)});
    }
    if(n == 2){
        const ValueIndex m00 = readMatrix(a).elems[0];
        const ValueIndex m01 = readMatrix(a).elems[1];
        const ValueIndex m10 = readMatrix(a).elems[2];
        const ValueIndex m11 = readMatrix(a).elems[3];
        const ValueIndex det = subScalar(mulScalar(m00, m11, opt), mulScalar(m01, m10, opt), opt);
        if(isNumericZero(det)) return UNKNOWN;
        return createMatrix(2, 2, {
            divScalar(m11, det, opt),
            divScalar(negScalar(m01, opt), det, opt),
            divScalar(negScalar(m10, opt), det, opt),
            divScalar(m00, det, opt),
        });
    }

    // For n >= 3 with dual entries, use d(A^-1) = -A^-1 (dA) A^-1
    bool has_dual = false;
    for(size_t i = 0; i < n * n; i++){
        if(getType(readMatrix(a).elems[i]) == VT_Dual){ has_dual = true; break; }
    }
    if(has_dual){
        std::vector<ValueIndex> val_elems(n * n);
        std::vector<ValueIndex> dot_elems(n * n);
        for(size_t i = 0; i < n * n; i++){
            const ValueIndex e = readMatrix(a).elems[i];
            val_elems[i] = dualVal(e);
            dot_elems[i] = dualDot(e);
        }
        const ValueIndex a_val = createMatrix(n, n, std::move(val_elems));
        const ValueIndex a_dot = createMatrix(n, n, std::move(dot_elems));
        const ValueIndex inv_val = invertMatrix(a_val, opt);
        if(inv_val == UNKNOWN) return UNKNOWN;
        const ValueIndex inv_dot = negMatrix(mulMatrix(mulMatrix(inv_val, a_dot, opt), inv_val, opt), opt);
        std::vector<ValueIndex> out_elems(n * n);
        for(size_t i = 0; i < n * n; i++)
            out_elems[i] = createDual(readMatrix(inv_val).elems[i], readMatrix(inv_dot).elems[i]);
        return createMatrix(n, n, std::move(out_elems));
    }

    Eigen::MatrixXd mat(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n));
    for(size_t r = 0; r < n; r++){
        for(size_t c = 0; c < n; c++){
            KiCAS2::FloatingPoint v = 0.0;
            if(!evalCasNodeToFloat(*readCasNode(readMatrix(a).elems[r * n + c]), v)) return UNKNOWN;
            mat(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) = static_cast<double>(v);
        }
    }
    Eigen::FullPivLU<Eigen::MatrixXd> lu(mat);
    if(!lu.isInvertible()) return UNKNOWN;
    const Eigen::MatrixXd inv = lu.inverse();
    std::vector<ValueIndex> elems(n * n);
    for(size_t r = 0; r < n; r++){
        for(size_t c = 0; c < n; c++){
            elems[r * n + c] = createFloat(inv(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)));
        }
    }
    return createMatrix(n, n, std::move(elems));
}

ValueIndex ValueSystem::determinantMatrix(ValueIndex a, RationalConversionOption opt) {
    const size_t n = readMatrix(a).rows;
    if(n == 0 || readMatrix(a).cols != n) return UNKNOWN;
    if(n == 1) return readMatrix(a).elems[0];
    if(n == 2){
        const ValueIndex m00 = readMatrix(a).elems[0], m01 = readMatrix(a).elems[1];
        const ValueIndex m10 = readMatrix(a).elems[2], m11 = readMatrix(a).elems[3];
        return subScalar(mulScalar(m00, m11, opt), mulScalar(m01, m10, opt), opt);
    }
    if(n == 3){
        const ValueIndex e0 = readMatrix(a).elems[0], e1 = readMatrix(a).elems[1], e2 = readMatrix(a).elems[2];
        const ValueIndex e3 = readMatrix(a).elems[3], e4 = readMatrix(a).elems[4], e5 = readMatrix(a).elems[5];
        const ValueIndex e6 = readMatrix(a).elems[6], e7 = readMatrix(a).elems[7], e8 = readMatrix(a).elems[8];
        const ValueIndex c0 = mulScalar(e0, subScalar(mulScalar(e4, e8, opt), mulScalar(e5, e7, opt), opt), opt);
        const ValueIndex c1 = mulScalar(e1, subScalar(mulScalar(e3, e8, opt), mulScalar(e5, e6, opt), opt), opt);
        const ValueIndex c2 = mulScalar(e2, subScalar(mulScalar(e3, e7, opt), mulScalar(e4, e6, opt), opt), opt);
        return addScalar(subScalar(c0, c1, opt), c2, opt);
    }

    bool has_dual = false;
    for(size_t i = 0; i < n * n; i++){
        if(getType(readMatrix(a).elems[i]) == VT_Dual){ has_dual = true; break; }
    }
    Eigen::MatrixXd mat(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n));
    Eigen::MatrixXd dmat(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n));
    for(size_t r = 0; r < n; r++){
        for(size_t c = 0; c < n; c++){
            double v = 0.0;
            const ValueIndex e = readMatrix(a).elems[r * n + c];
            if(!extractDouble(e, v)) return UNKNOWN;
            mat(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) = v;
            if(has_dual){
                double dv = 0.0;
                if(getType(e) == VT_Dual) extractDouble(dualDot(e), dv);
                dmat(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) = dv;
            }
        }
    }
    Eigen::FullPivLU<Eigen::MatrixXd> lu(mat);
    const double det = lu.determinant();
    const ValueIndex det_val = createFloat(det);
    if(!has_dual) return det_val;
    if(!lu.isInvertible()) return createDual(det_val, createFloat(0.0));
    const double ddet = det * (lu.inverse() * dmat).trace();
    return createDual(det_val, createFloat(ddet));
}

static Eigen::MatrixXd eigenMatrixExp(const Eigen::MatrixXd& mat) {
    // Scaling-and-squaring with [6/6] Pade approximant (core Eigen only, no Eigen/unsupported)
    const double norm_inf = mat.cwiseAbs().rowwise().sum().maxCoeff();
    const int s = (norm_inf > 0.5) ? std::max(0, static_cast<int>(std::ceil(std::log2(norm_inf / 0.5)))) : 0;
    const Eigen::MatrixXd A = mat / std::ldexp(1.0, s);
    const Eigen::MatrixXd I = Eigen::MatrixXd::Identity(mat.rows(), mat.cols());
    const Eigen::MatrixXd A2 = A * A;
    const Eigen::MatrixXd A4 = A2 * A2;
    const Eigen::MatrixXd A6 = A4 * A2;

    static constexpr double b0 = 1.0;
    static constexpr double b1 = 0.5;
    static constexpr double b2 = 5.0 / 44.0;
    static constexpr double b3 = 1.0 / 66.0;
    static constexpr double b4 = 1.0 / 792.0;
    static constexpr double b5 = 1.0 / 15840.0;
    static constexpr double b6 = 1.0 / 665280.0;

    const Eigen::MatrixXd U = A * (b1 * I + b3 * A2 + b5 * A4);
    const Eigen::MatrixXd V = b0 * I + b2 * A2 + b4 * A4 + b6 * A6;
    Eigen::MatrixXd R = (V - U).fullPivLu().solve(V + U);
    for(int i = 0; i < s; i++) R = R * R;
    return R;
}

ValueIndex ValueSystem::expMatrix(ValueIndex a) {
    const size_t n = readMatrix(a).rows;
    if(n == 0 || readMatrix(a).cols != n) return UNKNOWN;

    bool has_dual = false;
    for(size_t i = 0; i < n * n; i++){
        if(getType(readMatrix(a).elems[i]) == VT_Dual){ has_dual = true; break; }
    }

    const Eigen::Index ni = static_cast<Eigen::Index>(n);
    Eigen::MatrixXd mat(ni, ni);
    Eigen::MatrixXd dmat(ni, ni);
    for(size_t r = 0; r < n; r++){
        for(size_t c = 0; c < n; c++){
            double v = 0.0;
            const ValueIndex e = readMatrix(a).elems[r * n + c];
            if(!extractDouble(e, v)) return UNKNOWN;
            mat(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) = v;
            if(has_dual){
                double dv = 0.0;
                if(getType(e) == VT_Dual) extractDouble(dualDot(e), dv);
                dmat(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) = dv;
            }
        }
    }

    std::vector<ValueIndex> elems(n * n);
    if(!has_dual){
        const Eigen::MatrixXd R = eigenMatrixExp(mat);
        for(size_t r = 0; r < n; r++){
            for(size_t c = 0; c < n; c++){
                elems[r * n + c] = createFloat(R(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)));
            }
        }
    }else{
        // Block-triangular Frechet derivative: exp([[A, dA], [0, A]]) = [[exp(A), Dexp(A)[dA]], [0, exp(A)]]
        Eigen::MatrixXd block = Eigen::MatrixXd::Zero(2 * ni, 2 * ni);
        block.topLeftCorner(ni, ni) = mat;
        block.topRightCorner(ni, ni) = dmat;
        block.bottomRightCorner(ni, ni) = mat;
        const Eigen::MatrixXd R = eigenMatrixExp(block);
        for(size_t r = 0; r < n; r++){
            for(size_t c = 0; c < n; c++){
                const ValueIndex val = createFloat(R(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)));
                const ValueIndex dot = createFloat(R(static_cast<Eigen::Index>(r), ni + static_cast<Eigen::Index>(c)));
                elems[r * n + c] = createDual(val, dot);
            }
        }
    }
    return createMatrix(n, n, std::move(elems));
}

ValueIndex ValueSystem::scalarPowMatrix(ValueIndex base, ValueIndex mat) {
    double b = 0.0;
    if(!extractDouble(base, b) || b <= 0.0) return UNKNOWN;
    const ValueIndex ln_b = unaryScalarMath(Code::OP_NATURAL_LOG, base, RationalConversionOption::CONVERT_TO_FLOAT);
    return expMatrix(mulScalarMatrix(ln_b, mat, RationalConversionOption::CONVERT_TO_FLOAT));
}

ValueIndex ValueSystem::pseudoInverseMatrix(ValueIndex a) {
    const size_t rows = readMatrix(a).rows;
    const size_t cols = readMatrix(a).cols;
    if(rows == 0 || cols == 0) return UNKNOWN;

    Eigen::MatrixXd mat(static_cast<Eigen::Index>(rows), static_cast<Eigen::Index>(cols));
    for(size_t r = 0; r < rows; r++){
        for(size_t c = 0; c < cols; c++){
            KiCAS2::FloatingPoint v = 0.0;
            if(!evalCasNodeToFloat(*readCasNode(readMatrix(a).elems[r * cols + c]), v)) return UNKNOWN;
            mat(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)) = static_cast<double>(v);
        }
    }
    const Eigen::MatrixXd pinv = mat.completeOrthogonalDecomposition().pseudoInverse();
    std::vector<ValueIndex> elems(cols * rows);
    for(size_t r = 0; r < cols; r++){
        for(size_t c = 0; c < rows; c++){
            elems[r * rows + c] = createFloat(pinv(static_cast<Eigen::Index>(r), static_cast<Eigen::Index>(c)));
        }
    }
    return createMatrix(cols, rows, std::move(elems));
}

ValueIndex ValueSystem::powerMatrix(ValueIndex a, int64_t exp, RationalConversionOption opt) {
    const size_t n = readMatrix(a).rows;
    if(n == 0 || readMatrix(a).cols != n) return UNKNOWN;
    if(exp == 0) return createIdentityMatrix(n, n);
    if(exp == 1) return a;

    ValueIndex base = a;
    uint64_t e = 0;
    if(exp < 0){
        base = invertMatrix(a, opt);
        if(base == UNKNOWN) return UNKNOWN;
        if(exp == -1) return base;
        e = static_cast<uint64_t>(-(exp + 1)) + 1u;
    }else{
        e = static_cast<uint64_t>(exp);
    }

    ValueIndex result = createIdentityMatrix(n, n);
    while(e > 0){
        if(e & 1u) result = mulMatrix(result, base, opt);
        e >>= 1u;
        if(e > 0) base = mulMatrix(base, base, opt);
    }
    return result;
}

bool ValueSystem::extractDouble(ValueIndex a, double& out) const noexcept {
    if(getType(a) == VT_Dual) a = dualVal(a);
    if(getType(a) != VT_CasNode) return false;
    KiCAS2::FloatingPoint f = 0.0;
    if(!evalCasNodeToFloat(*readCasNode(a), f)) return false;
    out = static_cast<double>(f);
    return true;
}

ValueIndex ValueSystem::compareApprox(ValueIndex a, ValueIndex b, bool is_approx, double tol) {
    if(getType(a) == VT_Dual) a = dualVal(a);
    if(getType(b) == VT_Dual) b = dualVal(b);
    const ValueType ta = getType(a);
    const ValueType tb = getType(b);
    if(ta == VT_CasNode && tb == VT_CasNode){
        KiCAS2::FloatingPoint fa = 0.0, fb = 0.0;
        if(!evalCasNodeToFloat(*readCasNode(a), fa) || !evalCasNodeToFloat(*readCasNode(b), fb))
            return UNKNOWN;
        const bool eq = std::abs(static_cast<double>(fa) - static_cast<double>(fb)) <= tol;
        return (eq == is_approx) ? TRUE : FALSE;
    }
    if(ta == VT_Matrix && tb == VT_Matrix){
        const MatrixData& ma = readMatrix(a);
        const MatrixData& mb = readMatrix(b);
        if(ma.rows != mb.rows || ma.cols != mb.cols) return is_approx ? FALSE : TRUE;
        for(size_t i = 0; i < ma.elems.size(); i++){
            const ValueIndex eq = compareApprox(ma.elems[i], mb.elems[i], true, tol);
            if(eq == UNKNOWN) return UNKNOWN;
            if(eq == FALSE) return is_approx ? FALSE : TRUE;
        }
        return is_approx ? TRUE : FALSE;
    }
    return UNKNOWN;
}

bool ValueSystem::resolveSliceIndices(size_t dim, const SliceSpec& spec, std::vector<size_t>& out) {
    out.clear();
    if(spec.step == 0 || dim == 0) return false;
    const int64_t n = static_cast<int64_t>(dim);

    int64_t start = spec.has_start ? spec.start : (spec.step > 0 ? 0 : n - 1);
    int64_t stop = spec.has_stop ? spec.stop : (spec.step > 0 ? n - 1 : 0);
    if(start < 0) start += n;
    if(stop < 0) stop += n;
    if(start < 0 || start >= n || stop < 0 || stop >= n) return false;

    for(int64_t i = start; spec.step > 0 ? (i <= stop) : (i >= stop); i += spec.step)
        out.push_back(static_cast<size_t>(i));
    return true;
}

ValueIndex ValueSystem::sliceMatrix(
        ValueIndex mat, std::span<const size_t> row_indices,
        std::span<const size_t> col_indices, bool scalar_result) {
    const ValueType vt = getType(mat);
    if(vt == VT_CasNode){
        if(row_indices.empty() || col_indices.empty()) return UNKNOWN;
        for(size_t r : row_indices) if(r != 0) return UNKNOWN;
        for(size_t c : col_indices) if(c != 0) return UNKNOWN;
        if(scalar_result) return mat;
        return createMatrix(row_indices.size(), col_indices.size(),
                            std::vector<ValueIndex>(row_indices.size() * col_indices.size(), mat));
    }
    if(vt != VT_Matrix) return UNKNOWN;

    const MatrixData& m = readMatrix(mat);
    if(scalar_result){
        if(row_indices.size() != 1 || col_indices.size() != 1) return UNKNOWN;
        if(row_indices[0] >= m.rows || col_indices[0] >= m.cols) return UNKNOWN;
        return m.elems[row_indices[0] * m.cols + col_indices[0]];
    }

    const size_t out_r = row_indices.size();
    const size_t out_c = col_indices.size();
    std::vector<ValueIndex> elems(out_r * out_c);
    for(size_t r = 0; r < out_r; r++){
        if(row_indices[r] >= m.rows) return UNKNOWN;
        for(size_t c = 0; c < out_c; c++){
            if(col_indices[c] >= m.cols) return UNKNOWN;
            elems[r * out_c + c] = m.elems[row_indices[r] * m.cols + col_indices[c]];
        }
    }
    return createMatrix(out_r, out_c, std::move(elems));
}

ValueIndex ValueSystem::assignMatrixSlice(
        ValueIndex mat, std::span<const size_t> row_indices,
        std::span<const size_t> col_indices, ValueIndex rhs) {
    const ValueType vt = getType(mat);
    const ValueType rt = getType(rhs);

    if(vt == VT_CasNode){
        if(row_indices.size() != 1 || col_indices.size() != 1 || row_indices[0] != 0 || col_indices[0] != 0)
            return UNKNOWN;
        if(rt == VT_Matrix){
            const MatrixData& rm = readMatrix(rhs);
            if(rm.rows == 1 && rm.cols == 1) return rm.elems[0];
            return UNKNOWN;
        }
        return rhs;
    }
    if(vt != VT_Matrix) return UNKNOWN;

    const size_t rows = readMatrix(mat).rows;
    const size_t cols = readMatrix(mat).cols;
    std::vector<ValueIndex> elems = readMatrix(mat).elems;

    const size_t sr = row_indices.size();
    const size_t sc = col_indices.size();

    if(rt == VT_Matrix){
        const MatrixData& rm = readMatrix(rhs);
        if(rm.rows != sr || rm.cols != sc) return UNKNOWN;
        for(size_t r = 0; r < sr; r++){
            if(row_indices[r] >= rows) return UNKNOWN;
            for(size_t c = 0; c < sc; c++){
                if(col_indices[c] >= cols) return UNKNOWN;
                elems[row_indices[r] * cols + col_indices[c]] = rm.elems[r * sc + c];
            }
        }
    }else if(rt == VT_CasNode){
        if(sr != 1 || sc != 1) return UNKNOWN;
        if(row_indices[0] >= rows || col_indices[0] >= cols) return UNKNOWN;
        elems[row_indices[0] * cols + col_indices[0]] = rhs;
    }else{
        return UNKNOWN;
    }

    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::normMatrix(ValueIndex a, Code::Op norm_op, ValueIndex p_val, RationalConversionOption opt) {
    const ValueType vt = getType(a);
    if(vt == VT_CasNode) return unaryScalarMath(Code::OP_ABS, a, opt);
    if(vt != VT_Matrix) return UNKNOWN;

    const size_t n = readMatrix(a).elems.size();
    if(n == 0) return createInt64(0);

    if(norm_op == Code::OP_NORM){
        std::vector<ValueIndex> sq(n);
        for(size_t i = 0; i < n; i++){
            const ValueIndex e = readMatrix(a).elems[i];
            sq[i] = mulScalar(e, e, opt);
        }
        const ValueIndex sum_sq = (n == 1) ? sq[0] : addScalars(sq, opt);
        return unaryScalarMath(Code::OP_SQRT, sum_sq, opt);
    }

    if(norm_op == Code::OP_NORM_1){
        std::vector<ValueIndex> abs_vals(n);
        for(size_t i = 0; i < n; i++)
            abs_vals[i] = unaryScalarMath(Code::OP_ABS, readMatrix(a).elems[i], opt);
        return (n == 1) ? abs_vals[0] : addScalars(abs_vals, opt);
    }

    if(norm_op == Code::OP_NORM_INFTY){
        ValueIndex best = unaryScalarMath(Code::OP_ABS, readMatrix(a).elems[0], opt);
        for(size_t i = 1; i < n; i++){
            const ValueIndex cur = unaryScalarMath(Code::OP_ABS, readMatrix(a).elems[i], opt);
            if(compareOrder(cur, best, true, false) == TRUE) best = cur;
        }
        return best;
    }

    if(norm_op == Code::OP_NORM_p && p_val != UNKNOWN){
        std::vector<ValueIndex> pows(n);
        for(size_t i = 0; i < n; i++){
            const ValueIndex abs_e = unaryScalarMath(Code::OP_ABS, readMatrix(a).elems[i], opt);
            pows[i] = binaryScalarMath(Code::OP_POWER, abs_e, p_val, opt);
        }
        const ValueIndex sum = (n == 1) ? pows[0] : addScalars(pows, opt);
        const ValueIndex inv_p = divScalar(ONE, p_val, opt);
        return binaryScalarMath(Code::OP_POWER, sum, inv_p, opt);
    }

    return UNKNOWN;
}

ValueIndex ValueSystem::createDual(ValueIndex val, ValueIndex dot) {
    if(isNumericZero(dot)) return val;
    const ValueIndex index = data.size();
    #ifndef NDEBUG
    markValidType(index);
    #endif
    const size_t dual_idx = duals.size();
    duals.push_back(DualData{val, dot});
    data.push_back(VT_Dual);
    data.push_back(dual_idx);
    return index;
}

const ValueSystem::DualData& ValueSystem::readDual(ValueIndex index) const noexcept {
    assert(getType(index) == VT_Dual);
    return duals[data[index + 1]];
}

ValueIndex ValueSystem::dualVal(ValueIndex index) const noexcept {
    return (getType(index) == VT_Dual) ? readDual(index).val : index;
}

ValueIndex ValueSystem::dualDot(ValueIndex index) {
    return (getType(index) == VT_Dual) ? readDual(index).dot : createInt64(0);
}

ValueIndex ValueSystem::extractTangent(ValueIndex index) {
    const ValueType vt = getType(index);
    if(vt == VT_Dual) return readDual(index).dot;
    if(vt == VT_CasNode) return createInt64(0);
    if(vt == VT_Matrix){
        const size_t rows = readMatrix(index).rows;
        const size_t cols = readMatrix(index).cols;
        const size_t n = rows * cols;
        std::vector<ValueIndex> elems(n);
        for(size_t i = 0; i < n; i++) elems[i] = dualDot(readMatrix(index).elems[i]);
        return createMatrix(rows, cols, std::move(elems));
    }
    return UNKNOWN;
}

ValueIndex ValueSystem::createAutoIdentity(ValueIndex scale) {
    const ValueIndex index = data.size();
    #ifndef NDEBUG
    markValidType(index);
    #endif
    data.push_back(VT_AutoIdentity);
    data.push_back(scale);
    return index;
}

ValueIndex ValueSystem::readAutoIdentityScale(ValueIndex index) const noexcept {
    assert(getType(index) == VT_AutoIdentity);
    return data[index + 1];
}

ValueIndex ValueSystem::addAutoIdentity(ValueIndex mat, ValueIndex scale, RationalConversionOption opt) {
    const ValueType vt = getType(mat);
    if(vt == VT_CasNode || vt == VT_Dual) return addScalar(mat, scale, opt);
    if(vt != VT_Matrix) return UNKNOWN;
    const size_t rows = readMatrix(mat).rows;
    const size_t cols = readMatrix(mat).cols;
    std::vector<ValueIndex> elems = readMatrix(mat).elems;
    const size_t diag = std::min(rows, cols);
    for(size_t i = 0; i < diag; i++)
        elems[i * cols + i] = addScalar(elems[i * cols + i], scale, opt);
    return createMatrix(rows, cols, std::move(elems));
}

ValueIndex ValueSystem::deriveSymbolic(ValueIndex expr, ValueIndex wrt) {
    if(getType(wrt) != VT_CasNode) return UNKNOWN;
    const KiCAS2::Node::Metadata& wrt_node = *readCasNode(wrt);
    if(getType(expr) == VT_CasNode){
        return wrapCasNode(&KiCAS2::Node::scalarDerive(*readCasNode(expr), wrt_node, getCasStack(), getCasPool()));
    }
    if(getType(expr) == VT_Matrix){
        const size_t rows = readMatrix(expr).rows;
        const size_t cols = readMatrix(expr).cols;
        const size_t n = rows * cols;
        std::vector<ValueIndex> elems(n);
        for(size_t i = 0; i < n; i++){
            const ValueIndex e = readMatrix(expr).elems[i];
            if(getType(e) != VT_CasNode) return UNKNOWN;
            elems[i] = wrapCasNode(&KiCAS2::Node::scalarDerive(*readCasNode(e), wrt_node, getCasStack(), getCasPool()));
        }
        return createMatrix(rows, cols, std::move(elems));
    }
    return UNKNOWN;
}

}  // namespace Forscape
