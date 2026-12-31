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

TEST_CASE("ValueSystem addScalars, RationalConversionOption, and concatStrings") {
    ValueSystem vs;

    // N-ary scalar addition with big-int overflow
    ValueIndex a = vs.createInteger("123456789012345678901234567890");
    ValueIndex b = vs.createInteger("10");
    ValueIndex c = vs.createInteger("5");
    ValueIndex args[3] = {a, b, c};
    ValueIndex sum = vs.addScalars(args);
    std::string out;
    vs.writeValue(sum, out);
    REQUIRE(out == "123,456,789,012,345,678,901,234,567,905");

    // RationalConversionOption on rationals
    ValueIndex r1 = vs.createRationalFromDecimal("0.25");
    ValueIndex r2 = vs.createRationalFromDecimal("0.5");
    ValueIndex exact_sum = vs.addScalar(r1, r2, RationalConversionOption::ARBITRARY_PRECISION);
    out.clear();
    vs.writeValue(exact_sum, out);
    REQUIRE(out == "3/4");

    ValueIndex float_sum = vs.addScalar(r1, r2, RationalConversionOption::CONVERT_TO_FLOAT);
    out.clear();
    vs.writeValue(float_sum, out);
    REQUIRE(out == "0.75");

    // Big rational overflows to float under CONVERT_ON_OVERFLOW, stays exact under ARBITRARY_PRECISION
    ValueIndex big_r1 = vs.createRationalFromDecimal("0.12345678901234567890123456789");
    ValueIndex big_r2 = vs.createRationalFromDecimal("0.5");
    ValueIndex big_exact = vs.addScalar(big_r1, big_r2, RationalConversionOption::ARBITRARY_PRECISION);
    ValueIndex big_overflow = vs.addScalar(big_r1, big_r2, RationalConversionOption::CONVERT_ON_OVERFLOW);
    std::string exact_str;
    vs.writeValue(big_exact, exact_str);
    REQUIRE(exact_str.find('/') != std::string::npos);
    out.clear();
    vs.writeValue(big_overflow, out);
    REQUIRE(out.find('/') == std::string::npos);

    // String concatenation (binary and n-ary)
    ValueIndex s1 = vs.createString("Hello, ");
    ValueIndex s2 = vs.createString("Forscape");
    ValueIndex s3 = vs.createString("!");
    ValueIndex s_args[3] = {s1, s2, s3};
    ValueIndex joined = vs.concatStrings(s_args);
    REQUIRE(vs.readString(joined) == "Hello, Forscape!");
}

TEST_CASE("ValueSystem negScalar, mulScalars, and divScalar") {
    ValueSystem vs;
    std::string out;

    ValueIndex six = vs.createInteger("6");
    ValueIndex four = vs.createInteger("4");
    ValueIndex neg_six = vs.negScalar(six);
    vs.writeValue(neg_six, out);
    REQUIRE(out == "-6");

    ValueIndex factors[3] = {vs.createInteger("2"), vs.createInteger("3"), vs.createInteger("7")};
    ValueIndex prod = vs.mulScalars(factors);
    out.clear();
    vs.writeValue(prod, out);
    REQUIRE(out == "42");

    ValueIndex exact_div = vs.divScalar(six, four, RationalConversionOption::ARBITRARY_PRECISION);
    out.clear();
    vs.writeValue(exact_div, out);
    REQUIRE(out == "3/2");

    ValueIndex float_div = vs.divScalar(six, four, RationalConversionOption::CONVERT_TO_FLOAT);
    out.clear();
    vs.writeValue(float_div, out);
    REQUIRE(out == "1.5");

    REQUIRE(vs.isNumericZero(vs.createInteger("0")));
    REQUIRE(vs.isNumericZero(vs.createFloat(0.0)));
    REQUIRE_FALSE(vs.isNumericZero(six));
    REQUIRE(vs.isOne(vs.createInteger("1")));
    REQUIRE_FALSE(vs.isOne(six));
}

TEST_CASE("ValueSystem Boolean algebra (concrete and symbolic ROBDD)") {
    ValueSystem vs;

    REQUIRE(vs.isTrue(ValueSystem::TRUE));
    REQUIRE(vs.isFalse(ValueSystem::FALSE));
    REQUIRE(vs.isFalse(vs.logicalNot(ValueSystem::TRUE)));
    REQUIRE(vs.isTrue(vs.logicalNot(ValueSystem::FALSE)));
    REQUIRE(vs.isFalse(vs.logicalAnd(ValueSystem::TRUE, ValueSystem::FALSE)));
    REQUIRE(vs.isTrue(vs.logicalOr(ValueSystem::FALSE, ValueSystem::TRUE)));

    ValueIndex a = vs.createSymbol("a");
    ValueIndex b = vs.createSymbol("b");
    REQUIRE(vs.isFalse(vs.logicalAnd(a, vs.logicalNot(a))));
    REQUIRE(vs.isTrue(vs.logicalOr(a, vs.logicalNot(a))));

    // De Morgan: ¬(a ∧ b) == ¬a ∨ ¬b (canonical ROBDD pointer equality)
    ValueIndex lhs = vs.logicalNot(vs.logicalAnd(a, b));
    ValueIndex rhs = vs.logicalOr(vs.logicalNot(a), vs.logicalNot(b));
    REQUIRE(vs.isEqual(lhs, rhs));
}
