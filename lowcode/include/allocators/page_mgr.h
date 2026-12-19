// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>

#include "errors/error_codes.h"
#include "errors/panic.h"

#ifndef ESLM_MEMORY_CHUNK_SIZE
    #define ESLM_MEMORY_CHUNK_SIZE 8589934592ULL
#endif
#ifndef ESL_PAGE_SIZE
    #define ESL_PAGE_SIZE 4096ULL
#endif
#define CAGE_PAGES_COUNT 2097152ULL
#define BITMAP_WORDS 32768ULL

namespace es {

/**
 * @brief Virtual page manager using bitmap-based cage segments.
 *
 * Reserves large address ranges (cages) and commits/releases pages inside
 * them. All public operations are thread-safe.
 */
class PageManager {
private:
    struct CageSegment {
        uint8_t* baseAddress = nullptr;
        uint64_t bitmap[BITMAP_WORDS] = {};
        CageSegment* next = nullptr;
    };

    CageSegment* head = nullptr;
    CageSegment* current = nullptr;

    uint64_t totalReserved = 0;
    uint64_t totalCommited = 0;
    uint64_t totalFree = 0;

    std::recursive_mutex mu_;

    CageSegment* createNewSegmentLocked(size_t pageCount);
    void* requestPageChunkLocked(size_t pageCount);
    static uint32_t findFirstZeroBit(uint64_t word);

public:
    PageManager();
    ~PageManager();

    PageManager(const PageManager&) = delete;
    PageManager& operator=(const PageManager&) = delete;

    /// Request a contiguous run of committed pages. Returns nullptr on failure.
    void* requestPageChunk(size_t pageCount);

    /// Release a previously requested chunk.
    void releasePageChunk(void* ptr, size_t pageCount);
};

/// Global process-wide page manager.
PageManager& getPageManager();
inline PageManager& ESPageManager = getPageManager();

}