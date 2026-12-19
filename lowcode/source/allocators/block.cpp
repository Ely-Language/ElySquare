// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

#include "allocators/block.h"

namespace es {

BlockAllocator::BlockAllocator(size_t elemSize, size_t blocksCount, size_t align, bool GC) {
    if (align == 0 || (align & (align - 1)) != 0) {
        align = alignof(::std::max_align_t);
    }
    size_t alignedSize = (elemSize + align - 1) & ~(align - 1);
    blockSize = (alignedSize < sizeof(FreeBlock)) ? sizeof(FreeBlock) : alignedSize;
    blockSize = (blockSize + align - 1) & ~(align - 1);

    if (blocksCount != 0 && blockSize > SIZE_MAX / blocksCount) {
        ::es::triggerPanic(
            ::es::ErrorCode::OutOfMemory,
            "BlockAllocator: size overflow",
            "ElySquare/lowcode/allocators/block.cpp",
            __LINE__
        );
    }
    size_t totalSize = blockSize * blocksCount;
    size_t pages = (totalSize + ESL_PAGE_SIZE - 1) / ESL_PAGE_SIZE;

    chunk = nullptr;
    pagesCount = 0;
    chunkSize = 0;
    freeList = nullptr;
    hasGCScanAccess = GC;

    if (pages == 0) {
        if (blocksCount == 0) return;
        pages = 1; // guard against zero-sized requests
    }

    void* ptr = ::es::ESPageManager.requestPageChunk(pages);
    if (!ptr) [[unlikely]] ::es::triggerPanic(
        ::es::ErrorCode::OutOfMemory,
        "ERROR ALLOCATION OF BLOCK ALLOCATOR",
        "ElySquare/lowcode/allocators/block.cpp",
        __LINE__
    );

    chunk = ptr;
    pagesCount = pages;
    chunkSize = pages * ESL_PAGE_SIZE;
    if (blocksCount == 0) return;

    freeList = static_cast<FreeBlock*>(chunk);
    FreeBlock* current = freeList;
    char* memory = static_cast<char*>(chunk);

    for (size_t i = 1; i < blocksCount; i++) {
        FreeBlock* next = reinterpret_cast<FreeBlock*>(memory + i * blockSize);
        current->next = next;
        current = next;
    }
    current->next = nullptr;
}

BlockAllocator::~BlockAllocator() {
    if (chunk) {
        ::es::ESPageManager.releasePageChunk(chunk, pagesCount);
    }
}

[[nodiscard]] void* BlockAllocator::uncheckedAlloc() noexcept {
    if (!freeList) [[unlikely]] return nullptr;
    void* ptr = freeList;
    freeList = freeList->next;
    return ptr;
}

[[nodiscard]] void* BlockAllocator::alloc(size_t size) noexcept {
    if (size > blockSize) [[unlikely]] return nullptr;
    return uncheckedAlloc();
}

void BlockAllocator::free(void* ptr) noexcept {
    if (ptr == nullptr || chunk == nullptr) [[unlikely]] return;
    if (ptr < chunk || ptr >= static_cast<char*>(chunk) + chunkSize) return;
    for (FreeBlock* p = freeList; p; p = p->next) {
        if (p == ptr) return; // double free
    }
    FreeBlock* casted = static_cast<FreeBlock*>(ptr);
    casted->next = freeList;
    freeList = casted;
    return;
}

}