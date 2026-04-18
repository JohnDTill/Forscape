#include <catch2/catch_test_macros.hpp>

#include "forscape_typekind.h"

using namespace Forscape;

#ifdef CONFIRM_32BIT_COMPILATION
#include <iostream>
TEST_CASE( "confirm_32bit" ) {
    REQUIRE(sizeof(size_t)*8 == 32);
    std::cout << "Confirmed program under test is 32-bit." << std::endl;
}
#endif

struct TypeKindEntry {
    TypeKindIndex index;
    TypeKindMask mask;

    TypeKindEntry() noexcept = default;
    TypeKindEntry(TypeKindIndex index, TypeKindMask mask) noexcept : index(index), mask(mask) {}
};

static const std::array<TypeKindEntry, NUM_TYPEKINDS> tks {
    TypeKindEntry(TKI_Recursive, TKM_Recursive),
    TypeKindEntry(TKI_Unknown, TKM_Unknown),

    TypeKindEntry(TKI_Scalar, TKM_Scalar),
    TypeKindEntry(TKI_Matrix, TKM_Matrix),
    TypeKindEntry(TKI_Numeric, TKM_Numeric),
    TypeKindEntry(TKI_Bool, TKM_Bool),
    TypeKindEntry(TKI_Set, TKM_Set),
    TypeKindEntry(TKI_List, TKM_List),
    TypeKindEntry(TKI_String, TKM_String),
    TypeKindEntry(TKI_Function, TKM_Function),
    TypeKindEntry(TKI_Class, TKM_Class),
    TypeKindEntry(TKI_Object, TKM_Object),
    TypeKindEntry(TKI_Void, TKM_Void),
};

TEST_CASE("tks_populated") { for(auto tk:tks) REQUIRE(tk.mask + tk.index != 0); }
TEST_CASE("index") { for(auto tk:tks) REQUIRE(index(tk.mask) == tk.index); }
TEST_CASE("mask") { for(auto tk:tks) REQUIRE(mask(tk.index) == tk.mask); }
TEST_CASE("lca_self") { for(auto tk:tks) REQUIRE(lca(tk.mask, tk.mask) == tk.mask); }
TEST_CASE("lca_recursive_rhs") { for(auto tk:tks) REQUIRE(lca(tk.mask, TKM_Recursive) == TKM_Recursive); }
TEST_CASE("lca_recursive_lhs") { for(auto tk:tks) REQUIRE(lca(TKM_Recursive, tk.mask) == TKM_Recursive); }
TEST_CASE("lca_unknown_rhs") { for(auto tk:tks) if(tk.mask != TKM_Recursive) REQUIRE(lca(tk.mask, TKM_Unknown) == TKM_Unknown); }
TEST_CASE("lca_unknown_lhs") { for(auto tk:tks) if(tk.mask != TKM_Recursive) REQUIRE(lca(TKM_Unknown, tk.mask) == TKM_Unknown); }
TEST_CASE( "lca_matrix" ) { REQUIRE(lca(TKM_Scalar, TKM_Matrix) == TKM_Numeric); }

TEST_CASE("lca_object_rhs") {
    for(auto tk:tks) if(tk.mask != TKM_Recursive) REQUIRE(lca(tk.mask, TKM_Object) == (tk.mask==TKM_Unknown ? TKM_Unknown : TKM_Object));
}

TEST_CASE("lca_object_lhs") {
    for(auto tk:tks) if(tk.mask != TKM_Recursive) REQUIRE(lca(TKM_Object, tk.mask) == (tk.mask==TKM_Unknown ? TKM_Unknown : TKM_Object));
}

TEST_CASE( "lca_none" ) {
    REQUIRE(lca(TKM_Scalar, TKM_List) == TKM_TypeError);
    REQUIRE(lca(TKM_Class, TKM_Bool) == TKM_TypeError);
}


struct ScalarKindEntry {
    ScalarKindCastMask cast_mask;
    ScalarKindParentTypeMask parent_mask;
    std::string str;

