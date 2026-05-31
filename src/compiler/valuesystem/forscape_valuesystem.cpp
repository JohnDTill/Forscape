#include "forscape_valuesystem.h"

#include "forscape_common.h"
#include "forscape_serial.h"
#include "ki_cas_native_float.h"
#include "ki_cas_native_integer.h"
#include "ki_cas_native_rational.h"

namespace Forscape {

typedef uint8_t ValueTypePair;
static constexpr ValueTypePair VT_PAIR(ValueType a, ValueType b) noexcept {
    return a | (b << 4u);
}

ValueSystem::~ValueSystem() noexcept {
    for(fmpz to_free : big_ints) fmpz_clear(&to_free);
    for(fmpq to_free : big_rats) fmpq_clear(&to_free);

    if(cas_context) KiCAS2::freeContext(cas_context);
}

ValueType ValueSystem::getType(ValueIndex index) const noexcept {
    assert(isValidType(index));
    return static_cast<ValueType>(data[index]);
}

ValueIndex ValueSystem::createInteger(std::string_view str) {
    fmpz big_int;
    KiCAS2::fmpz_init_set_strview(&big_int, str);
    return createInteger(big_int);
}

ValueIndex ValueSystem::createIntegerScientific(std::string_view str) {
    return createInteger(KiCAS2::fmpz_from_scientific_str(str));
}

ValueIndex ValueSystem::createInteger(fmpz big_int) {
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

ValueIndex ValueSystem::createRationalFromDecimal(std::string_view str) {
    return createRational(KiCAS2::fmpq_from_decimal_str(str));
}

ValueIndex ValueSystem::createRationalFromScientificDecimal(std::string_view str) {
    return createRational(KiCAS2::fmpq_from_scientific_str(str));
}

ValueIndex ValueSystem::createRational(fmpq big_rat) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_Rational);
    data.push_back(big_rats.size());
    big_rats.push_back(big_rat);

    return index;
}

fmpq ValueSystem::readRational(ValueIndex index) const noexcept {
    assert(getType(index) == VT_Rational);
    const size_t val_index = data[index+1];
    assert(val_index < big_rats.size());
    return big_rats[val_index];
}

ValueIndex ValueSystem::createFloatFromDecimal(std::string_view str) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )

    KiCAS2::NativeRational rat;
    if(KiCAS2::ckd_strdecimal2rat(&rat, str) == false){
        data.push_back(VT_PosWordRat);
        data.push_back(natrat.size());
        natrat.push_back(rat);
    }else{
        data.push_back(fp.size());
        fp.push_back(KiCAS2::strdecimal2floatingpoint(str));
    }

    return index;
}

ValueIndex ValueSystem::createFloatFromScientificDecimal(std::string_view str) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )

    KiCAS2::NativeRational rat;
    if(KiCAS2::ckd_strscientific2rat(&rat, str) == false){
        data.push_back(VT_PosWordRat);
        data.push_back(natrat.size());
        natrat.push_back(rat);
    }else{
        data.push_back(fp.size());
        fp.push_back(KiCAS2::strdecimal2floatingpoint(str));
    }

    return index;
}

ValueIndex ValueSystem::createFloat(KiCAS2::FloatingPoint val) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_Float);
    data.push_back(fp.size());
    fp.push_back(val);

    return index;
}

template<bool is_positive>
ValueIndex ValueSystem::createExactFloat(KiCAS2::NativeRational rat) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(is_positive ? VT_PosWordRat : VT_NegWordRat);
    data.push_back(natrat.size());
    natrat.push_back(rat);

    return index;
}

KiCAS2::NativeRational ValueSystem::readNatRat(ValueIndex index) const noexcept {
    assert(getType(index) == VT_PosWordRat || getType(index) == VT_NegWordRat);
    const size_t val_index = data[index+1];
    assert(val_index < natrat.size());
    return natrat[val_index];
}

KiCAS2::FloatingPoint ValueSystem::readFloat(ValueIndex index) const noexcept {
    assert(getType(index) == VT_Float);
    const size_t val_index = data[index+1];
    assert(val_index < fp.size());
    return fp[val_index];
}

ValueIndex ValueSystem::createString(std::string_view str) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_String);
    data.push_back(str_buffer.size());
    data.push_back(str.size());

    str_buffer += str;

    return index;
}

ValueIndex ValueSystem::createString(const std::string& str) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_String);
    data.push_back(str_buffer.size());
    data.push_back(str.size());

    str_buffer += str;

    return index;
}

std::string_view ValueSystem::readString(ValueIndex index) const noexcept {
    assert(getType(index) == VT_String);
    return std::string_view(str_buffer.data() + data[index+1], data[index+2]);
}

