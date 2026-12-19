// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>

#include "threads/special/spinlock.h"
#include "strings/str.h"

namespace es {
class ThreadContext;
}

namespace emstc {


/**
 * @brief Global registry mapping Ely Thread identity (content) to ThreadContext*.
 *
 * Key is the raw content (bytes + length), NOT the str atom: atoms are
 * thread-local and cannot cross threads. Directory stores its own copy of
 * each identity's bytes.
 *
 * Lookup is O(1) average via FNV-1a hash + bucket chains.
 * Unregister leaves a tombstone (thread = nullptr) which is reused on the
 * next register with the same content.
 *
 * Thread safety: all operations take a single SpinLock (v1; sharding later).
 */
class Directory {
public:
    static constexpr size_t BUCKET_COUNT = 256;

    static Directory& instance();

    /**
     * @brief Initialize storage (chunks of PageManager).
     */
    void init();

    /**
     * @brief Release all storage back to PageManager.
     */
    void shutdown();

    /**
     * @brief Register a thread under id.
     * @pre id is not currently registered to a live thread.
     */
    void registerThread(::str id, ::es::ThreadContext* t);

    /**
     * @brief Unregister the thread under id (tombstone).
     */
    void unregisterThread(::str id);

    /**
     * @brief Look up a thread by raw content.
     * @return ThreadContext* or nullptr if not found / tombstone.
     */
    ::es::ThreadContext* lookup(const char* content, size_t len);

private:
    struct Entry {
        ::es::ThreadContext* thread;// nullptr = tombstone / free
        uint32_t       len;
        uint32_t       hash;
        char*          content;     // owned by Directory bump storage
        Entry*         next;        // bucket chain
    };

    struct Chunk {
        uint8_t* base;
        size_t   size;
        size_t   used;
        Chunk*   next;
    };

    Directory() = default;
    Directory(const Directory&)            = delete;
    Directory& operator=(const Directory&) = delete;

    Entry*  bucketHead(size_t idx);
    Entry*  findEntryLocked(const char* content, size_t len, uint32_t hash, size_t* outBucket);
    Entry*  allocEntryLocked(size_t len, uint32_t hash);
    char*   allocBytesLocked(size_t n);

    Entry*  buckets[BUCKET_COUNT] = {};
    Chunk*  chunks = nullptr;
    ::emstc::SpinLock mu;
    bool    initialized = false;
};

} // namespace es