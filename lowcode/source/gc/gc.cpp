// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "allocators/tlab.h"
#include "gc/gc.h"
#include "gc/object_header.h"
#include "threads/context.h"

#include <chrono>
#include <vector>

namespace es {

namespace {

void destroyObject(GC& gc, void* obj) {
    GCHeader* h = getGCHeader(obj);
    if (!h) return;
    gc.untrackObject(obj);
    if (h->finalizer) {
        void (*finalizer)(void*) = h->finalizer;
        h->finalizer = nullptr;
        finalizer(obj);
    }
    freeCurrentTLAB(h);
}

void freeObject(GC& gc, void* obj) {
    GCHeader* h = getGCHeader(obj);
    if (!h) return;
    // Objects with live references are roots (see mark phases), but guard
    // here as well in case a callback released/retained during a sweep.
    if (h->refCount.load(std::memory_order_relaxed) != 0) return;
    // Keep objects alive while weak references exist.
    if (h->weakRefCount.load(std::memory_order_relaxed) != 0) return;
    destroyObject(gc, obj);
}

} // namespace

void freeCurrentTLAB(void* block) {
    ThreadContext* t = ::es::getThread();
    if (t && t->getTLAB()) t->getTLAB()->free(block);
}

void gcRelease(void* obj) {
    if (!obj) return;
    GCHeader* h = getGCHeader(obj);
    if (!h) return;

    uint32_t current = h->refCount.load(std::memory_order_acquire);
    while (current != 0) {
        if (h->refCount.compare_exchange_weak(
                current, current - 1,
                std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            if (current != 1) return; // other strong references remain
            // Last reference: if weak references exist, leave the object in
            // the ledger/generations for a later GC sweep.
            if (h->weakRefCount.load(std::memory_order_relaxed) != 0) return;
            destroyObject(::es::getGC(), obj);
            return;
        }
    }
}

// ============================================================================
// Generation
// ============================================================================
void Generation::addObject(void* obj) {
    if (!obj) return;
    ::es::SpinGuard g(mu_);
    GCHeader* h = getGCHeader(obj);
    h->genNext = head_;
    head_ = obj;
    count_++;
}

void Generation::removeObject(void* obj) {
    if (!obj) return;
    ::es::SpinGuard g(mu_);
    void** prevPtr = &head_;
    void* current = head_;
    while (current) {
        GCHeader* currH = getGCHeader(current);
        if (current == obj) {
            *prevPtr = currH->genNext;
            currH->genNext = nullptr;
            if (count_ > 0) count_--;
            return;
        }
        prevPtr = &currH->genNext;
        current = currH->genNext;
    }
}

sizeT Generation::objectCount() const {
    ::es::SpinGuard g(mu_);
    return count_;
}

// ============================================================================
// GC
// ============================================================================
GC::GC() = default;

GC::~GC() {
    shutdown();
}

void GC::init() {
    allocatedSinceLastGC_ = 0;
    gcThreshold_ = 1024 * 1024;
    youngGenThreshold_ = 256 * 1024;
}

void GC::shutdown() {
    // Do not touch TLABs here: the owning ThreadContext destroys them.
}

void GC::collect(bool force) {
    if (!force && allocatedSinceLastGC_ < gcThreshold_) return;
    auto start = std::chrono::high_resolution_clock::now();
    collectYoung();
    collectOld();
    auto end = std::chrono::high_resolution_clock::now();
    stats_.totalPauseTimeNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    stats_.totalCollections++;
    allocatedSinceLastGC_ = 0;
    gcThreshold_ = ledger_.count() * 1024;
}

void GC::collectYoung() {
    auto start = std::chrono::high_resolution_clock::now();
    youngGenMarkPhase();
    youngGenSweepPhase();
    auto end = std::chrono::high_resolution_clock::now();
    stats_.totalPauseTimeNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    stats_.youngGenCollections++;
}

void GC::collectOld() {
    auto start = std::chrono::high_resolution_clock::now();
    oldGenMarkPhase();
    oldGenSweepPhase();
    auto end = std::chrono::high_resolution_clock::now();
    stats_.totalPauseTimeNs +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    stats_.oldGenCollections++;
}

void GC::safePoint() {
    if (allocatedSinceLastGC_ >= gcThreshold_) {
        collect(true);
    }
}

void GC::trackAllocation(sizeT bytes, void* obj) {
    allocatedSinceLastGC_ += bytes;
    stats_.totalAllocations++;
    youngGen_.addObject(obj);
}

void GC::promoteToOld(void* obj) {
    youngGen_.removeObject(obj);
    oldGen_.addObject(obj);
    stats_.promotedToOld++;
}

void GC::untrackObject(void* obj) {
    if (!obj) return;
    youngGen_.removeObject(obj);
    oldGen_.removeObject(obj);
    ledger_.unregisterObject(obj);
}

void GC::markPhase() {
    ledger_.forEach([](void* obj) {
        getGCHeader(obj)->markBit = 0;
        return true;
    });
    rootSet_.forEach([this](void* root) {
        markObject(root);
    });
    // Objects owned by Ptr/any keep a reference count and are roots too.
    ledger_.forEach([this](void* obj) {
        if (getGCHeader(obj)->refCount.load(std::memory_order_relaxed) != 0) {
            markObject(obj);
        }
        return true;
    });
}

void GC::sweepPhase() {
    // Snapshot via forEach; untrack mutates the ledger safely.
    ledger_.forEach([this](void* obj) {
        GCHeader* h = getGCHeader(obj);
        if (!h->markBit && h->weakRefCount.load(std::memory_order_relaxed) == 0) {
            freeObject(*this, obj);
            stats_.totalFreed++;
        }
        return true;
    });
}

void GC::markObject(void* obj) {
    if (!obj) return;

    std::vector<void*> stack;
    stack.push_back(obj);

    while (!stack.empty()) {
        void* current = stack.back();
        stack.pop_back();
        if (!current) continue;

        GCHeader* h = getGCHeader(current);
        if (!h || h->markBit) continue;
        h->markBit = 1;

        const TypeInfo* info = getTypeInfo(current);
        if (!info || !info->fields) continue;

        for (sizeT i = 0; i < info->fieldCount; ++i) {
            const FieldDescriptor& fd = info->fields[i];
            if (fd.type == TypeKind::Primitive) continue;
            if (fd.offset + sizeof(void*) > info->size) continue;

            const void* fieldValue = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(current) + fd.offset
            );
            if (fieldValue) stack.push_back(const_cast<void*>(fieldValue));
        }
    }
}

void GC::markField(const void* fieldValue, const FieldDescriptor& fd) {
    if (!fieldValue || fd.type == TypeKind::Primitive) return;
    markObject(const_cast<void*>(fieldValue));
}

void GC::youngGenMarkPhase() {
    ledger_.forEach([](void* obj) {
        getGCHeader(obj)->markBit = 0;
        return true;
    });
    rootSet_.forEach([this](void* root) {
        markObject(root);
    });
    // Objects owned by Ptr/any keep a reference count and are roots too.
    ledger_.forEach([this](void* obj) {
        if (getGCHeader(obj)->refCount.load(std::memory_order_relaxed) != 0) {
            markObject(obj);
        }
        return true;
    });
}

void GC::youngGenSweepPhase() {
    youngGen_.forEach([this](void* obj) {
        GCHeader* h = getGCHeader(obj);
        if (!h) return true;
        if (h->markBit) {
            promoteToOld(obj);
        } else if (h->weakRefCount.load(std::memory_order_relaxed) == 0) {
            freeObject(*this, obj);
            stats_.totalFreed++;
        }
        return true;
    });
}

void GC::oldGenMarkPhase() {
    ledger_.forEach([](void* obj) {
        getGCHeader(obj)->markBit = 0;
        return true;
    });
    rootSet_.forEach([this](void* root) {
        markObject(root);
    });
    // Objects owned by Ptr/any keep a reference count and are roots too.
    ledger_.forEach([this](void* obj) {
        if (getGCHeader(obj)->refCount.load(std::memory_order_relaxed) != 0) {
            markObject(obj);
        }
        return true;
    });
}

void GC::oldGenSweepPhase() {
    oldGen_.forEach([this](void* obj) {
        GCHeader* h = getGCHeader(obj);
        if (!h) return true;
        if (!h->markBit && h->weakRefCount.load(std::memory_order_relaxed) == 0) {
            freeObject(*this, obj);
            stats_.totalFreed++;
        }
        return true;
    });
}

GC& getGC() {
    if (auto* t = ::es::getThread()) {
        return t->getGC();
    }
    thread_local GC fallback;
    return fallback;
}

}