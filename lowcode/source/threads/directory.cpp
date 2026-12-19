// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/directory.h"

#include <cstring>

#include "allocators/page_mgr.h"
#include "errors/panic.h"
#include "errors/error_codes.h"
#include "threads/context.h"

namespace emstc {

namespace {

constexpr size_t DIR_CHUNK_BYTES = 64 * 1024;

inline uint32_t hashContent(const char* p, size_t len) {
    // FNV-1a 32-bit
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint8_t>(p[i]);
        h *= 16777619u;
    }
    return h;
}

inline size_t alignUp(size_t v, size_t a) {
    return (v + a - 1) & ~(a - 1);
}

}

Directory& Directory::instance() {
    static Directory d;
    return d;
}

void Directory::init() {
    ::es::SpinGuard g(mu);
    if (initialized) return;

    for (size_t i = 0; i < BUCKET_COUNT; ++i) buckets[i] = nullptr;

    chunks = nullptr;
    initialized = true;
}

void Directory::shutdown() {
    ::es::SpinGuard g(mu);
    if (!initialized) return;

    Chunk* c = chunks;

    while (c) {
        Chunk* next = c->next;
        ::es::ESPageManager.releasePageChunk(c->base, c->size / ESL_PAGE_SIZE);
        c = next;
    }

    chunks = nullptr;
    for (size_t i = 0; i < BUCKET_COUNT; ++i) buckets[i] = nullptr;

    initialized = false;
}

char* Directory::allocBytesLocked(size_t n) {
    if (n == 0) return nullptr;
    size_t need = alignUp(n, 16);

    if (!chunks || chunks->used + need > chunks->size) {
        size_t pages = (DIR_CHUNK_BYTES + ESL_PAGE_SIZE - 1) / ESL_PAGE_SIZE;
        void* raw = ::es::ESPageManager.requestPageChunk(pages);

        if (!raw) {
            ::es::raiseble::panic(
                ::es::ErrorCode::OutOfMemory,
                "Directory: Failed to allocate chunk",
                __FILE__,
                __LINE__
            );
        }

        Chunk* c = reinterpret_cast<Chunk*>(raw);

        c->base = static_cast<uint8_t*>(raw);
        c->size = pages * ESL_PAGE_SIZE;
        c->used = alignUp(sizeof(Chunk), 16);
        c->next = chunks;

        chunks = c;
    }

    char* result = reinterpret_cast<char*>(chunks->base + chunks->used);
    chunks->used += need;

    return result;
}

Directory::Entry* Directory::allocEntryLocked(size_t len, uint32_t hash) {
    size_t contentBytes = len + 1;
    size_t total = alignUp(sizeof(Entry), 16) + alignUp(contentBytes, 16);

    char* mem = allocBytesLocked(total);
    if (!mem) return nullptr;

    Entry* e = reinterpret_cast<Entry*>(mem);

    e->thread = nullptr;
    e->len = static_cast<uint32_t>(len);
    e->hash = hash;
    e->content = mem + alignUp(sizeof(Entry), 16);
    e->next = nullptr;

    return e;
}

Directory::Entry* Directory::bucketHead(size_t idx) {
    return buckets[idx];
}

Directory::Entry* Directory::findEntryLocked(const char* content, size_t len, uint32_t hash, size_t* outBucket) {
    size_t idx = hash % BUCKET_COUNT;

    if (outBucket) *outBucket = idx;

    for (Entry* e = buckets[idx]; e; e = e->next) {
        if (e->len == len && e->hash == hash &&
            (len == 0 || std::memcmp(e->content, content, len) == 0)) {
            return e;
        }
    }

    return nullptr;
}

void Directory::registerThread(::str id, ::es::ThreadContext* t) {
    const char* content = id.cStr();
    size_t len = id.length();
    uint32_t hash = hashContent(content, len);

    ::es::SpinGuard g(mu);

    size_t bucketIdx = 0;
    Entry* e = findEntryLocked(content, len, hash, &bucketIdx);

    if (e) {
        if (e->thread != nullptr && e->thread != t) {
            ::es::raiseble::panic(
                ::es::ErrorCode::InternalError,
                "Directory::registerThread: duplicate identity",
                __FILE__,
                __LINE__
            );
        }
        e->thread = t;
        return;
    }

    e = allocEntryLocked(len, hash);
    if (!e) {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Directory::registerThread is out of memory",
            __FILE__,
            __LINE__
        );
    }

    if (len > 0) std::memcpy(e->content, content, len);

    e->content[len] = '\0';
    e->thread = t;
    e->next = buckets[bucketIdx];
    buckets[bucketIdx] = e;
}

void Directory::unregisterThread(::str id) {
    const char* content = id.cStr();
    size_t len = id.length();
    uint32_t hash = hashContent(content, len);

    ::es::SpinGuard g(mu);

    size_t bucketIdx = 0;
    Entry* e = findEntryLocked(content, len, hash, &bucketIdx);

    if (e) {
        e->thread = nullptr;
    }
}

::es::ThreadContext* Directory::lookup(const char* content, size_t len) {
    if (!content) return nullptr;
    uint32_t hash = hashContent(content, len);

    ::es::SpinGuard g(mu);

    size_t bucketIdx = 0;
    Entry* e = findEntryLocked(content, len, hash, &bucketIdx);
    if (!e) return nullptr;
    return e->thread;
}

} // namespace emstc