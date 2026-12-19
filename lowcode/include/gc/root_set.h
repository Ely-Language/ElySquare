// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <vector>

#include "threads/special/spinlock.h"
#include "gc/object_header.h"

namespace es {

/**
 * @brief Per-thread root set for precise GC.
 */
class RootSet {
public:
    RootSet() = default;
    ~RootSet();

    RootSet(const RootSet&) = delete;
    RootSet& operator=(const RootSet&) = delete;

    sizeT addRoot(void* obj);
    void removeRoot(sizeT handle);

    template <typename Func>
    void forEach(Func&& func);

    sizeT count() const;

private:
    struct RootNode {
        void* obj = nullptr;
        sizeT next = SIZE_MAX;
        bool used = false;
    };

    RootNode* pool_ = nullptr;
    sizeT capacity_ = 0;
    sizeT count_ = 0;
    sizeT firstFree_ = SIZE_MAX;
    sizeT head_ = SIZE_MAX;
    mutable ::emstc::SpinLock mu_;

    void grow();
};

template <typename Func>
void RootSet::forEach(Func&& func) {
    std::vector<void*> snapshot;
    {
        ::es::SpinGuard g(mu_);
        snapshot.reserve(count_);
        sizeT idx = head_;
        while (idx != SIZE_MAX) {
            if (pool_[idx].used && pool_[idx].obj) {
                snapshot.push_back(pool_[idx].obj);
            }
            idx = pool_[idx].next;
        }
    }
    for (void* obj : snapshot) func(obj);
}

class RootGuard {
public:
    explicit RootGuard(void* obj);
    ~RootGuard();

    RootGuard(const RootGuard&) = delete;
    RootGuard& operator=(const RootGuard&) = delete;

private:
    RootSet* rootSet_;
    sizeT handle_;
};

}