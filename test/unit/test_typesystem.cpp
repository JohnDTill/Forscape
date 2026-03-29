#include <catch2/catch_test_macros.hpp>

#include "forscape_typesystem.h"

using namespace Forscape;

struct TypeEntry {
    TypeIndex index;
    bool addable;
    std::string str;

    TypeEntry() noexcept = default;
    TypeEntry(TypeIndex index, bool addable, const std::string& str) noexcept
        : index(index), addable(addable), str(str) {}
};

static const std::vector<TypeEntry> types {
    TypeEntry(TypeSystem::UNKNOWN, true, "Unknown"),
    TypeEntry(TypeSystem::ERROR, false, "Type Error"),
    TypeEntry(TypeSystem::INT, true, "ℤ"),
    TypeEntry(TypeSystem::RATIONAL, true, "ℚ"),
    TypeEntry(TypeSystem::REAL, true, "ℝ"),
    TypeEntry(TypeSystem::FLOAT, true, "𝔽"),
    TypeEntry(TypeSystem::COMPLEX_INT, true, "ℂ<ℤ>"),
    TypeEntry(TypeSystem::COMPLEX_RATIONAL, true, "ℂ<ℚ>"),
    TypeEntry(TypeSystem::COMPLEX, true, "ℂ"),
    TypeEntry(TypeSystem::COMPLEX_FLOAT, true, "ℂ<𝔽>"),
    TypeEntry(TypeSystem::STRING, true, "String"),
    TypeEntry(TypeSystem::BOOLEAN, false, "Boolean"),
};

TEST_CASE("supportsAddOperator") {
    TypeSystem ts;
    for(auto& type : types) REQUIRE(ts.supportsAddOperator(type.index) == type.addable);
}

TEST_CASE("addResultType") {
    TypeSystem ts;
    REQUIRE(ts.addResultType(TypeSystem::INT, TypeSystem::RATIONAL) == TypeSystem::RATIONAL);
    REQUIRE(ts.addResultType(TypeSystem::COMPLEX_INT, TypeSystem::RATIONAL) == TypeSystem::COMPLEX_RATIONAL);
    REQUIRE(ts.addResultType(TypeSystem::INT, TypeSystem::FLOAT) == TypeSystem::FLOAT);
    REQUIRE(ts.addResultType(TypeSystem::STRING, TypeSystem::STRING) == TypeSystem::STRING);
    REQUIRE(ts.addResultType(TypeSystem::INT, TypeSystem::STRING) == TypeSystem::ERROR);
    REQUIRE(ts.addResultType(TypeSystem::INT, TypeSystem::UNKNOWN) == TypeSystem::UNKNOWN);

    // TODO: objects aren't global, this needs to be created
    // REQUIRE(ts.addResultType(TypeSystem::INT, TypeSystem::OBJECT) == TypeSystem::OBJECT);
}

TEST_CASE("writeType") {
    TypeSystem ts;
    for(auto& type : types){
        std::string str;
        ts.writeType(type.index, str);
        REQUIRE(str == type.str);
    }
}
