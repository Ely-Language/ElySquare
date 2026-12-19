// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Arena Allocator — bump-pointer allocator with chunked expansion.
// Allocates are fast (single pointer increment); deallocation is bulk-only
// (via `clear()` or `popToMarker()`). Supports optional GC scan access
// and configurable chunk sizes for memory isolation.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string_view>
#include <utility>

#include "allocators/page_mgr.h"
#include "errors/error_codes.h"
#include "errors/panic.h"

namespace es {

/**
 * @brief Arena Allocator — bump-pointer allocator with chunked expansion.
 *
 * Allocates are O(1) bump-pointer operations. Deallocation is bulk-only:
 * either clear the entire arena or roll back to a previously saved Marker.
 *
 * When the current chunk is exhausted, a new chunk is appended (linked list).
 * Each chunk is backed by virtual pages managed by ESPageManager.
 *
 * Supports optional GC scan access — if enabled, the GC can traverse
 * all allocated memory in the arena during mark phases.
 */
class Arena {
private:

    /**
     * @brief A single memory chunk backed by virtual pages.
     *
     * Chunks are linked in a list. The arena allocates from the current
     * chunk via bump-pointer; when full, a new chunk is appended.
     */
    struct Chunk {
        std::byte* data;   ///< Start of usable memory.
        size_t capacity;   ///< Total capacity in bytes.
        size_t offset;     ///< Current bump-pointer offset (bytes used).
        size_t pages;      ///< Number of pages backing this chunk.
        Chunk* next;       ///< Next chunk (nullptr if last).

        /**
         * @brief Create a new chunk and reserve virtual pages.
         * @param bytes Requested capacity in bytes.
         */
        explicit Chunk(size_t bytes) : offset(0), next(nullptr) {
            pages = (bytes + ESL_PAGE_SIZE - 1) / ESL_PAGE_SIZE;
            if (pages == 0) pages = 1;

            capacity = pages * ESL_PAGE_SIZE;
            data = static_cast<std::byte*>(::es::ESPageManager.requestPageChunk(pages));
            if (!data) {
                capacity = 0;
                pages = 0;
            }
        }

        /**
         * @brief Release the chunk's pages back to ESPageManager.
         */
        ~Chunk() {
            if (data) {
                ::es::ESPageManager.releasePageChunk(data, pages);
            }
        }
    };

    Chunk* head;             ///< Head of the chunk list.
    Chunk* current;          ///< Currently allocating from this chunk.
    size_t defaultSize;      ///< Default new-chunk size.

    bool hasGCScanAccess;    ///< true if GC should scan this arena.

    /**
     * @brief Append a new chunk to the arena.
     * @param size Minimum size the new chunk must accommodate.
     */
    inline void expandByNewChunk(size_t size);

    /**
     * @brief Free all chunks and reset the arena.
     */
    inline void clearChunks();

    /**
     * @brief Align @p address up to the next multiple of @p alignment.
     * @param address Unaligned address.
     * @param alignment Power-of-two alignment.
     * @return Aligned address.
     */
    static constexpr size_t alignForward(size_t address, size_t alignment) {
        return (address + alignment - 1) & ~(alignment - 1);
    }

public:
    /**
     * @brief Snapshot of the arena's allocation state.
     *
     * Used with popToMarker() to roll back allocations.
     */
    struct Marker {
        Chunk* chunk{nullptr}; ///< Chunk at the time of snapshot.
        size_t offset{0};      ///< Bump-pointer offset at the time of snapshot.
    };

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    /**
     * @brief Construct a new Arena.
     * @param defaultChunkSize Default size for new chunks (default: 1 MiB).
     * @param GC Whether the GC should scan this arena (default: true).
     */
    Arena(
        size_t defaultChunkSize = 1048576ULL,
        bool GC = true
    );

    /**
     * @brief Destroy the Arena and release all chunks.
     */
    ~Arena();

    /**
     * @brief Check if GC can scan this arena.
     * @return true if GC scan access is enabled.
     */
    inline bool getScanAccess() { return hasGCScanAccess; }

    /**
     * @brief Allocate memory with bump-pointer semantics.
     *
     * Aligns the current offset, bumps by the requested size (padded to
     * alignment), and returns the pointer. If the current chunk is too
     * small, a new chunk is appended.
     *
     * @param bytes Number of bytes to allocate.
     * @param alignment Byte alignment (default: std::max_align_t).
     * @return Pointer to the allocated memory, or nullptr on failure.
     */
    [[nodiscard]] void* alloc(
        size_t bytes,
        size_t alignment = alignof(::std::max_align_t)
    ) noexcept;

    /**
     * @brief Save the current allocation state.
     * @return A Marker that can be passed to popToMarker().
     */
    [[nodiscard]] Marker getMarker() const noexcept {
        return Marker{ current, current ? current->offset : 0 };
    }

    /**
     * @brief Roll back allocations to a saved Marker.
     *
     * Frees all chunks after @p marker.chunk and resets @p marker.chunk's
     * offset to @p marker.offset.
     *
     * @param marker Marker previously returned by getMarker().
     */
    void popToMarker(Marker marker) noexcept;

    /**
     * @brief Free all memory in the arena.
     *
     * Equivalent to creating a new Arena — all chunks are released.
     */
    void clear() noexcept;

    /**
     * @brief Allocate memory sized for type T.
     * @tparam T Target type.
     * @param count Number of elements (default: 1).
     * @return Pointer to the allocated memory, or nullptr on failure.
     */
    template<typename T>
    [[nodiscard]] T* allocof(size_t count = 1) noexcept {
        if (count == 0 || count > SIZE_MAX / sizeof(T)) return nullptr;
        return static_cast<T*>(alloc(sizeof(T) * count, alignof(T)));
    }
};

}