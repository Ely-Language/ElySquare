// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include <algorithm>
#include "allocators/page_mgr.h"
#include "platform/os_mem.h"

#include <new>

namespace es {

PageManager& getPageManager() {
    static PageManager* instance = new PageManager();
    return *instance;
}

namespace {
constexpr size_t kPagesPerCage =
    static_cast<size_t>(BITMAP_WORDS) * 64ULL;
}

uint32_t PageManager::findFirstZeroBit(uint64_t word) {
    if (word == ~0ULL) return 64;
    return static_cast<uint32_t>(std::countr_zero(~word));
}

PageManager::PageManager() {
    CageSegment* segment = new (std::nothrow) CageSegment();
    if (!segment) {
        ::es::triggerPanic(
            ::es::ErrorCode::OutOfMemory,
            "Failed to allocate PageManager cage descriptor",
            __FILE__, __LINE__
        );
    }

    void* start = ::ESLowcode::reservePages(ESLM_MEMORY_CHUNK_SIZE);
    if (!start) {
        delete segment;
        ::es::triggerPanic(
            ::es::ErrorCode::OutOfMemory,
            "Failed to reserve Cage Segment",
            __FILE__, __LINE__
        );
    }
    segment->baseAddress = static_cast<uint8_t*>(start);
    segment->next = nullptr;
    // `new CageSegment()` value-initializes the bitmap to zero.
    head = segment;
    current = segment;
    totalReserved = ESLM_MEMORY_CHUNK_SIZE;
}

PageManager::CageSegment* PageManager::createNewSegmentLocked(size_t) {
    CageSegment* segment = new (std::nothrow) CageSegment();
    if (!segment) return nullptr;

    void* start = ::ESLowcode::reservePages(ESLM_MEMORY_CHUNK_SIZE);
    if (!start) {
        delete segment;
        return nullptr;
    }
    segment->baseAddress = static_cast<uint8_t*>(start);
    segment->next = nullptr;

    if (!current) {
        head = current = segment;
    } else {
        current->next = segment;
        current = segment;
    }
    totalReserved += ESLM_MEMORY_CHUNK_SIZE;
    return segment;
}

void* PageManager::requestPageChunkLocked(size_t pageCount) {
    if (pageCount == 0 || pageCount > kPagesPerCage) return nullptr;

    for (CageSegment* segment = head; segment; segment = segment->next) {
        size_t runLength = 0;
        size_t runStart = 0;

        for (size_t i = 0; i < BITMAP_WORDS; ++i) {
            const uint64_t word = segment->bitmap[i];
            if (word == ~0ULL) {
                runLength = 0;
                continue;
            }
            if (word == 0ULL) {
                if (runLength == 0) runStart = i * 64;
                runLength += 64;
                if (runLength >= pageCount) {
                    const size_t startIdx = runStart + runLength - pageCount;
                    uint8_t* target = segment->baseAddress + startIdx * ESL_PAGE_SIZE;
                    if (!::ESLowcode::commitPages(
                            target, pageCount * ESL_PAGE_SIZE,
                            PagePermissions::ReadWrite)) {
                        return nullptr;
                    }
                    for (size_t j = 0; j < pageCount; ++j) {
                        const size_t idx = startIdx + j;
                        segment->bitmap[idx / 64] |= (1ULL << (idx % 64));
                    }
                    totalCommited += pageCount * ESL_PAGE_SIZE;
                    return target;
                }
                continue;
            }

            size_t b = 0;
            while (b < 64) {
                if (((word >> b) & 1ULL) == 0) {
                    const uint64_t shifted = word >> b;
                    const size_t zeros = std::min<size_t>(
                        std::countr_zero(shifted), 64 - b);
                    if (runLength == 0) runStart = i * 64 + b;
                    runLength += zeros;
                    b += zeros;
                    if (runLength >= pageCount) {
                        const size_t startIdx = runStart + runLength - pageCount;
                        uint8_t* target =
                            segment->baseAddress + startIdx * ESL_PAGE_SIZE;
                        if (!::ESLowcode::commitPages(
                                target, pageCount * ESL_PAGE_SIZE,
                                PagePermissions::ReadWrite)) {
                            return nullptr;
                        }
                        for (size_t j = 0; j < pageCount; ++j) {
                            const size_t idx = startIdx + j;
                            segment->bitmap[idx / 64] |= (1ULL << (idx % 64));
                        }
                        totalCommited += pageCount * ESL_PAGE_SIZE;
                        return target;
                    }
                } else {
                    const uint64_t shifted = word >> b;
                    const size_t ones = std::min<size_t>(
                        std::countr_zero(~shifted), 64 - b);
                    runLength = 0;
                    b += ones;
                }
            }
        }
    }
    return nullptr;
}

void* PageManager::requestPageChunk(size_t pageCount) {
    std::lock_guard<std::recursive_mutex> lock(mu_);
    if (pageCount == 0 || pageCount > kPagesPerCage) return nullptr;

    if (void* p = requestPageChunkLocked(pageCount)) return p;

    // No existing cage had room: append a new cage and retry there.
    if (!createNewSegmentLocked(pageCount)) return nullptr;
    if (CageSegment* seg = current) {
        if (!::ESLowcode::commitPages(
                seg->baseAddress, pageCount * ESL_PAGE_SIZE,
                PagePermissions::ReadWrite)) {
            return nullptr;
        }
        for (size_t j = 0; j < pageCount; ++j) {
            seg->bitmap[j / 64] |= (1ULL << (j % 64));
        }
        totalCommited += pageCount * ESL_PAGE_SIZE;
        return seg->baseAddress;
    }
    return nullptr;
}

void PageManager::releasePageChunk(void* ptr, size_t pageCount) {
    if (!ptr || pageCount == 0 || pageCount > kPagesPerCage) return;
    std::lock_guard<std::recursive_mutex> lock(mu_);

    uint8_t* address = static_cast<uint8_t*>(ptr);
    for (CageSegment* segment = head; segment; segment = segment->next) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(segment->baseAddress);
        const uintptr_t addr = reinterpret_cast<uintptr_t>(address);
        const uintptr_t end = base + ESLM_MEMORY_CHUNK_SIZE;
        if (addr < base || addr >= end) continue;

        const uintptr_t delta = addr - base;
        if ((delta % ESL_PAGE_SIZE) != 0) return;
        const size_t startIndex = delta / ESL_PAGE_SIZE;
        if (startIndex + pageCount > kPagesPerCage) return;

        for (size_t i = 0; i < pageCount; ++i) {
            const size_t wordIndex = (startIndex + i) / 64;
            const size_t bitOffset = (startIndex + i) % 64;
            segment->bitmap[wordIndex] &= ~(1ULL << bitOffset);
        }
        ::ESLowcode::decommitPages(address, pageCount * ESL_PAGE_SIZE);
        if (totalCommited >= pageCount * ESL_PAGE_SIZE) {
            totalCommited -= pageCount * ESL_PAGE_SIZE;
        }
        return;
    }
}

PageManager::~PageManager() {
    std::lock_guard<std::recursive_mutex> lock(mu_);
    CageSegment* segment = head;
    while (segment) {
        CageSegment* next = segment->next;
        ::ESLowcode::releaseReservedPages(
            segment->baseAddress, ESLM_MEMORY_CHUNK_SIZE);
        delete segment;
        segment = next;
    }
    head = current = nullptr;
}

}