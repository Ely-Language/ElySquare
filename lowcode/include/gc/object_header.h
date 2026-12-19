// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "meta/type_info.h"


namespace es {

/**
 * @brief Header prepended to every GC-managed object.
 *
 * Layout: [GCHeader][const TypeInfo*][padding][user data]
 * The TypeInfo pointer is stored immediately before the user data so
 * getTypeInfo() only has to subtract one pointer.
 */
struct alignas(std::max_align_t) GCHeader {
    std::atomic<uint32_t> refCount{0};
    std::atomic<uint32_t> weakRefCount{0};
    uint8_t markBit = 0;
    uint8_t padding[7] = {0, 0, 0, 0, 0, 0, 0};
    void* ledgerPrev = nullptr;
    void* ledgerNext = nullptr;
    void* genNext = nullptr;
    /// Optional destructor callback executed by the GC before freeing.
    void (*finalizer)(void*) = nullptr;
};

constexpr sizeT GC_HEADER_SIZE = sizeof(GCHeader);

/// Header size rounded up so user data is suitably aligned.
constexpr sizeT OBJECT_HEADER_SIZE =
    (GC_HEADER_SIZE + sizeof(const TypeInfo*) + alignof(std::max_align_t) - 1) &
    ~(alignof(std::max_align_t) - 1);

/// Allocate a GC object with header in the current thread's TLAB.
void* allocObject(const TypeInfo* info, sizeT dataSize);

/// Retrieve GCHeader from user-data pointer.
inline GCHeader* getGCHeader(void* userData) {
    if (!userData) return nullptr;
    return reinterpret_cast<GCHeader*>(
        static_cast<char*>(userData) - OBJECT_HEADER_SIZE
    );
}

/// Retrieve TypeInfo from user-data pointer.
inline const TypeInfo* getTypeInfo(const void* userData) {
    if (!userData) return nullptr;
    const TypeInfo* const* header =
        reinterpret_cast<const TypeInfo* const*>(
            static_cast<const char*>(userData) - sizeof(const TypeInfo*)
        );
    return *header;
}

inline void gcRef(void* obj) {
    if (!obj) return;
    getGCHeader(obj)->refCount.fetch_add(1, std::memory_order_relaxed);
}

/// Decrement reference count. Returns true if refCount reached 0.
inline bool gcUnref(void* obj) {
    if (!obj) return false;
    GCHeader* h = getGCHeader(obj);
    return h->refCount.fetch_sub(1, std::memory_order_acq_rel) == 1;
}

}