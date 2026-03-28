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

static const std::array<TypeKindEntry, NUM_TYPEKINDS+1> tks {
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

    TypeKindEntry(TKI_TypeError, TKM_TypeError),
};

TEST_CASE("tks_populated") { for(auto tk:tks) REQUIRE(tk.mask + tk.index != 0); }
TEST_CASE("index") { for(auto tk:tks) REQUIRE(index(tk.mask) == tk.index); }
TEST_CASE("mask") { for(auto tk:tks) REQUIRE(mask(tk.index) == tk.mask); }
TEST_CASE("lca_self") { for(auto tk:tks) REQUIRE(lca(tk.mask, tk.mask) == tk.mask); }
TEST_CASE("lca_unknown_rhs") { for(auto tk:tks) REQUIRE(lca(tk.mask, TKM_Unknown) == tk.mask); }
TEST_CASE("lca_unknown_lhs") { for(auto tk:tks) REQUIRE(lca(TKM_Unknown, tk.mask) == tk.mask); }
TEST_CASE("lca_error_rhs") { for(auto tk:tks) REQUIRE(lca(tk.mask, TKM_TypeError) == TKM_TypeError); }
TEST_CASE("lca_error_lhs") { for(auto tk:tks) REQUIRE(lca(TKM_TypeError, tk.mask) == TKM_TypeError); }
TEST_CASE( "lca_matrix" ) { REQUIRE(lca(TKM_Scalar, TKM_Matrix) == TKM_Numeric); }

TEST_CASE( "lca_none" ) {
    REQUIRE(lca(TKM_Scalar, TKM_List) == TKM_TypeError);
    REQUIRE(lca(TKM_Class, TKM_Bool) == TKM_TypeError);
}