template<Code::Op op>
ValueIndex ValueSystem::createIrrationalNumber() {
    // TODO: this could all be handled before compile time

    KiCAS2::Context* ctx = getCasContext();

    KiCAS2::NodeIndex cas_index;
    switch (op) {
        case Code::OP_EULERS_NUMBER: cas_index = KiCAS2::getEulersNumberE(ctx); break;
        case Code::OP_PI: cas_index = KiCAS2::getPi(ctx); break;
        default: assert(false);
    }

    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_KiCAS_Number);
    data.push_back(cas_index);

    return index;
}
template ValueIndex ValueSystem::createIrrationalNumber<Code::OP_EULERS_NUMBER>();
template ValueIndex ValueSystem::createIrrationalNumber<Code::OP_PI>();

ValueIndex ValueSystem::createSymbol(const std::string_view id) {
    KiCAS2::Context* ctx = getCasContext();

    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_KiCAS_Expr);
    data.push_back( KiCAS2::createSymbol(ctx, id) );

    return index;
}

ValueIndex ValueSystem::wrapCasExpr(KiCAS2::NodeIndex cas_index) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_KiCAS_Expr);
    data.push_back(cas_index);

    return index;
}

KiCAS2::NodeIndex ValueSystem::readCasIndex(ValueIndex index) const noexcept {
    assert(getType(index) == VT_KiCAS_Number || getType(index) == VT_KiCAS_Expr);
    return data[index+1];
}

ValueIndex ValueSystem::createDefaultDim(ValueIndex default_value) {
    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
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
        case VT_DefaultDim: out += "Default<"; writeValue(dimDefaultValue(index), out); out += '>'; break;
        case VT_False: out += "false"; break;
        case VT_Float: KiCAS2::write_float(out, readFloat(index)); break;
        case VT_Int: writeInt(index, out); break;
        case VT_KiCAS_Expr: KiCAS2::writeString(cas_context, out, readCasIndex(index)); break;  // TODO: probably sanitise
        case VT_KiCAS_Number: KiCAS2::writeString(cas_context, out, readCasIndex(index)); break;
        case VT_NegWordRat: writeWordRat<true>(index, out, context); break;
        case VT_PosWordRat: writeWordRat(index, out, context); break;
        case VT_Rational: writeRational(index, out, context); break;
        case VT_String:
            if(context == ContextPrint){
                removeEscapes(readString(index), out);
            }else{
                out += '"'; out += readString(index); out += '"';
            }
            break;
        case VT_True: out += "true"; break;
        default: assert(false);
    }
}

void ValueSystem::writeInt(ValueIndex index, std::string& out) const {
    assert(getType(index) == VT_Int);

    const size_t start = out.size();
    fmpz val = readInteger(index);
    if(val == 0){
        out += '0';
        return;
    }

    KiCAS2::write_big_int(out, readInteger(index));
    const size_t last = out.size()-1;
    size_t num_zeros = 0;
    while(out[last - num_zeros] == '0') num_zeros++;

    if(num_zeros > 7){
        out.resize(out.size() - num_zeros);
        writeCommas(start, out);
        out += 'e';
        KiCAS2::write_native_int(out, num_zeros);
    }else{
        writeCommas(start, out);
    }
}

void ValueSystem::writeRational(ValueIndex index, std::string& out, ValStringContext context) const {
    assert(getType(index) == VT_Rational);

    fmpq rat = readRational(index);
    if(fmpz_is_one(fmpq_denref(&rat))){
        KiCAS2::write_big_int(out, fmpq_numref(&rat));
        return;
    }else if(fmpz_fits_si(fmpq_numref(&rat)) && fmpz_fits_si(fmpq_denref(&rat))){
        // Only worry with exact representation if it fits words

        bool is_negative = false;
        fmpz num = *fmpq_numref(&rat);
        fmpz den = *fmpq_denref(&rat);

        if(num > std::numeric_limits<fmpz>::min() && den > std::numeric_limits<fmpz>::min()){
            if(num < 0){
                is_negative = true;
                num *= -1;
            }
            if(den < 0){
                is_negative = !is_negative;
                den *= -1;
            }

            KiCAS2::NativeRational natrat(num, den);
            if(is_negative) writeWordRat<true>(natrat, out);
            else writeWordRat(natrat, out);
            return;
        }
    }

    KiCAS2::write_big_rational(out, &rat);

    if(context != ContextTooltip) return;
    out += "\n ≈ ";
    const auto fval = fmpq_get_d(&rat);
    KiCAS2::write_float(out, fval);
}

