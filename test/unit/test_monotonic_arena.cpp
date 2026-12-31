#include <catch2/catch_test_macros.hpp>
#include "forscape_monotonic_arena.h"

#include <cstdint>
#include <vector>

using namespace Forscape;

namespace {
struct alignas(32) OverAligned {
    uint64_t a;
    uint64_t b;
    uint64_t c;
    uint64_t d;
};
}  // namespace

TEST_CASE("MonotonicArena preserves pointer stability across chunks", "[arena]") {
    MonotonicArena arena(64);
    std::vector<uint64_t*> ptrs;
    ptrs.reserve(200);

    for (uint64_t i = 0; i < 200; ++i) {
        uint64_t* p = arena.emplace<uint64_t>(i * 7 + 3);
        REQUIRE(p != nullptr);
        REQUIRE(arena.owns(p));
        ptrs.push_back(p);
    }

    REQUIRE(arena.chunkCount() > 1);
    for (uint64_t i = 0; i < 200; ++i) {
        REQUIRE(*ptrs[i] == i * 7 + 3);
        REQUIRE(arena.owns(ptrs[i]));
    }

    uint64_t stack_val = 0;
    REQUIRE_FALSE(arena.owns(nullptr));
    REQUIRE_FALSE(arena.owns(&stack_val));

    arena.reset();
    REQUIRE(arena.chunkCount() == 0);
    REQUIRE_FALSE(arena.owns(ptrs[0]));
}

TEST_CASE("MonotonicArena honors alignment and oversized allocations", "[arena]") {
    MonotonicArena arena(64);

    uint8_t* b = arena.emplace<uint8_t>(42);
    OverAligned* oa = arena.emplace<OverAligned>(OverAligned{1, 2, 3, 4});
    REQUIRE((reinterpret_cast<uintptr_t>(oa) % alignof(OverAligned)) == 0);
    REQUIRE(*b == 42);
    REQUIRE(oa->d == 4);
    REQUIRE(arena.owns(oa));

    void* big = arena.allocate(512, 16);
    REQUIRE(big != nullptr);
    REQUIRE((reinterpret_cast<uintptr_t>(big) % 16) == 0);
    REQUIRE(arena.owns(big));
}

TEST_CASE("MonotonicArena move semantics transfer ownership", "[arena]") {
    MonotonicArena a(64);
    int* p = a.emplace<int>(12345);
    REQUIRE(a.owns(p));

    MonotonicArena b(std::move(a));
    REQUIRE_FALSE(a.owns(p));
    REQUIRE(b.owns(p));
    REQUIRE(*p == 12345);
}
