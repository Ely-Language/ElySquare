// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

// Meta Arena — per-thread arena for metadata objects (Shapes, transitions).
// Uses a free-list with 128 size buckets for fast allocation and recycling
// of small metadata objects without full arena deallocation.

#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

#ifdef DEBUG
#include "errors/panic.h"
#endif

#include "typing/typing.hpp"

namespace es { class Arena; }

namespace ESLowcode {

struct Shape;

/**
 * @brief Constants for MetaArena's free-list bucket system.
 */
namespace stuff {

    static constexpr sizeT ALIGN_QUANTUM = 16; ///< All allocations aligned to 16 bytes.
    static constexpr sizeT MIN_BLOCK_SIZE = ALIGN_QUANTUM; ///< Minimum allocatable size.
    static constexpr sizeT NUM_BUCKETS = 128; ///< Number of size buckets (16..2032 bytes).

    inline sizeT alignSize(sizeT size) noexcept {
        sizeT actual = (size < MIN_BLOCK_SIZE) ? MIN_BLOCK_SIZE : size;
        return (actual + ALIGN_QUANTUM - 1) & ~(ALIGN_QUANTUM - 1);
    }

    inline sizeT getBucketIndex(sizeT alignedSize) noexcept {
        return (alignedSize / ALIGN_QUANTUM) - 1;
    }

}

/**
 * @brief Per-thread arena for metadata objects (Shapes, transitions, etc.).
 *
 * MetaArena wraps an es::Arena and adds a free-list with 128 size buckets.
 * Shapes allocated through it are linked through their `nextShapeInArena`
 * / `prevShapeInArena` pointers for GC traversal.
 */
class MetaArena {
private:
    struct FreeList {
        FreeList* next;
    };

    ::es::Arena* arena;        ///< Underlying bump-pointer arena.
    Shape* lastAllocatedShape; ///< Tail of the Shape allocation chain.
    FreeList* freeListHead[stuff::NUM_BUCKETS]; ///< Per-bucket free-list heads.

public:
    /**
     * @brief Construct a new MetaArena.
     * @param size Initial arena chunk size in bytes.
     * @param GC   Whether the GC should scan this arena.
     */
    MetaArena(sizeT size = 1u << 20, bool GC = false);

    ~MetaArena();

    MetaArena(const MetaArena&) = delete;
    MetaArena& operator=(const MetaArena&) = delete;

    /**
     * @brief Allocate memory from the MetaArena.
     * @return Pointer to the allocated memory, or nullptr on failure.
     */
    [[nodiscard]] void* metalloc(
        sizeT size,
        sizeT alignment = alignof(::std::max_align_t)
    ) noexcept;

    /**
     * @brief Return memory to the MetaArena's free list.
     * @param ptr  Pointer previously returned by metalloc().
     * @param size Size in bytes (must match the original allocation).
     */
    void metarecycle(void* ptr, sizeT size) noexcept;

    inline void setLastAllocatedShape(Shape* last) { this->lastAllocatedShape = last; }
    inline Shape* getLastAllocatedShape() { return this->lastAllocatedShape; }

    template<typename T>
    [[nodiscard]] inline T* metallocof() noexcept {
        return static_cast<T*>(metalloc(sizeof(T), alignof(T)));
    }

    template<typename T>
    inline void metarecycleof(T* ptr) noexcept {
        if (!ptr) {
#ifdef DEBUG
            ::es::raiseble::warning(
                ::es::ErrorCode::DanglingPointer,
                "Invalid attempt to recycle a null pointer in MetaArena",
                __FILE__,
                __LINE__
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