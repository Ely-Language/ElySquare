// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "errors/panic.h"
#include "allocators/arena.h"

#include "meta/meta_arena.h"

namespace ESLowcode {

MetaArena::MetaArena(sizeT size, bool GC) {
    ::es::Arena* created = new (std::nothrow) ::es::Arena(size, GC);
    if (!created) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Failed to create thread-local meta arena for Thread",
            __FILE__,
            __LINE__
        );
    }

    this->arena = created;
    this->lastAllocatedShape = nullptr;

    for (sizeT i = 0; i < stuff::NUM_BUCKETS; i++) {
        freeListHead[i] = nullptr;
    }
}

MetaArena::~MetaArena() {
    delete arena;
}

void* MetaArena::metalloc(sizeT size, sizeT alignment) noexcept {
    if (size == 0 || size > (SIZE_MAX - stuff::ALIGN_QUANTUM)) return nullptr;
    const sizeT actualSize = stuff::alignSize(size);
    if (actualSize < size) return nullptr; // overflow
    const sizeT bucketIdx = stuff::getBucketIndex(actualSize);

    // Cached free-list blocks are only suitable for naturally aligned
    // requests (<= 16 bytes); larger alignments must come from the arena.
    if (alignment <= stuff::ALIGN_QUANTUM &&
        bucketIdx < stuff::NUM_BUCKETS &&
        freeListHead[bucketIdx] != nullptr) {
        FreeList* node = freeListHead[bucketIdx];
        freeListHead[bucketIdx] = node->next;
        return static_cast<void*>(node);
    }

    return arena->alloc(actualSize, alignment);
}

void MetaArena::metarecycle(void* ptr, sizeT size) noexcept {
    if (!ptr) {
#ifdef DEBUG
        ::es::raiseble::warning(
            ::es::ErrorCode::DanglingPointer,
            "Invalid attempt to recycle a null pointer in thread meta arena",
            __FILE__,
            __LINE__
        );
#endif
        return;
    }

    if (size > (SIZE_MAX - stuff::ALIGN_QUANTUM)) return;
    const sizeT actualSize = stuff::alignSize(size);
    const sizeT bucketIdx = stuff::getBucketIndex(actualSize);

    if (bucketIdx >= stuff::NUM_BUCKETS) {
        // The underlying arena only supports bulk reclamation.
        return;
    }

    for (FreeList* n = freeListHead[bucketIdx]; n; n = n->next) {
        if (n == ptr) [[unlikely]] {
#ifdef DEBUG
            ::es::raiseble::panic(
                ::es::ErrorCode::InternalError,
                "metarecycle: double free detected",
                __FILE__, __LINE__
            );
#else
            return; // double free: ignore safely in release builds
#endif
        }
    }

    FreeList* node = static_cast<FreeList*>(ptr);
    node->next = freeListHead[bucketIdx];
    freeListHead[bucketIdx] = node;
}

}