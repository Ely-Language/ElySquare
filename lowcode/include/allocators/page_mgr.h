// SPDX-License-Identifier: MIT

// Page Manager — virtual memory page allocator using bitmap-based cage segments.
// Reserves large address-space chunks (cages), tracks committed pages via
// bitmaps, and serves page-chunk requests from committed segments.

#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>

#include "errors/error_codes.h"
#include "errors/panic.h"
#include "platform/atomics.h"
#include "platform/os_mem.h"

PagePermissions DEFAULT_PAGE_PERMISSION = PagePermissions::ReadWriteExecute;

#ifndef ESLM_MEMORY_CHUNK_SIZE
    #define ESLM_MEMORY_CHUNK_SIZE 8589934592ULL
#endif
#ifndef ESL_PAGE_SIZE
    #define ESL_PAGE_SIZE 4096ULL
#endif
#define CAGE_PAGES_COUNT 2097152ULL
#define BITMAP_WORDS 32768ULL

namespace es { // ElySquare main namespace

/**
 * @brief Virtual page manager using bitmap-based cage segments.
 *
 * The PageManager reserves large address-space regions (cages) via
 * reservePages(), then commits and tracks pages within them using
 * per-segment bitmaps. Each bit represents one page.
 *
 * requestPageChunk() finds contiguous free pages via bitmap scan,
 * commits them, and returns a pointer. releasePageChunk() marks
 * bits as free and decommits the pages.
 *
 * A global singleton @p ESPageManager is provided for use by Arena,
 * BuddyAllocator, BlockAllocator, and StackPool.
 */
class PageManager {
private:
    /**
     * @brief A contiguous segment of reserved address space with a page bitmap.
     */
    struct CageSegment {
        uint8_t* baseAddress;     ///< Start of the reserved segment.
        uint64_t bitmap[BITMAP_WORDS]; ///< One bit per page (0 = free, 1 = used).
        CageSegment* next;        ///< Next segment in the linked list.
    };

    CageSegment* head;           ///< Head of the segment list.
    CageSegment* current;        ///< Last segment used (for allocation hint).

    uint64_t totalReserved;      ///< Total address space reserved (bytes).
    uint64_t totalCommited;      ///< Total pages committed (bytes).
    uint64_t totalFree;          ///< Total pages free (bytes).

    /**
     * @brief Find the first zero bit in a 64-bit word.
     * @param word The word to scan.
     * @return Index of the first zero bit (0–63), or 64 if all set.
     */
    inline uint32_t findFirstZeroBit(uint64_t word);

    /**
     * @brief Allocate a new cage segment and carve out pages from it.
     * @param pageCount Number of contiguous pages needed.
     * @return Pointer to the allocated pages, or nullptr on failure.
     */
    void* createNewSegmentAndAllocate(size_t pageCount);

public:
    /**
     * @brief Construct the PageManager and create the initial cage segment.
     */
    PageManager();

    /**
     * @brief Destroy the PageManager and release all segments.
     */
    ~PageManager();

    /**
     * @brief Request a contiguous chunk of pages.
     *
     * Scans existing segments for @p pageCount contiguous free pages,
     * commits them, and marks the bits as used.
     *
     * @param pageCount Number of pages to allocate.
     * @return Pointer to the allocated pages, or nullptr if unavailable.
     */
    void* requestPageChunk(size_t pageCount);

    /**
     * @brief Release a previously allocated page chunk.
     *
     * Marks the corresponding bits as free and decommits the pages.
     *
     * @param ptr Pointer previously returned by requestPageChunk().
     * @param pageCount Number of pages to release.
     */
    void releasePageChunk(void* ptr, size_t pageCount);
};

/**
 * @brief Global singleton PageManager instance.
 *
 * Used by Arena, BuddyAllocator, BlockAllocator, and StackPool
 * as the shared virtual memory backend.
 */
inline PageManager ESPageManager;

}