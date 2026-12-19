// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Buddy allocator — hierarchical power-of-two memory allocator.
#pragma once

#include <bit>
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

class TLAB;

/**
 * @brief Constants for the buddy allocator's order range and bin layout.
 */
namespace stuff {
    constexpr uint8_t MIN_ORDER   = 5;  ///< Minimum order — 2^5 = 32 bytes.
    constexpr uint8_t MAX_ORDER   = 22; ///< Maximum order — 2^22 = 4 MiB.
    constexpr uint8_t BIN_COUNT   = MAX_ORDER - MIN_ORDER + 1; ///< Number of free-list bins.
    constexpr uint32_t NULL_OFFSET = 0xFFFFFFFF; ///< Sentinel for "null" offset.
}

/**
 * @brief Buddy allocator — hierarchical power-of-two memory allocator.
 *
 * Divides its memory pool into bins indexed by order (power of two).
 * On allocation, finds the smallest bin that fits, splits larger blocks
 * recursively, and links free blocks per-bin via a free-list.
 * On free, merges adjacent buddy blocks to form larger free blocks.
 *
 * This is the main allocator used by EMSTC for object allocation.
 *
 * @note Supports optional GC scan access via @p hasGCScanAccess flag.
 */
class BuddyAllocator {
private:
    /**
     * @brief Header prepended to every block (allocated or free).
     *
     * Layout: 7-bit order (0–127) + 1-bit free flag = 1 byte total.
     */
    struct alignas(::std::max_align_t) BlockHeader {
        uint8_t order : 7;   ///< Log2(block_size) — power-of-two order.
        uint8_t is_free : 1; ///< true if this block is on the free list.
    };

    /**
     * @brief Extended header for free blocks — contains free-list links.
     *
     * Adds next_offset and prev_offset (relative to base) for doubly-linked
     * free-list traversal within each bin.
     */
    struct FreeBlockHeader : BlockHeader {
        uint32_t next_offset; ///< Offset to the next free block in the same bin.
        uint32_t prev_offset; ///< Offset to the previous free block in the same bin.
    };

    void* base;                        ///< Start address of the entire pool.
    size_t pages;                      ///< Pool size in pages.
    size_t usableSize;                ///< Usable power-of-two block region size.
    uint32_t bins[::es::stuff::BIN_COUNT]; ///< Head offsets for each bin's free list.
    uint32_t activeBinsBitmap;         ///< Bitmap of bins that currently have free blocks.

    bool hasGCScanAccess;              ///< true if GC should scan this pool.

    /**
     * @brief Convert a pointer to a pool-relative offset.
     * @param ptr Pointer within the pool.
     * @return Offset from base.
     */
    uint32_t ptrToOffset(void* ptr);

    /**
     * @brief Convert a pool-relative offset to a pointer.
     * @param offset Offset from base.
     * @return Pointer within the pool.
     */
    FreeBlockHeader* offsetToPtr(uint32_t offset);

    /**
     * @brief Compute the buddy block's offset for a given block.
     * @param offset Offset of the original block.
     * @param order  Order of the block.
     * @return Offset of the buddy block.
     */
    inline uint32_t getBuddyOffset(uint32_t offset, uint8_t order);

    /**
     * @brief Convert a requested size to the smallest fitting order.
     * @param size Requested allocation size.
     * @return Order value (power of two).
     */
    uint8_t sizeToOrder(size_t size);

    /**
     * @brief Return the bin index for a given order.
     * @param order Order value.
     * @return Index into the bins array.
     */
    constexpr inline size_t getIndexByOrder(uint8_t order);

    /**
     * @brief Insert a free block into its bin's free list.
     * @param offset Offset of the free block.
     * @param order  Order of the free block.
     */
    void pushFreeBlock(uint32_t offset, uint8_t order);

    /**
     * @brief Remove a free block from its bin's free list.
     * @param offset Offset of the block to remove.
     * @param order  Order of the block.
     */
    void removeFreeBlock(uint32_t offset, uint8_t order);

    /**
     * @brief Split a block into two equal-sized buddies.
     * @param offset        Offset of the block to split.
     * @param initialOrder  Current order of the block.
     * @param targetOrder   Desired order of each half.
     * @return Offset of one of the resulting halves.
     */
    uint32_t splitBlock(uint32_t offset, uint8_t initialOrder, uint8_t targetOrder);

    /**
     * @brief Merge a block with its buddy (if the buddy is also free).
     * @param offset Offset of the block to merge.
     * @param order  Order of the block.
     */
    void mergeBlock(uint32_t offset, uint8_t order);

    friend class ::es::TLAB;

public:

    BuddyAllocator(const BuddyAllocator&) = delete;
    BuddyAllocator& operator=(const BuddyAllocator&) = delete;

    /**
     * @brief Construct a new BuddyAllocator.
     * @param size  Total pool size (in bytes). Must be page-aligned.
     * @param GC    Whether the GC should scan this pool (default: true).
     */
    BuddyAllocator(
        size_t size,
        bool GC = true
    );

    /**
     * @brief Destroy the BuddyAllocator and release all pages.
     */
    ~BuddyAllocator();

    /**
     * @brief Check if GC can scan this allocator's memory.
     * @return true if GC scan access is enabled.
     */
    inline bool hasScanAccess() { return hasGCScanAccess; }

    /**
     * @brief Allocate a block of the given size.
     *
     * Finds the smallest fitting order, splits if necessary, and removes
     * the block from the free list.
     *
     * @param size Requested allocation size in bytes.
     * @return Pointer to the allocated block, or nullptr on failure.
     */
    [[nodiscard]] void* alloc(size_t size) noexcept;

    /**
     * @brief Free a previously allocated block.
     *
     * Marks the block as free and attempts to merge with its buddy.
     * Merging cascades upward if buddies are also free.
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
        return alloc(sizeof(T));
    }

    /**
     * @brief Return the base address of the pool.
     * @return Pointer to the start of the pool.
     */
    uint8_t* baseAddr() const noexcept {
        return static_cast<uint8_t*>(base);
    }

    /**
     * @brief Return the total pool size in bytes.
     * @return Pool size in bytes.
     */
    size_t sizeBytes() const noexcept {
        return pages * ESL_PAGE_SIZE;
    }
};

}