#include <catch2/catch_test_macros.hpp>

#include "forscape_valuesystem.h"

using namespace Forscape;

TEST_CASE("ValueSystem integers and arithmetic") {
    ValueSystem vs;
    ValueIndex a = vs.createInteger("2");
    ValueIndex b = vs.createInteger("40");
    ValueIndex sum = vs.addScalar(a, b);

    std::string out;
    vs.writeValue(sum, out);
    REQUIRE(out == "42");

    ValueIndex diff = vs.subScalar(b, a);
    out.clear();
    vs.writeValue(diff, out);
    REQUIRE(out == "38");
}

TEST_CASE("ValueSystem KiCAS irrationals and symbols") {
    ValueSystem vs;
    ValueIndex pi = vs.createIrrationalNumber<Code::OP_PI>();
    ValueIndex e = vs.createIrrationalNumber<Code::OP_EULERS_NUMBER>();
    ValueIndex x = vs.createSymbol("x");
    ValueIndex two = vs.createInteger("2");
    ValueIndex x_plus_2 = vs.addScalar(x, two);

    std::string out;
    vs.writeValue(pi, out);
    REQUIRE(out == "π");

    out.clear();
    vs.writeValue(e, out);
    REQUIRE(out == "e");

    out.clear();
    vs.writeValue(x_plus_2, out);
    REQUIRE(out == "x + 2");
}

TEST_CASE("ValueSystem copy constructor preserves values safely") {
    ValueSystem vs;
    ValueIndex big = vs.createInteger("123456789012345678901234567890");
    ValueIndex sym = vs.createSymbol("n");
    ValueIndex sum = vs.addScalar(sym, vs.createInteger("1"));

    ValueSystem copy(vs);
    std::string out_big;
    copy.writeValue(big, out_big);
    REQUIRE(out_big == "123,456,789,012,345,678,901,234,567,890");

    std::string out_sum;
    copy.writeValue(sum, out_sum);
    REQUIRE(out_sum == "n + 1");
}

TEST_CASE("ValueSystem rationals, floats, and cross-pool clone") {
    ValueSystem src;
    ValueIndex r1 = src.createRationalFromDecimal("0.25");
    ValueIndex r2 = src.createRationalFromDecimal("0.5");
    ValueIndex rsum = src.addScalar(r1, r2);
    ValueIndex flt = src.createFloat(1.5);
    ValueIndex fsum = src.addScalar(rsum, flt);

    std::string out;
    src.writeValue(rsum, out);
    REQUIRE(out == "3/4");

    out.clear();
    src.writeValue(fsum, out);
    REQUIRE(out == "2.25");

    ValueSystem dst;
    ValueIndex cloned_rsum = dst.clone(src, rsum);
    ValueIndex cloned_flt = dst.clone(src, flt);
    ValueIndex dst_sum = dst.addScalar(cloned_rsum, cloned_flt);

    out.clear();
    dst.writeValue(dst_sum, out);
    REQUIRE(out == "2.25");
}
