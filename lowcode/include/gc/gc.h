// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>
#include <atomic>
#include <vector>

#include "threads/special/spinlock.h"
#include "meta/type_info.h"
#include "gc/object_header.h"
#include "gc/ledger.h"
#include "gc/root_set.h"
#include "typing/typing.hpp"

namespace es {

class ThreadContext;

/**
 * @brief One of the two GC generations (young / old).
 * Links are stored in GCHeader::genNext, separate from the ledger links.
 */
class Generation {
public:
    enum class Type { Young, Old };

    explicit Generation(Type type) : type_(type) {}
    ~Generation() = default;

    void addObject(void* obj);
    void removeObject(void* obj);

    template <typename Func>
    void forEach(Func&& func);

    sizeT objectCount() const;
    Type type() const { return type_; }

private:
    Type type_;
    void* head_ = nullptr;
    sizeT count_ = 0;
    mutable ::emstc::SpinLock mu_;
};

template <typename Func>
void Generation::forEach(Func&& func) {
    std::vector<void*> snapshot;
    {
        ::es::SpinGuard g(mu_);
        snapshot.reserve(count_);
        for (void* current = head_; current; current = getGCHeader(current)->genNext) {
            snapshot.push_back(current);
        }
    }
    for (void* obj : snapshot) {
        if (!func(obj)) break;
    }
}

/**
 * @brief Weak reference to a GC object. The GC keeps an object with live
 *        weak references from being reclaimed, so the header stays valid.
 */
template <typename T>
class WeakRef {
public:
    WeakRef() = default;
    explicit WeakRef(T* obj) : data_(obj) {
        if (data_) getGCHeader(data_)->weakRefCount.fetch_add(1, std::memory_order_relaxed);
    }
    ~WeakRef() {
        if (data_) getGCHeader(data_)->weakRefCount.fetch_sub(1, std::memory_order_relaxed);
    }
    WeakRef(const WeakRef& other) : data_(other.data_) {
        if (data_) getGCHeader(data_)->weakRefCount.fetch_add(1, std::memory_order_relaxed);
    }
    WeakRef& operator=(const WeakRef& other) {
        if (this != &other) {
            if (data_) getGCHeader(data_)->weakRefCount.fetch_sub(1, std::memory_order_relaxed);
            data_ = other.data_;
            if (data_) getGCHeader(data_)->weakRefCount.fetch_add(1, std::memory_order_relaxed);
        }
        return *this;
    }

    T* lock() const {
        if (!data_) return nullptr;
        return getGCHeader(data_)->markBit ? data_ : nullptr;
    }
    bool expired() const {
        return !data_ || !getGCHeader(data_)->markBit;
    }

private:
    T* data_ = nullptr;
};

struct GCStats {
    sizeT totalAllocations = 0;
    sizeT totalFreed = 0;
    sizeT totalCollections = 0;
    sizeT youngGenCollections = 0;
    sizeT oldGenCollections = 0;
    sizeT totalPauseTimeNs = 0;
    sizeT promotedToOld = 0;
};

class GC {
public:
    GC();
    ~GC();

    GC(const GC&) = delete;
    GC& operator=(const GC&) = delete;

    void init();
    void shutdown();

    void collect(bool force = false);
    void collectYoung();
    void collectOld();
    void safePoint();

    /// Public marking entry used by inline collection hooks.
    void markExternal(void* obj);

    Ledger& getLedger() { return ledger_; }
    RootSet& getRootSet() { return rootSet_; }
    Generation& getYoungGen() { return youngGen_; }
    Generation& getOldGen() { return oldGen_; }

    void trackAllocation(sizeT bytes, void* obj);
    void promoteToOld(void* obj);
    /// Remove an object from the ledger and its generation without freeing.
    void untrackObject(void* obj);

    const GCStats& getStats() const { return stats_; }
    sizeT allocatedSinceLastGC() const { return allocatedSinceLastGC_; }
    sizeT gcThreshold() const { return gcThreshold_; }

private:
    Ledger ledger_;
    RootSet rootSet_;
    Generation youngGen_{Generation::Type::Young};
    Generation oldGen_{Generation::Type::Old};

    sizeT allocatedSinceLastGC_ = 0;
    sizeT gcThreshold_ = 1024 * 1024;
    sizeT youngGenThreshold_ = 256 * 1024;
    bool collecting_ = false;

    GCStats stats_;

    void markPhase();
    void sweepPhase();
    void markObject(void* obj);
    void markField(const void* fieldValue, const FieldDescriptor& fd);
    void sweepGenerations();

    void youngGenMarkPhase();
    void youngGenSweepPhase();
    void oldGenMarkPhase();
    void oldGenSweepPhase();
};

/// Write barrier: if the destination is marked, mark the source as well.
inline void gcWriteBarrierObj(void* dstObj, void* srcObj) {
    if (!srcObj || !dstObj) return;
    GCHeader* dstHeader = getGCHeader(dstObj);
    GCHeader* srcHeader = getGCHeader(srcObj);
    if (dstHeader && dstHeader->markBit && srcHeader && !srcHeader->markBit) {
        srcHeader->markBit = 1;
    }
}

inline void gcWriteBarrier(void* dstObj, void* srcObj) {
    gcWriteBarrierObj(dstObj, srcObj);
}

GC& getGC();

/// Return a block to the current thread's TLAB, if there is one.
void freeCurrentTLAB(void* block);

}