    ScalarKindEntry() noexcept = default;
    ScalarKindEntry(ScalarKindCastMask cast_mask, ScalarKindParentTypeMask parent_mask, std::string str) noexcept
        : cast_mask(cast_mask), parent_mask(parent_mask), str(str) {}
};

static const std::vector<ScalarKindEntry> sks = {
    ScalarKindEntry(SKCM_Float, SKPTM_Float, "𝔽"),
    ScalarKindEntry(SKCM_Real, SKPTM_Real, "ℝ"),
    ScalarKindEntry(SKCM_Rational, SKPTM_Rational, "ℚ"),
    ScalarKindEntry(SKCM_Int, SKPTM_Int, "ℤ"),
    ScalarKindEntry(SKCM_ComplexFloat, SKPTM_ComplexFloat, "ℂ<𝔽>"),
    ScalarKindEntry(SKCM_Complex, SKPTM_Complex, "ℂ"),
    ScalarKindEntry(SKCM_ComplexRational, SKPTM_ComplexRational, "ℂ<ℚ>"),
    ScalarKindEntry(SKCM_ComplexInt, SKPTM_ComplexInt, "ℂ<ℤ>"),
};

TEST_CASE("sks_populated") { for(auto& sk:sks) REQUIRE((sk.cast_mask | sk.parent_mask) != 0); }
TEST_CASE("parentTypeMask") { for(auto& sk:sks) REQUIRE(parentTypeMask(sk.cast_mask) == sk.parent_mask); }
TEST_CASE("castMask") { for(auto& sk:sks) REQUIRE(castMask(sk.parent_mask) == sk.cast_mask); }
TEST_CASE("SKCM_lca_self") { for(auto& sk:sks) REQUIRE(lca(sk.cast_mask, sk.cast_mask) == sk.cast_mask); }
TEST_CASE("SKPTM_lca_self") { for(auto& sk:sks) REQUIRE(lca(sk.parent_mask, sk.parent_mask) == sk.parent_mask); }

