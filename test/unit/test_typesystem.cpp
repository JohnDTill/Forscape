#include <catch2/catch_test_macros.hpp>

#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"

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
    TypeEntry(TypeSystem::VOID, false, "void"),
};

TEST_CASE("supportsAddOperator") {
    ValueSystem vs;
    TypeSystem ts(vs);
    for(const auto& type : types) REQUIRE(ts.supportsAddOperator(type.index) == type.addable);
}

TEST_CASE("addResultType") {
    ValueSystem vs;
    TypeSystem ts(vs);
    REQUIRE(ts.commonParent(TypeSystem::INT, TypeSystem::RATIONAL) == TypeSystem::RATIONAL);
    REQUIRE(ts.commonParent(TypeSystem::COMPLEX_INT, TypeSystem::RATIONAL) == TypeSystem::COMPLEX_RATIONAL);
    REQUIRE(ts.commonParent(TypeSystem::INT, TypeSystem::FLOAT) == TypeSystem::FLOAT);
    REQUIRE(ts.commonParent(TypeSystem::STRING, TypeSystem::STRING) == TypeSystem::STRING);
    REQUIRE(ts.commonParent(TypeSystem::INT, TypeSystem::STRING) == TypeSystem::ERROR);
    REQUIRE(ts.commonParent(TypeSystem::INT, TypeSystem::UNKNOWN) == TypeSystem::UNKNOWN);
}

TEST_CASE("writeType") {
    ValueSystem vs;
    TypeSystem ts(vs);
    for(const auto& type : types){
        std::string str;
        ts.writeType(type.index, str);
        REQUIRE(str == type.str);
    }
}

TEST_CASE("Lists") {
    ValueSystem vs;
    TypeSystem ts(vs);

    auto writeStr = [&](TypeIndex t) {
        std::string out;
        ts.writeType(t, out);
        return out;
    };

    TypeIndex list_of_floats = ts.list(TypeSystem::FLOAT);
    REQUIRE(writeStr(list_of_floats) == "List<𝔽>");

    TypeIndex list_of_complex_ints = ts.list(TypeSystem::COMPLEX_INT);
    REQUIRE(writeStr(list_of_complex_ints) == "List<ℂ<ℤ>>");

    TypeIndex list_of_complex_floats = ts.commonParent(list_of_floats, list_of_complex_ints);
    REQUIRE(writeStr(list_of_complex_floats) == "List<ℂ<𝔽>>");

    TypeIndex list_of_list_of_floats = ts.list(list_of_floats);
    REQUIRE(writeStr(list_of_list_of_floats) == "List<List<𝔽>>");

    TypeIndex list_of_list_of_complex_ints = ts.list(list_of_complex_ints);
    REQUIRE(writeStr(list_of_list_of_complex_ints) == "List<List<ℂ<ℤ>>>");

    TypeIndex list_of_list_of_complex_floats = ts.commonParent(list_of_list_of_floats, list_of_list_of_complex_ints);
    REQUIRE(writeStr(list_of_list_of_complex_floats) == "List<List<ℂ<𝔽>>>");

    TypeIndex list_of_errors = ts.commonParent(list_of_list_of_complex_floats, list_of_complex_floats);
    REQUIRE_FALSE(ts.noError());
    REQUIRE(ts.errorMessage() == "cannot unify types \"List<ℂ<𝔽>>\" and \"ℂ<𝔽>\"");
    REQUIRE(writeStr(list_of_errors) == "List<Type Error>");
}

TEST_CASE("Symbolic Scalars") {
    ValueSystem vs;
    TypeSystem ts(vs);
    TypeIndex result = ts.commonParent(TypeSystem::SYM_INT, TypeSystem::FLOAT);
    REQUIRE(result == TypeSystem::SYM_FLOAT);
    std::string out;
    ts.writeType(result, out);
    REQUIRE(out == "sym<𝔽>");
}
