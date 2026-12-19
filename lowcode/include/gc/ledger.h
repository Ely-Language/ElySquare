// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <vector>

#include "threads/special/spinlock.h"
#include "gc/object_header.h"

namespace es {

/**
 * @brief Per-thread ledger of all GC-managed objects.
 *
 * Intrusive doubly-linked list through GCHeader.ledgerPrev/ledgerNext.
 * Iteration takes a snapshot of the list while holding the lock, then
 * releases the lock before invoking the callback, so callbacks may
 * safely register/unregister objects.
 */
class Ledger {
public:
    Ledger() = default;
    ~Ledger();

    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;

    void registerObject(void* obj);
    void unregisterObject(void* obj);

    template <typename Func>
    void forEach(Func&& func);

    sizeT count() const;
    void* head() const;
    bool containsPointer(const void* ptr) const;

private:
    void* head_ = nullptr;
    mutable sizeT count_ = 0;
    mutable ::emstc::SpinLock mu_;
};

template <typename Func>
void Ledger::forEach(Func&& func) {
    std::vector<void*> snapshot;
    {
        ::es::SpinGuard g(mu_);
        snapshot.reserve(count_);
        for (void* current = head_; current; ) {
            snapshot.push_back(current);
            current = getGCHeader(current)->ledgerNext;
        }
    }
    for (void* obj : snapshot) {
        if (!func(obj)) break;
    }
}

}