TEST_CASE("SKCM_lca") {
    static const std::vector<
        std::pair<
            std::pair<
                ScalarKindCastMask, ScalarKindCastMask
            >,
            ScalarKindCastMask
        >
    >
    test_cases = {
        {{SKCM_Int, SKCM_Int}, SKCM_Int},
        {{SKCM_Int, SKCM_Rational}, SKCM_Rational},
        {{SKCM_Int, SKCM_Real}, SKCM_Real},
        {{SKCM_Int, SKCM_Float}, SKCM_Float},
        {{SKCM_Int, SKCM_ComplexInt}, SKCM_ComplexInt},
        {{SKCM_Int, SKCM_ComplexRational}, SKCM_ComplexRational},
        {{SKCM_Int, SKCM_Complex}, SKCM_Complex},
        {{SKCM_Int, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_Rational, SKCM_Int}, SKCM_Rational},
        {{SKCM_Rational, SKCM_Rational}, SKCM_Rational},
        {{SKCM_Rational, SKCM_Real}, SKCM_Real},
        {{SKCM_Rational, SKCM_Float}, SKCM_Float},
        {{SKCM_Rational, SKCM_ComplexInt}, SKCM_ComplexRational},
        {{SKCM_Rational, SKCM_ComplexRational}, SKCM_ComplexRational},
        {{SKCM_Rational, SKCM_Complex}, SKCM_Complex},
        {{SKCM_Rational, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_Real, SKCM_Int}, SKCM_Real},
        {{SKCM_Real, SKCM_Rational}, SKCM_Real},
        {{SKCM_Real, SKCM_Real}, SKCM_Real},
        {{SKCM_Real, SKCM_Float}, SKCM_Float},
        {{SKCM_Real, SKCM_ComplexInt}, SKCM_Complex},
        {{SKCM_Real, SKCM_ComplexRational}, SKCM_Complex},
        {{SKCM_Real, SKCM_Complex}, SKCM_Complex},
        {{SKCM_Real, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_Float, SKCM_Int}, SKCM_Float},
        {{SKCM_Float, SKCM_Rational}, SKCM_Float},
        {{SKCM_Float, SKCM_Real}, SKCM_Float},
        {{SKCM_Float, SKCM_Float}, SKCM_Float},
        {{SKCM_Float, SKCM_ComplexInt}, SKCM_ComplexFloat},
        {{SKCM_Float, SKCM_ComplexRational}, SKCM_ComplexFloat},
        {{SKCM_Float, SKCM_Complex}, SKCM_ComplexFloat},
        {{SKCM_Float, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_ComplexInt, SKCM_Int}, SKCM_ComplexInt},
        {{SKCM_ComplexInt, SKCM_Rational}, SKCM_ComplexRational},
        {{SKCM_ComplexInt, SKCM_Real}, SKCM_Complex},
        {{SKCM_ComplexInt, SKCM_Float}, SKCM_ComplexFloat},
        {{SKCM_ComplexInt, SKCM_ComplexInt}, SKCM_ComplexInt},
        {{SKCM_ComplexInt, SKCM_ComplexRational}, SKCM_ComplexRational},
        {{SKCM_ComplexInt, SKCM_Complex}, SKCM_Complex},
        {{SKCM_ComplexInt, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_ComplexRational, SKCM_Int}, SKCM_ComplexRational},
        {{SKCM_ComplexRational, SKCM_Rational}, SKCM_ComplexRational},
        {{SKCM_ComplexRational, SKCM_Real}, SKCM_Complex},
        {{SKCM_ComplexRational, SKCM_Float}, SKCM_ComplexFloat},
        {{SKCM_ComplexRational, SKCM_ComplexInt}, SKCM_ComplexRational},
        {{SKCM_ComplexRational, SKCM_ComplexRational}, SKCM_ComplexRational},
        {{SKCM_ComplexRational, SKCM_Complex}, SKCM_Complex},
        {{SKCM_ComplexRational, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_Complex, SKCM_Int}, SKCM_Complex},
        {{SKCM_Complex, SKCM_Rational}, SKCM_Complex},
        {{SKCM_Complex, SKCM_Real}, SKCM_Complex},
        {{SKCM_Complex, SKCM_Float}, SKCM_ComplexFloat},
        {{SKCM_Complex, SKCM_ComplexInt}, SKCM_Complex},
        {{SKCM_Complex, SKCM_ComplexRational}, SKCM_Complex},
        {{SKCM_Complex, SKCM_Complex}, SKCM_Complex},
        {{SKCM_Complex, SKCM_ComplexFloat}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_Int}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_Rational}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_Real}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_Float}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_ComplexInt}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_ComplexRational}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_Complex}, SKCM_ComplexFloat},
        {{SKCM_ComplexFloat, SKCM_ComplexFloat}, SKCM_ComplexFloat},
    };

    for(const auto test_case : test_cases)
        REQUIRE(lca(test_case.first.first, test_case.first.second) == test_case.second);
}

