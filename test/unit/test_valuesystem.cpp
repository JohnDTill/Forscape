#include <catch2/catch_test_macros.hpp>

#include "forscape_valuesystem.h"

using namespace Forscape;

TEST_CASE("ValueSystem integers and arithmetic") {
    ValueSystem vs;
    ValueIndex a = vs.createInteger("2");
    ValueIndex b = vs.createInteger("40");
    ValueIndex sum = vs.add(a, b);

    std::string out;
    vs.writeValue(sum, out);
    REQUIRE(out == "42");

    ValueIndex diff = vs.sub(b, a);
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
    ValueIndex x_plus_2 = vs.add(x, two);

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
    ValueIndex sum = vs.add(sym, vs.createInteger("1"));

    ValueSystem copy(vs);
    std::string out_big;
    copy.writeValue(big, out_big);
    REQUIRE(out_big == "123,456,789,012,345,678,901,234,567,890");

    std::string out_sum;
    copy.writeValue(sum, out_sum);
    REQUIRE(out_sum == "n + 1");
}
