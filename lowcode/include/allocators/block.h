// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Block (Pool) allocator — fixed-size block allocation with free-list.
// Each allocator manages a single block size; allocations are O(1) via
// a linked free list. Supports optional GC scan access.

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
 * @brief Block (Pool) allocator — fixed-size block allocation with free-list.
 *
 * Each BlockAllocator manages a single block size. All blocks are the
 * same size, determined at construction. Allocations are O(1) via a
 * linked free list; frees return blocks to the list.
 *
 * Supports optional GC scan access — if enabled, the GC can traverse
 * all allocated blocks during mark phases.
 */
class BlockAllocator {
private:
    /**
     * @brief Free-block node embedded in each freed block.
     */
    struct FreeBlock {
        FreeBlock* next; ///< Next free block in the list.
    };

    void* chunk;             ///< Entire allocated region (backed by pages).
    size_t chunkSize;        ///< Total size of the chunk in bytes.
    size_t blockSize;        ///< Size of each block (constant for this allocator).
    size_t pagesCount;       ///< Number of pages backing this allocator.
    FreeBlock* freeList;     ///< Head of the doubly-linked free list.

    bool hasGCScanAccess;    ///< true if GC should scan this pool.

public:
    BlockAllocator(const BlockAllocator&) = delete;
    BlockAllocator& operator=(const BlockAllocator&) = delete;

    /**
     * @brief Construct a new BlockAllocator.
     * @param elemSize  Size of each block in bytes.
     * @param blocksCount Number of blocks to pre-allocate.
     * @param alignment Byte alignment for each block (default: std::max_align_t).
     * @param GC Whether the GC should scan this pool (default: true).
     */
    BlockAllocator(
        size_t elemSize,
        size_t blocksCount,
        size_t align = alignof(::std::max_align_t),
        bool GC = true
    );

    /**
     * @brief Destroy the BlockAllocator and release all pages.
     */
    ~BlockAllocator();

    /**
     * @brief Check if GC can scan this allocator's memory.
     * @return true if GC scan access is enabled.
     */
    inline bool hasScanAccess() { return hasGCScanAccess; }

    /**
     * @brief Allocate a block without size validation.
     *
     * Fast path — assumes the caller already knows the requested size
     * fits within blockSize. No bounds check performed.
     *
     * @return Pointer to an unallocated block, or nullptr if none available.
     */
    [[nodiscard]] void* uncheckedAlloc() noexcept;

    /**
     * @brief Allocate a block of the given size.
     *
     * If @p size == blockSize, uses uncheckedAlloc() for speed.
     * Otherwise, panics if size != blockSize.
     *
     * @param size Requested size (must equal blockSize).
     * @return Pointer to the allocated block, or nullptr on failure.
     */
    [[nodiscard]] void* alloc(size_t size) noexcept;

    /**
     * @brief Return a block to the free list.
     *
     * @param ptr Pointer previously returned by alloc().
     */
    void free(void* ptr) noexcept;

    /**
     * @brief Allocate a block sized for type T.
     * @tparam T Target type.
     * @return Pointer to the allocated block, or nullptr on failure.
     */
    template<typename T>
    [[nodiscard]] T* allocof() noexcept {
        return static_cast<T*>(alloc(sizeof(T)));
    }
};

}