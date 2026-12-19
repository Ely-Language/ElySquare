// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

#include "allocators/arena.h"

#include <new>

namespace es {

inline void Arena::expandByNewChunk(size_t size) {
    Chunk* chunk = new (std::nothrow) Chunk(size);
    if (!chunk || !chunk->data) {
        delete chunk;
        return;
    }
    if (current) {
        current->next = chunk;
    } else {
        head = chunk;
    }
    current = chunk;
}

inline void Arena::clearChunks() {
    Chunk* chunk = head;
    while (chunk != nullptr) {
        Chunk* nextchunk = chunk->next;
        delete chunk;
        chunk = nextchunk;
    }
    head = nullptr;
    current = nullptr;
}

Arena::Arena(size_t defaultChunkSize, bool GC) {
    Chunk* chunk = new (std::nothrow) Chunk(defaultChunkSize);
    if (!chunk || !chunk->data) {
        delete chunk;
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Arena: failed to create initial chunk",
            __FILE__, __LINE__
        );
    }
    head = chunk;
    current = chunk;
    defaultSize = defaultChunkSize ? defaultChunkSize : ESL_PAGE_SIZE;
    hasGCScanAccess = GC;
}

Arena::~Arena() {
    clearChunks();
}

void* Arena::alloc(size_t bytes, size_t alignment) noexcept {
    if (bytes == 0) return nullptr;
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) return nullptr;
    if (bytes > SIZE_MAX - alignment) return nullptr;

    if (!current) return nullptr;

    Chunk* chunk = current;
    size_t alignedOffset = alignForward(chunk->offset, alignment);

    if (alignedOffset > chunk->capacity ||
        alignedOffset + bytes > chunk->capacity) [[unlikely]] {
        // Prefer a fresh chunk owned by this arena (the common path).
        const size_t needed = bytes + alignment;
        const size_t nextChunkSize = (needed <= defaultSize) ? defaultSize : needed;
        Chunk* newchunk = new (std::nothrow) Chunk(nextChunkSize);
        if (!newchunk || !newchunk->data) {
            delete newchunk;
            return nullptr;
        }
        chunk->next = newchunk;
        current = newchunk;
        chunk = newchunk;
        alignedOffset = alignForward(chunk->offset, alignment);
        if (alignedOffset > chunk->capacity ||
            alignedOffset + bytes > chunk->capacity) {
            return nullptr;
        }
    }

    void* result = chunk->data + alignedOffset;
    chunk->offset = alignedOffset + bytes;
    return result;
}

void Arena::popToMarker(Marker marker) noexcept {
    if (!marker.chunk) [[unlikely]] return;

    Chunk* toDelete = marker.chunk->next;
    marker.chunk->next = nullptr;

    while (toDelete != nullptr) {
        Chunk* next = toDelete->next;
        delete toDelete;
        toDelete = next;
    }

    current = marker.chunk;
    current->offset = marker.offset;
}

void Arena::clear() noexcept {
    clearChunks();
    Chunk* chunk = new (std::nothrow) Chunk(defaultSize);
    if (!chunk || !chunk->data) {
        delete chunk;
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Arena::clear: failed to allocate chunk",
            __FILE__, __LINE__
        );
    }
    head = chunk;
    current = chunk;
}

}