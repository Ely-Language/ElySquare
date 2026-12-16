// SPDX-License-Identifier: MIT

// Meta Arena — per-thread arena for metadata objects (Shapes, transitions).
// Uses a free-list with 128 size buckets for fast allocation and recycling
// of small metadata objects without full arena deallocation.

#pragma once

#include <cstddef>
#include <cstdint>

#include "allocators/arena.h"
#include "backend/include/typing/typing.hpp"
#include "meta/shape_map.h"

namespace ESLowcode {

/**
 * @brief Constants for MetaArena's free-list bucket system.
 */
namespace stuff {

    static constexpr sizeT ALIGN_QUANTUM = 16; ///< All allocations aligned to 16 bytes.
    static constexpr sizeT MIN_BLOCK_SIZE = ALIGN_QUANTUM; ///< Minimum allocatable size.
    static constexpr sizeT NUM_BUCKETS = 128; ///< Number of size buckets (16..2032 bytes).

    /**
     * @brief Align @p size up to the nearest ALIGN_QUANTUM multiple.
     * @param size Requested size.
     * @return Aligned size (at least MIN_BLOCK_SIZE).
     */
    inline sizeT alignSize(sizeT size) noexcept {
        sizeT actual = (size < MIN_BLOCK_SIZE) ? MIN_BLOCK_SIZE : size;
        return (actual + ALIGN_QUANTUM - 1) & ~(ALIGN_QUANTUM - 1);
    }

    /**
     * @brief Convert an aligned size to a bucket index.
     * @param alignedSize Already-aligned size.
     * @return Bucket index (0-based).
     */
    inline sizeT getBucketIndex(sizeT alignedSize) noexcept {
        return (alignedSize / ALIGN_QUANTUM) - 1;
    }

}

/**
 * @brief Per-thread arena for metadata objects (Shapes, transitions, etc.).
 *
 * MetaArena wraps an es::Arena and adds a free-list with 128 size buckets.
 * Small allocations are cached in the free list for O(1) reuse without
 * full arena deallocation.
 *
 * Shapes are tracked via lastAllocatedShape for GC traversal.
 */
class MetaArena {
private:
    /**
     * @brief Free-list node for recycled metadata objects.
     */
    struct FreeList {
        FreeList* next; ///< Next node in the free list.
    };

    ::es::Arena* arena;        ///< Underlying bump-pointer arena.

    Shape* lastAllocatedShape; ///< Last Shape allocated (for GC traversal).

    FreeList* freeListHead[stuff::NUM_BUCKETS]; ///< Per-bucket free-list heads.

public:
    /**
     * @brief Construct a new MetaArena.
     * @param size Initial arena size in bytes.
     * @param GC Whether the GC should scan this arena (default: false).
     */
    MetaArena(sizeT size, bool GC = false);

    /**
     * @brief Destroy the MetaArena and release all memory.
     */
    ~MetaArena();

    /**
     * @brief Allocate memory from the MetaArena.
     *
     * First checks the appropriate free-list bucket. If empty, falls
     * back to the underlying arena's alloc().
     *
     * @param size Number of bytes to allocate.
     * @param alignment Byte alignment (default: std::max_align_t).
     * @return Pointer to the allocated memory, or nullptr on failure.
     */
    [[nodiscard]] void* metalloc(sizeT size, sizeT alignment = alignof(::std::max_align_t)) noexcept;

    /**
     * @brief Return memory to the MetaArena's free list.
     *
     * If the size matches a bucket, the block is added to the free list.
     * Otherwise, it is returned to the underlying arena.
     *
     * @param ptr Pointer previously returned by metalloc().
     * @param size Size in bytes (must match the original allocation).
     */
    void metarecycle(void* ptr, sizeT size) noexcept;

    /**
     * @brief Set the last allocated Shape pointer.
     * @param last Pointer to the last Shape.
     */
    inline void setLastAllocatedShape(Shape* last) {
        this->lastAllocatedShape = last;
    }

    /**
     * @brief Get the last allocated Shape pointer.
     * @return Pointer to the last Shape, or nullptr.
     */
    inline Shape* getLastAllocatedShape() {
        return this->lastAllocatedShape;
    }

    /**
     * @brief Allocate and cast memory for type T.
     * @tparam T Target type.
     * @return Pointer to the allocated memory, or nullptr on failure.
     */
    template<typename T>
    [[nodiscard]] inline T* metallocof() noexcept {
        return static_cast<T*>(metalloc(sizeof(T), alignof(T)));
    }

    /**
     * @brief Destroy and recycle an object of type T.
     *
     * Invokes T's destructor (if non-trivial) and returns the memory
     * to the MetaArena via metarecycle().
     *
     * @tparam T Object type.
     * @param ptr Pointer to the object to recycle.
     */
    template<typename T>
    inline void metarecycleof(T* ptr) noexcept {
        if (!ptr) {
#ifdef DEBUG
        ::es::raiseble::warning(
            ::es::ErrorCode::DanglingPointerAccess,
            "Invalid attempt to delete empty SPECIFIED ptr in thread meta arena (next warning is the same error)",
            "ElySquare/lowcode/meta/meta_arena.cpp",
            __LINE__ - 6
        );
#endif
            return;
        }
        if constexpr (!::std::is_trivially_destructible_v<T>) {
            ptr->~T();
        }
        metarecycle(static_cast<void*>(ptr), sizeof(T));
    }

};

}