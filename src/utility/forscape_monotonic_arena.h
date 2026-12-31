#ifndef FORSCAPE_MONOTONIC_ARENA_H
#define FORSCAPE_MONOTONIC_ARENA_H

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace Forscape {

/// Chunked monotonic bump allocator for trivially-destructible objects.
///
/// Addresses of allocated objects remain stable for the lifetime of the arena
/// (until reset() or destruction), eliminating pointer-swizzling passes and
/// vector-relocation hazards.
///
/// Thread model: single writer allocates during construction; once construction
/// completes, arbitrarily many reader threads may safely follow pointers into
/// the arena concurrently; the last owning thread destroys the arena.
class MonotonicArena {
public:
    static constexpr size_t DEFAULT_INITIAL_CHUNK_SIZE = 4096;
    static constexpr size_t DEFAULT_MAX_CHUNK_SIZE = 4 * 1024 * 1024;

    explicit MonotonicArena(
        size_t initial_chunk_size = DEFAULT_INITIAL_CHUNK_SIZE,
        size_t max_chunk_size = DEFAULT_MAX_CHUNK_SIZE) noexcept
        : initial_chunk_size(initial_chunk_size),
          max_chunk_size(std::max(initial_chunk_size, max_chunk_size)),
          next_chunk_size(initial_chunk_size) {}

    ~MonotonicArena() noexcept {
        reset();
    }

    MonotonicArena(const MonotonicArena&) = delete;
    MonotonicArena& operator=(const MonotonicArena&) = delete;

    MonotonicArena(MonotonicArena&& other) noexcept
        : chunks(std::move(other.chunks)),
          cur_ptr(other.cur_ptr),
          cur_end(other.cur_end),
          initial_chunk_size(other.initial_chunk_size),
          max_chunk_size(other.max_chunk_size),
          next_chunk_size(other.next_chunk_size) {
        other.cur_ptr = nullptr;
        other.cur_end = nullptr;
        other.next_chunk_size = other.initial_chunk_size;
    }

    MonotonicArena& operator=(MonotonicArena&& other) noexcept {
        if (this != &other) {
            reset();
            chunks = std::move(other.chunks);
            cur_ptr = other.cur_ptr;
            cur_end = other.cur_end;
            initial_chunk_size = other.initial_chunk_size;
            max_chunk_size = other.max_chunk_size;
            next_chunk_size = other.next_chunk_size;
            other.cur_ptr = nullptr;
            other.cur_end = nullptr;
            other.next_chunk_size = other.initial_chunk_size;
        }
        return *this;
    }

    void* allocate(size_t size, size_t align = alignof(std::max_align_t)) {
        assert(align != 0 && (align & (align - 1)) == 0 && "Alignment must be a power of two");

        if (cur_ptr != nullptr) {
            const uintptr_t addr = reinterpret_cast<uintptr_t>(cur_ptr);
            const uintptr_t aligned = (addr + (align - 1)) & ~(align - 1);
            std::byte* next = reinterpret_cast<std::byte*>(aligned) + size;
            if (next <= cur_end) {
                cur_ptr = next;
                return reinterpret_cast<void*>(aligned);
            }
        }

        return allocateSlow(size, align);
    }

    template <typename T, typename... Args>
    T* emplace(Args&&... args) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "MonotonicArena only supports trivially destructible types");
        void* mem = allocate(sizeof(T), alignof(T));
        return ::new (mem) T(std::forward<Args>(args)...);
    }

    bool owns(const void* ptr) const noexcept {
        if (ptr == nullptr || chunks.empty()) return false;
        const uintptr_t target = reinterpret_cast<uintptr_t>(ptr);
        const size_t last = chunks.size() - 1;
        for (size_t i = 0; i < last; ++i) {
            const uintptr_t start = reinterpret_cast<uintptr_t>(chunks[i].data);
            if (target >= start && target < start + chunks[i].used) return true;
        }
        const uintptr_t last_start = reinterpret_cast<uintptr_t>(chunks[last].data);
        const uintptr_t last_end = reinterpret_cast<uintptr_t>(cur_ptr);
        return target >= last_start && target < last_end;
    }

    void reset() noexcept {
        for (const Chunk& c : chunks) {
            ::operator delete(c.data, std::align_val_t{c.align});
        }
        chunks.clear();
        cur_ptr = nullptr;
        cur_end = nullptr;
        next_chunk_size = initial_chunk_size;
    }

    size_t chunkCount() const noexcept { return chunks.size(); }

private:
    struct Chunk {
        std::byte* data;
        size_t used;
        size_t capacity;
        size_t align;
    };

    void* allocateSlow(size_t size, size_t align) {
        if (!chunks.empty()) {
            chunks.back().used = static_cast<size_t>(cur_ptr - chunks.back().data);
        }

        const size_t chunk_align = std::max(align, alignof(std::max_align_t));
        const size_t chunk_cap = std::max(next_chunk_size, size);
        std::byte* data = static_cast<std::byte*>(::operator new(chunk_cap, std::align_val_t{chunk_align}));
        chunks.push_back(Chunk{data, 0, chunk_cap, chunk_align});

        cur_ptr = data + size;
        cur_end = data + chunk_cap;
        if (next_chunk_size < max_chunk_size) {
            next_chunk_size = std::min(next_chunk_size * 2, max_chunk_size);
        }
        return data;
    }

    std::vector<Chunk> chunks;
    std::byte* cur_ptr = nullptr;
    std::byte* cur_end = nullptr;
    size_t initial_chunk_size;
    size_t max_chunk_size;
    size_t next_chunk_size;
};

}  // namespace Forscape

#endif  // FORSCAPE_MONOTONIC_ARENA_H
