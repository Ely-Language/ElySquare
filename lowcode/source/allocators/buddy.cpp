// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

#include "allocators/buddy.h"

#include <algorithm>
#include <cstring>

namespace es {

uint32_t BuddyAllocator::ptrToOffset(void* ptr) {
    return static_cast<uint32_t>((uint8_t*)ptr - (uint8_t*)base);
}

BuddyAllocator::FreeBlockHeader* BuddyAllocator::offsetToPtr(uint32_t offset) {
    uint8_t* ptr = (uint8_t*)base + offset;
    return reinterpret_cast<FreeBlockHeader*>(ptr);
}

inline uint32_t BuddyAllocator::getBuddyOffset(uint32_t offset, uint8_t order) {
    return offset ^ (1U << order);
}

uint8_t BuddyAllocator::sizeToOrder(size_t size) {
    size_t totalSize = size;// + sizeof(BlockHeader);
    
    if (totalSize <= (1U << ::es::stuff::MIN_ORDER)) {
        return stuff::MIN_ORDER;
    }

    uint8_t order = static_cast<uint8_t>(::std::bit_width(totalSize - 1));

    return ::std::min(order, stuff::MAX_ORDER);
}

constexpr inline size_t BuddyAllocator::getIndexByOrder(uint8_t order) {
    return order - stuff::MIN_ORDER;
}

void BuddyAllocator::pushFreeBlock(uint32_t offset, uint8_t order) {
    const size_t idx = getIndexByOrder(order);
    uint32_t oldHeadOffset = bins[idx];
    FreeBlockHeader* block = offsetToPtr(offset);
    
    // freedom for this block!
    block->is_free = true;
    block->prev_offset = stuff::NULL_OFFSET;
    block->next_offset = oldHeadOffset;
    block->order = order;

    if (oldHeadOffset != stuff::NULL_OFFSET) [[likely]] {
        FreeBlockHeader* oldHead = offsetToPtr(oldHeadOffset);
        oldHead->prev_offset = offset;
    }

    // statistic
    bins[idx] = offset;

    activeBinsBitmap |= (1U << idx);
    return;
}

void BuddyAllocator::removeFreeBlock(uint32_t offset, uint8_t order) {
    FreeBlockHeader* block = offsetToPtr(offset);
    
    if (block->prev_offset != stuff::NULL_OFFSET) [[likely]] {
        FreeBlockHeader* prev = offsetToPtr(block->prev_offset);
        prev->next_offset = block->next_offset;
    } else {
        const size_t idx = getIndexByOrder(order);
        bins[idx] = block->next_offset;

        if (bins[idx] == stuff::NULL_OFFSET) [[unlikely]] {
            activeBinsBitmap &= ~(1U << idx);
        }
    }

    if (block->next_offset != stuff::NULL_OFFSET) [[likely]] {
        FreeBlockHeader* next = offsetToPtr(block->next_offset);
        next->prev_offset = block->prev_offset;
    }

    block->is_free = false;
    return;
}

uint32_t BuddyAllocator::splitBlock(uint32_t offset, uint8_t initialOrder, uint8_t targetOrder) {
    for (uint8_t order = initialOrder - 1; order >= targetOrder; order--) {
        auto* block = offsetToPtr(offset);
        block->order = order;
        uint32_t buddyOffset = getBuddyOffset(offset, order);
        pushFreeBlock(buddyOffset, order);
    }
    return offset;
}

void BuddyAllocator::mergeBlock(uint32_t offset, uint8_t order) {
    if (order >= stuff::MAX_ORDER) { pushFreeBlock(offset, order); return; }

    uint32_t buddyOffset = getBuddyOffset(offset, order);

    const bool IsBuddyInArena = buddyOffset < usableSize;
    
    if (IsBuddyInArena) {
        auto* buddy = offsetToPtr(buddyOffset);

        const bool isBuddyFree = buddy->is_free != 0;
        const bool hasBuddySameOrder = buddy->order == order;

        if (isBuddyFree && hasBuddySameOrder) {
            removeFreeBlock(buddyOffset, order);

            uint32_t newOffset = ::std::min(offset, buddyOffset);

            mergeBlock(newOffset, order + 1);
            return;    
        }
    }

    pushFreeBlock(offset, order);
}

// PUBLIC METHODS =====================================

BuddyAllocator::BuddyAllocator(size_t size, bool GC) {
    pages = (size + ESL_PAGE_SIZE - 1) / ESL_PAGE_SIZE;
    if (pages == 0) pages = 1;
    void* chunkptr = ::es::ESPageManager.requestPageChunk(pages);
    if (chunkptr == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Failed to allocate BuddyAllocator",
            "ElySquare/lowcode/allocators/buddy.cpp",
            __LINE__ - 7
        );
    }

    base = static_cast<uint8_t*>(chunkptr);

    for (uint8_t i = 0; i < stuff::BIN_COUNT; i++) {
        bins[i] = stuff::NULL_OFFSET;
    }

    activeBinsBitmap = 0;

    // The largest power-of-two region that fits inside the requested size.
    unsigned order = std::bit_width(pages * ESL_PAGE_SIZE) - 1;
    order = std::min<unsigned>(order, stuff::MAX_ORDER);
    order = std::max<unsigned>(order, stuff::MIN_ORDER);
    const uint8_t startOrder = static_cast<uint8_t>(order);
    usableSize = size_t(1) << startOrder;
    pushFreeBlock(0, startOrder);

    hasGCScanAccess = GC;
}

[[nodiscard]] void* BuddyAllocator::alloc(size_t size) noexcept {
    if (size == 0) return nullptr;
    if (size > (1U << stuff::MAX_ORDER) - sizeof(BlockHeader)) return nullptr;

    uint8_t targetOrder = sizeToOrder(size + sizeof(BlockHeader));
    if (targetOrder > stuff::MAX_ORDER || targetOrder < stuff::MIN_ORDER) return nullptr;

    // looking for a bin
    size_t targetIdx = getIndexByOrder(targetOrder);

    uint32_t mask = activeBinsBitmap & (~0U << targetIdx);
    if (mask == 0) return nullptr;

    uint32_t foundIdx = ::std::countr_zero(mask);
    uint32_t foundOrder = foundIdx + stuff::MIN_ORDER;

    // allocating
    uint32_t offset = bins[foundIdx];
    removeFreeBlock(offset, foundOrder);

    if (foundOrder > targetOrder) splitBlock(offset, foundOrder, targetOrder);

    auto* block = offsetToPtr(offset);
    block->is_free = false;

    return (uint8_t*)base + offset + sizeof(BlockHeader);
}

void BuddyAllocator::free(void* ptr) noexcept {
    if (ptr == nullptr) return;

    BlockHeader* header = reinterpret_cast<BlockHeader*>((uint8_t*)ptr - sizeof(BlockHeader));

    uint32_t offset = ptrToOffset(header);
    if (offset >= usableSize) return;
    if (header->is_free) return;                 // double free
    if (header->order < stuff::MIN_ORDER || header->order > stuff::MAX_ORDER) return;
    if (offset + (size_t(1) << header->order) > usableSize) return;

    // Mark as free first so that a second free of this block is detected.
    const uint8_t order = header->order;
    header->is_free = true;
    mergeBlock(offset, order);

    return;
}

BuddyAllocator::~BuddyAllocator() {
    ::es::ESPageManager.releasePageChunk(base, pages);
}

}