template<bool is_negative>
void ValueSystem::writeWordRat(ValueIndex index, std::string& out, ValStringContext context) const {
    if(is_negative) assert(getType(index) == VT_NegWordRat);
    else assert(getType(index) == VT_PosWordRat);

    KiCAS2::NativeRational rat = readNatRat(index);
    writeWordRat<is_negative>(rat, out, context);
}

template<bool is_negative>
void ValueSystem::writeWordRat(KiCAS2::NativeRational rat, std::string& out, ValStringContext context) const {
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
        case VT_False: return true;
        case VT_Float: return readFloat(a) == readFloat(b);
        case VT_Int: {
            const fmpz val_a = readInteger(a);
            const fmpz val_b = readInteger(b);
            return fmpz_equal(&val_a, &val_b);
        }
        case VT_KiCAS_Expr: return readCasIndex(a) == readCasIndex(b);
        case VT_KiCAS_Number: return readCasIndex(a) == readCasIndex(b);
        case VT_NegWordRat: return readNatRat(a) == readNatRat(b);
        case VT_PosWordRat: return readNatRat(a) == readNatRat(b);
        case VT_Rational: {
            const fmpq val_a = readRational(a);
            const fmpq val_b = readRational(b);
            return fmpq_equal(&val_a, &val_b);
        }
        case VT_String: return readString(a) == readString(b);
        case VT_True: return true;
        case VT_Unknown: return true;
    }
}

size_t ValueSystem::hash(ValueIndex a) const noexcept {
    switch(getType(a)){
        case VT_AutoDim: return std::hash<size_t>{}(VT_AutoDim);
        case VT_DefaultDim: return std::hash<size_t>{}(VT_DefaultDim) ^ hash(dimDefaultValue(a));
        case VT_DynamicDim: return std::hash<size_t>{}(VT_DynamicDim);
        case VT_False: return std::hash<size_t>{}(VT_False);
        case VT_Float: return std::hash<KiCAS2::FloatingPoint>{}(readFloat(a));
        case VT_Int: return std::hash<size_t>{}(readInteger(a));
        case VT_KiCAS_Expr: return readCasIndex(a);
        case VT_KiCAS_Number: return readCasIndex(a);
        case VT_NegWordRat: {
            const KiCAS2::NativeRational natrat = readNatRat(a);
            return std::hash<size_t>{}(natrat.num) ^ (std::hash<size_t>{}(natrat.den << 8u));
        }
        case VT_PosWordRat: {
            const KiCAS2::NativeRational natrat = readNatRat(a);
            return std::hash<size_t>{}(natrat.num) ^ (std::hash<size_t>{}(natrat.den << 8u));
        }
        case VT_Rational: {
            const fmpq val_a = readRational(a);
            return std::hash<size_t>{}(*fmpq_numref(&val_a)) ^ std::hash<size_t>{}(*fmpq_denref(&val_a));
        }
        case VT_String: return std::hash<std::string_view>{}(readString(a));
        case VT_True: return std::hash<size_t>{}(VT_True);
        case VT_Unknown: return std::hash<size_t>{}(VT_Unknown);
    }
}

ValueIndex ValueSystem::unifyDims(ValueIndex a, ValueIndex b) const noexcept {
    ValueType a_type = getType(a);
    ValueType b_type = getType(b);
    if(a_type == VT_AutoDim) return b;
    if(b_type == VT_AutoDim) return a;
    if(a_type == VT_DefaultDim) return b;
    if(b_type == VT_DefaultDim) return a;
    if(a_type == VT_KiCAS_Expr) return b;

    return a;
}

ValueIndex ValueSystem::add(ValueIndex a, ValueIndex b) {
    ValueType a_type = getType(a);
    ValueType b_type = getType(b);

    if(a_type == VT_Unknown || b_type == VT_Unknown) return UNKNOWN;
    if(a_type == VT_AutoDim || b_type == VT_AutoDim) return AUTODIM;
    if(a_type == VT_DefaultDim && b_type == VT_DefaultDim)
        return createDefaultDim(add(dimDefaultValue(a), dimDefaultValue(b)));
    if(a_type == VT_DefaultDim) return createDefaultDim(add(dimDefaultValue(a), b));
    if(b_type == VT_DefaultDim) return createDefaultDim(add(a, dimDefaultValue(b)));

    switch (VT_PAIR(a_type, b_type)) {
        case VT_PAIR(VT_Int, VT_Int):{
            fmpz l = readInteger(a);
            fmpz r = readInteger(b);
            fmpz result = 0;
            fmpz_add(&result, &l, &r);
            return createInteger(result);
        }

        case VT_PAIR(VT_KiCAS_Expr, VT_KiCAS_Expr):
            return wrapCasExpr(KiCAS2::ADD(cas_context, readCasIndex(a), readCasIndex(b)));

        case VT_PAIR(VT_Int, VT_KiCAS_Expr):{
            fmpz val = readInteger(a);
            assert(fmpz_fits_si(&val));  // TODO: reckoning with big num handling
            assert(fmpz_sgn(&val) >= 0);
            KiCAS2::NodeIndex cas_val = KiCAS2::memoiseInt(cas_context, val);
            return wrapCasExpr(KiCAS2::ADD(cas_context, cas_val, readCasIndex(b)));
        }

        case VT_PAIR(VT_KiCAS_Expr, VT_Int):{
            fmpz val = readInteger(b);
            assert(fmpz_fits_si(&val));  // TODO: reckoning with big num handling
            assert(fmpz_sgn(&val) >= 0);
            KiCAS2::NodeIndex cas_val = KiCAS2::memoiseInt(cas_context, val);
            return wrapCasExpr(KiCAS2::ADD(cas_context, readCasIndex(a), cas_val));
        }

        default: assert(false);
    }
}

