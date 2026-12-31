#include <catch2/catch_test_macros.hpp>

#include "forscape_unicode.h"

using namespace Forscape;

TEST_CASE("UTF-8 validation accepts valid strings and rejects ill-formed sequences", "[unicode]") {
    #define CONTINUATION_CHAR "\x82"
    #define TWO_BYTE_LEAD "\xC0"
    #define THREE_BYTE_LEAD "\xEE"
    #define FOUR_BYTE_LEAD "\xFF"
    #define ZERO_WIDTH_CODEPOINT "\xCC\x88"

    CHECK_FALSE(isIllFormedUtf8(""));
    CHECK_FALSE(isIllFormedUtf8("Hello world!"));
    CHECK_FALSE(isIllFormedUtf8("A = πr²"));
    CHECK_FALSE(isIllFormedUtf8("mẍ + cẋ + kx = F"));
    CHECK_FALSE(isIllFormedUtf8("\t\n\0"));
    CHECK_FALSE(isIllFormedUtf8("x" ZERO_WIDTH_CODEPOINT));
    CHECK_FALSE(isIllFormedUtf8(TWO_BYTE_LEAD CONTINUATION_CHAR));
    CHECK_FALSE(isIllFormedUtf8(THREE_BYTE_LEAD CONTINUATION_CHAR CONTINUATION_CHAR));
    CHECK_FALSE(isIllFormedUtf8(FOUR_BYTE_LEAD CONTINUATION_CHAR CONTINUATION_CHAR CONTINUATION_CHAR));
    CHECK_FALSE(isIllFormedUtf8("(╯°□°)╯︵ ┻━┻"));
    CHECK_FALSE(isIllFormedUtf8("( ͡° ͜ʖ ͡°)"));
    CHECK_FALSE(isIllFormedUtf8("Unicode is cool 😎"));
    CHECK_FALSE(isIllFormedUtf8("爱 кохання عشق Любовь אהבה 사랑 Αγάπη प्यार  Gràdh 愛する"));

    CHECK(isIllFormedUtf8("Continuation char without leading byte:" CONTINUATION_CHAR));
    CHECK(isIllFormedUtf8("Two continuation chars where one expected:" TWO_BYTE_LEAD CONTINUATION_CHAR CONTINUATION_CHAR));
    CHECK(isIllFormedUtf8("No continuation char with end:" TWO_BYTE_LEAD));
    CHECK(isIllFormedUtf8("No continuation char with text:" TWO_BYTE_LEAD "normal ASCII"));
    CHECK(isIllFormedUtf8(THREE_BYTE_LEAD CONTINUATION_CHAR));
    CHECK(isIllFormedUtf8(THREE_BYTE_LEAD CONTINUATION_CHAR CONTINUATION_CHAR CONTINUATION_CHAR));
    CHECK(isIllFormedUtf8(FOUR_BYTE_LEAD CONTINUATION_CHAR CONTINUATION_CHAR "normal ASCII"));
    CHECK(isIllFormedUtf8(ZERO_WIDTH_CODEPOINT "Leading zero-width codepoint"));

    #undef CONTINUATION_CHAR
    #undef TWO_BYTE_LEAD
    #undef THREE_BYTE_LEAD
    #undef FOUR_BYTE_LEAD
    #undef ZERO_WIDTH_CODEPOINT
}
