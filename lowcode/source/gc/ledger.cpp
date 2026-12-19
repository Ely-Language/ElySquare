// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "gc/ledger.h"

namespace es {

Ledger::~Ledger() {
    // Objects live in TLABs owned by the ThreadContext. The TLAB releases
    // all blocks in bulk, so there is nothing to free individually here.
    head_ = nullptr;
    count_ = 0;
}

void Ledger::registerObject(void* obj) {
    if (!obj) return;
    ::es::SpinGuard g(mu_);
    GCHeader* h = getGCHeader(obj);
    h->ledgerPrev = nullptr;
    h->ledgerNext = head_;
    if (head_) {
        getGCHeader(head_)->ledgerPrev = obj;
    }
    head_ = obj;
    count_++;
}

void Ledger::unregisterObject(void* obj) {
    if (!obj) return;
    ::es::SpinGuard g(mu_);
    GCHeader* h = getGCHeader(obj);
    if (h->ledgerPrev) {
        getGCHeader(h->ledgerPrev)->ledgerNext = h->ledgerNext;
    } else if (head_ == obj) {
        head_ = h->ledgerNext;
    } else {
        return; // not registered
    }
    if (h->ledgerNext) {
        getGCHeader(h->ledgerNext)->ledgerPrev = h->ledgerPrev;
    }
    h->ledgerPrev = nullptr;
    h->ledgerNext = nullptr;
    if (count_ > 0) count_--;
}

sizeT Ledger::count() const {
    ::es::SpinGuard g(mu_);
    return count_;
}

void* Ledger::head() const {
    ::es::SpinGuard g(mu_);
    return head_;
}

bool Ledger::containsPointer(const void* ptr) const {
    if (!ptr) return false;
    const uintptr_t p = reinterpret_cast<uintptr_t>(ptr);
    ::es::SpinGuard g(mu_);
    for (void* current = head_; current; ) {
        GCHeader* h = getGCHeader(current);
        const TypeInfo* info = getTypeInfo(current);
        if (info) {
            const uintptr_t objStart = reinterpret_cast<uintptr_t>(h);
            const uintptr_t objEnd = objStart + OBJECT_HEADER_SIZE + info->size;
            if (p >= objStart && p < objEnd) return true;
        }
        current = h->ledgerNext;
    }
    return false;
}

}