ValueIndex ValueSystem::sub(ValueIndex a, ValueIndex b) {
    ValueType a_type = getType(a);
    ValueType b_type = getType(b);

    if(a_type == VT_Unknown || b_type == VT_Unknown) return UNKNOWN;
    if(a_type == VT_AutoDim || b_type == VT_AutoDim) return AUTODIM;
    if(a_type == VT_DefaultDim) return createDefaultDim(sub(dimDefaultValue(a), b));
    if(b_type == VT_DefaultDim) return createDefaultDim(sub(a, dimDefaultValue(b)));

    switch (VT_PAIR(a_type, b_type)) {
        case VT_PAIR(VT_Int, VT_Int):{
            fmpz l = readInteger(a);
            fmpz r = readInteger(b);
            fmpz result = 0;
            fmpz_sub(&result, &l, &r);
            return createInteger(result);
        }

        case VT_PAIR(VT_KiCAS_Expr, VT_KiCAS_Expr):
            return wrapCasExpr(KiCAS2::SUB(cas_context, readCasIndex(a), readCasIndex(b)));

        case VT_PAIR(VT_Int, VT_KiCAS_Expr):{
            fmpz val = readInteger(a);
            assert(fmpz_fits_si(&val));  // TODO: reckoning with big num handling
            assert(fmpz_sgn(&val) >= 0);
            KiCAS2::NodeIndex cas_val = KiCAS2::memoiseInt(cas_context, val);
            return wrapCasExpr(KiCAS2::SUB(cas_context, cas_val, readCasIndex(b)));
        }

        case VT_PAIR(VT_KiCAS_Expr, VT_Int):{
            fmpz val = readInteger(b);
            assert(fmpz_fits_si(&val));  // TODO: reckoning with big num handling
            assert(fmpz_sgn(&val) >= 0);
            KiCAS2::NodeIndex cas_val = KiCAS2::memoiseInt(cas_context, val);
            return wrapCasExpr(KiCAS2::SUB(cas_context, readCasIndex(a), cas_val));
        }

        default: assert(false);
    }
}

ValueIndex ValueSystem::clone(const ValueSystem& other_vs, ValueIndex other_val) {
    switch(other_vs.getType(other_val)){
        case VT_Unknown: return UNKNOWN;
        case VT_Int:{
            fmpz other_int = other_vs.readInteger(other_val);
            fmpz this_int;
            fmpz_init_set(&this_int, &other_int);  // Copy any big-num alloc
            return createInteger(this_int);

            // EVENTUALLY: if the smart pointers guarantee the lifetime, you can create the node
            // without tracking for garbage collection here, no big-num copy.
        }
        case VT_PosWordRat: return createExactFloat<true>(other_vs.readNatRat(other_val));
        case VT_NegWordRat: return createExactFloat<false>(other_vs.readNatRat(other_val));
        case VT_Rational:{
            fmpq other_rat = other_vs.readRational(other_val);
            fmpq this_rat;
            fmpq_init(&this_rat);
            fmpq_set(&this_rat, &other_rat);  // Copy any big-num alloc
            return createRational(this_rat);

            // EVENTUALLY: if the smart pointers guarantee the lifetime, you can create the node
            // without tracking for garbage collection here, no big-num copy.
        }
        case VT_String: return createString(other_vs.readString(other_val));
        default: assert(false);
    }
}

KiCAS2::Context* ValueSystem::getCasContext() {
    if(cas_context == nullptr) cas_context = KiCAS2::createContext();

    return cas_context;
}

}  // namespace Forscape
