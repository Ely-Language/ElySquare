// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "gc/root_set.h"
#include "gc/gc.h"

#include <new>

namespace es {

RootSet::~RootSet() {
    delete[] pool_;
    pool_ = nullptr;
}

void RootSet::grow() {
    const sizeT newCap = capacity_ == 0 ? 16 : capacity_ * 2;
    RootNode* newPool = new (std::nothrow) RootNode[newCap];
    if (!newPool) {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "RootSet::grow: out of memory",
            __FILE__, __LINE__
        );
    }

    if (pool_) {
        for (sizeT i = 0; i < capacity_; ++i) newPool[i] = pool_[i];
        delete[] pool_;
    }

    // Newly added nodes form the new free list; existing free nodes (if
    // any) are still linked through the copied entries, so prepend.
    for (sizeT i = newCap; i-- > capacity_; ) {
        newPool[i].obj = nullptr;
        newPool[i].used = false;
        newPool[i].next = (i + 1 < newCap) ? (i + 1) : firstFree_;
    }

    pool_ = newPool;
    firstFree_ = capacity_;
    capacity_ = newCap;
}

sizeT RootSet::addRoot(void* obj) {
    ::es::SpinGuard g(mu_);

    if (firstFree_ == SIZE_MAX) grow();

    const sizeT idx = firstFree_;
    firstFree_ = pool_[idx].next;

    pool_[idx].obj = obj;
    pool_[idx].used = true;
    pool_[idx].next = head_;
    head_ = idx;
    count_++;
    return idx;
}

void RootSet::removeRoot(sizeT handle) {
    ::es::SpinGuard g(mu_);
    if (handle >= capacity_ || !pool_[handle].used) return;

    sizeT* prevPtr = &head_;
    sizeT idx = head_;
    bool found = false;
    while (idx != SIZE_MAX) {
        if (idx == handle) {
            *prevPtr = pool_[idx].next;
            found = true;
            break;
        }
        prevPtr = &pool_[idx].next;
        idx = pool_[idx].next;
    }
    if (!found) return;

    pool_[handle].obj = nullptr;
    pool_[handle].used = false;
    pool_[handle].next = firstFree_;
    firstFree_ = handle;
    if (count_ > 0) count_--;
}

sizeT RootSet::count() const {
    ::es::SpinGuard g(mu_);
    return count_;
}

RootGuard::RootGuard(void* obj) {
    rootSet_ = &::es::getGC().getRootSet();
    handle_ = rootSet_->addRoot(obj);
}

RootGuard::~RootGuard() {
    if (rootSet_) rootSet_->removeRoot(handle_);
}

}