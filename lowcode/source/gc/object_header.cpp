// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "allocators/tlab.h"
#include "gc/object_header.h"
#include "threads/context.h"
#include "gc/gc.h"

namespace es {

void* allocObject(const TypeInfo* info, sizeT dataSize) {
    if (!info) {
        doraise(InternalError, nullptr);
    }
    if (dataSize > SIZE_MAX - OBJECT_HEADER_SIZE) {
        doraise(OutOfMemoryError, nullptr);
    }

    TLAB* tlab = ::es::getThread()->getTLAB();
    if (!tlab) {
        doraise(InternalError, nullptr);
    }

    // Trigger automatic collection before this allocation: the new object is
    // not rooted yet, so running the safepoint after alloc would sweep it.
    ::es::getGC().safePoint();

    const sizeT total = OBJECT_HEADER_SIZE + dataSize;
    void* raw = tlab->alloc(total);
    if (!raw) {
        doraise(OutOfMemoryError, nullptr);
    }

    GCHeader* gcHeader = static_cast<GCHeader*>(raw);
    new (&gcHeader->refCount) std::atomic<uint32_t>(0);
    new (&gcHeader->weakRefCount) std::atomic<uint32_t>(0);
    gcHeader->markBit = 0;
    gcHeader->ledgerPrev = nullptr;
    gcHeader->ledgerNext = nullptr;
    gcHeader->genNext = nullptr;
    gcHeader->finalizer = nullptr;

    // TypeInfo pointer sits immediately before user data.
    const TypeInfo** typeInfoPtr = reinterpret_cast<const TypeInfo**>(
        static_cast<char*>(raw) + OBJECT_HEADER_SIZE - sizeof(const TypeInfo*)
    );
    *typeInfoPtr = info;

    void* userData = static_cast<char*>(raw) + OBJECT_HEADER_SIZE;
    std::memset(userData, 0, dataSize);

    ::es::getGC().getLedger().registerObject(userData);
    ::es::getGC().trackAllocation(total, userData);

    return userData;
}

}