TEST_CASE("SKPTM_lca") {
    static const std::vector<
        std::pair<
            std::pair<
                ScalarKindParentTypeMask, ScalarKindParentTypeMask
                >,
            ScalarKindParentTypeMask
        >
    >
    test_cases = {
        {{SKPTM_Int, SKPTM_Int}, SKPTM_Int},
        {{SKPTM_Int, SKPTM_Rational}, SKPTM_Rational},
        {{SKPTM_Int, SKPTM_Real}, SKPTM_Real},
        {{SKPTM_Int, SKPTM_Float}, SKPTM_Real},
        {{SKPTM_Int, SKPTM_ComplexInt}, SKPTM_ComplexInt},
        {{SKPTM_Int, SKPTM_ComplexRational}, SKPTM_ComplexRational},
        {{SKPTM_Int, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_Int, SKPTM_ComplexFloat}, SKPTM_Complex},
        {{SKPTM_Rational, SKPTM_Int}, SKPTM_Rational},
        {{SKPTM_Rational, SKPTM_Rational}, SKPTM_Rational},
        {{SKPTM_Rational, SKPTM_Real}, SKPTM_Real},
        {{SKPTM_Rational, SKPTM_Float}, SKPTM_Real},
        {{SKPTM_Rational, SKPTM_ComplexInt}, SKPTM_ComplexRational},
        {{SKPTM_Rational, SKPTM_ComplexRational}, SKPTM_ComplexRational},
        {{SKPTM_Rational, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_Rational, SKPTM_ComplexFloat}, SKPTM_Complex},
        {{SKPTM_Real, SKPTM_Int}, SKPTM_Real},
        {{SKPTM_Real, SKPTM_Rational}, SKPTM_Real},
        {{SKPTM_Real, SKPTM_Real}, SKPTM_Real},
        {{SKPTM_Real, SKPTM_Float}, SKPTM_Real},
        {{SKPTM_Real, SKPTM_ComplexInt}, SKPTM_Complex},
        {{SKPTM_Real, SKPTM_ComplexRational}, SKPTM_Complex},
        {{SKPTM_Real, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_Real, SKPTM_ComplexFloat}, SKPTM_Complex},
        {{SKPTM_Float, SKPTM_Int}, SKPTM_Real},
        {{SKPTM_Float, SKPTM_Rational}, SKPTM_Real},
        {{SKPTM_Float, SKPTM_Real}, SKPTM_Real},
        {{SKPTM_Float, SKPTM_Float}, SKPTM_Float},
        {{SKPTM_Float, SKPTM_ComplexInt}, SKPTM_Complex},
        {{SKPTM_Float, SKPTM_ComplexRational}, SKPTM_Complex},
        {{SKPTM_Float, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_Float, SKPTM_ComplexFloat}, SKPTM_ComplexFloat},
        {{SKPTM_ComplexInt, SKPTM_Int}, SKPTM_ComplexInt},
        {{SKPTM_ComplexInt, SKPTM_Rational}, SKPTM_ComplexRational},
        {{SKPTM_ComplexInt, SKPTM_Real}, SKPTM_Complex},
        {{SKPTM_ComplexInt, SKPTM_Float}, SKPTM_Complex},
        {{SKPTM_ComplexInt, SKPTM_ComplexInt}, SKPTM_ComplexInt},
        {{SKPTM_ComplexInt, SKPTM_ComplexRational}, SKPTM_ComplexRational},
        {{SKPTM_ComplexInt, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_ComplexInt, SKPTM_ComplexFloat}, SKPTM_Complex},
        {{SKPTM_ComplexRational, SKPTM_Int}, SKPTM_ComplexRational},
        {{SKPTM_ComplexRational, SKPTM_Rational}, SKPTM_ComplexRational},
        {{SKPTM_ComplexRational, SKPTM_Real}, SKPTM_Complex},
        {{SKPTM_ComplexRational, SKPTM_Float}, SKPTM_Complex},
        {{SKPTM_ComplexRational, SKPTM_ComplexInt}, SKPTM_ComplexRational},
        {{SKPTM_ComplexRational, SKPTM_ComplexRational}, SKPTM_ComplexRational},
        {{SKPTM_ComplexRational, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_ComplexRational, SKPTM_ComplexFloat}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_Int}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_Rational}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_Real}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_Float}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_ComplexInt}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_ComplexRational}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_Complex, SKPTM_ComplexFloat}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_Int}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_Rational}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_Real}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_Float}, SKPTM_ComplexFloat},
        {{SKPTM_ComplexFloat, SKPTM_ComplexInt}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_ComplexRational}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_Complex}, SKPTM_Complex},
        {{SKPTM_ComplexFloat, SKPTM_ComplexFloat}, SKPTM_ComplexFloat},
    };

    for(const auto test_case : test_cases)
        REQUIRE(lca(test_case.first.first, test_case.first.second) == test_case.second);
}

TEST_CASE("writeScalarKind") {
    for(auto& sk : sks){
        std::string str;
        writeScalarKind(sk.cast_mask, str);
        REQUIRE(str == sk.str);
    }
}
