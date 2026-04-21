#include "forscape_valuesystem.h"

#include "forscape_common.h"
#include "ki_cas_native_float.h"
#include "ki_cas_native_integer.h"
#include "ki_cas_native_rational.h"

namespace Forscape {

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
    const bool must_free = !fmpz_fits_si(&big_int);
    if(must_free) big_ints.push_back(big_int);

    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_Int);
    data.push_back(big_int);

    return index;
}

ValueIndex ValueSystem::createIntegerScientific(std::string_view str) {
    fmpz big_int = KiCAS2::fmpz_from_scientific_str(str);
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
    fmpq big_rat = KiCAS2::fmpq_from_decimal_str(str);

    const ValueIndex index = data.size();
    DEBUG_ONLY( valid_types.insert(index); )
    data.push_back(VT_Rational);
    data.push_back(big_rats.size());
    big_rats.push_back(big_rat);

    return index;
}

ValueIndex ValueSystem::createRationalFromScientificDecimal(std::string_view str) {
    fmpq big_rat = KiCAS2::fmpq_from_scientific_str(str);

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

KiCAS2::NodeIndex ValueSystem::readCasIndex(ValueIndex index) const noexcept {
    assert(getType(index) == VT_KiCAS_Number);
    return data[index+1];
}

void ValueSystem::writeString(ValueIndex index, std::string& out) const {
    switch (getType(index)) {
        case VT_Float: KiCAS2::write_float(out, readFloat(index)); break;
        case VT_Int: writeInt(index, out); break;
        case VT_NegWordRat: out += '-'; writeWordRat(index, out); break;
        case VT_PosWordRat: writeWordRat(index, out); break;
        case VT_Rational: writeRational(index, out); break;
        case VT_String: out += '"'; out += readString(index); out += '"'; break;
        case VT_KiCAS_Number: KiCAS2::writeString(cas_context, out, readCasIndex(index)); break;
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

void ValueSystem::writeRational(ValueIndex index, std::string& out) const {
    assert(getType(index) == VT_Rational);

    fmpq rat = readRational(index);
    KiCAS2::write_big_rational(out, &rat);
    out += "\n ≈ ";
    const auto fval = fmpq_get_d(&rat);
    KiCAS2::write_float(out, fval);
}

void ValueSystem::writeWordRat(ValueIndex index, std::string& out) const {
    assert(getType(index) == VT_PosWordRat || getType(index) == VT_NegWordRat);

    KiCAS2::NativeRational rat = readNatRat(index);
    KiCAS2::write_native_rational(out, rat);
    out += "\n ≈ ";
    KiCAS2::write_float(out, static_cast<KiCAS2::FloatingPoint>(rat));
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

KiCAS2::Context* ValueSystem::getCasContext() {
    if(cas_context == nullptr) cas_context = KiCAS2::createContext();

    return cas_context;
}

}  // namespace Forscape
