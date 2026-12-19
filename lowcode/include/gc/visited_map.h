// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "typing/typing.hpp"

namespace es {

/**
 * @brief Simple open-addressing pointer map (src -> dst), used by the
 *        serializer and deep-copy traversals. Grows automatically.
 */
class VisitedMap {
public:
    struct Entry {
        const void* src = nullptr;
        void* dst = nullptr;
    };

    VisitedMap() = default;
    VisitedMap(const VisitedMap&) = delete;
    VisitedMap& operator=(const VisitedMap&) = delete;

    /// Reset the map with at least @p capacity slots (rounded to power of two).
    void init(sizeT capacity) {
        sizeT cap = 16;
        while (cap < capacity) {
            if (cap > SIZE_MAX / 2) { cap = capacity; break; }
            cap <<= 1;
        }
        capacity_ = cap;
        mask_ = cap - 1;
        entries_.assign(cap, Entry{});
        count_ = 0;
    }

    void release() {
        entries_.clear();
        entries_.shrink_to_fit();
        capacity_ = 0;
        mask_ = 0;
        count_ = 0;
    }

    void* find(const void* src) const {
        if (!src || entries_.empty()) return nullptr;
        sizeT idx = hash(src) & mask_;
        for (sizeT i = 0; i < capacity_; ++i) {
            const Entry& e = entries_[(idx + i) & mask_];
            if (e.src == nullptr) return nullptr;
            if (e.src == src) return e.dst;
        }
        return nullptr;
    }

    void insert(const void* src, void* dst) {
        if (!src) return;
        if (entries_.empty()) init(16);
        // Rehash before load factor exceeds 0.7.
        if ((count_ + 1) * 10 >= capacity_ * 7) {
            rehash(capacity_ * 2);
        }
        insertNoGrow(src, dst);
    }

    sizeT size() const { return count_; }

private:
    std::vector<Entry> entries_;
    sizeT capacity_ = 0;
    sizeT mask_ = 0;
    sizeT count_ = 0;

    static sizeT hash(const void* p) {
        uintptr_t x = reinterpret_cast<uintptr_t>(p);
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return static_cast<sizeT>(x ^ (x >> 31));
    }

    void insertNoGrow(const void* src, void* dst) {
        sizeT idx = hash(src) & mask_;
        for (sizeT i = 0; i < capacity_; ++i) {
            Entry& e = entries_[(idx + i) & mask_];
            if (e.src == nullptr) {
                e.src = src;
                e.dst = dst;
                ++count_;
                return;
            }
            if (e.src == src) {
                e.dst = dst;
                return;
            }
        }
    }

    void rehash(sizeT newCapacity) {
        if (newCapacity < 16) newCapacity = 16;
        std::vector<Entry> old = std::move(entries_);
        entries_.assign(newCapacity, Entry{});
        capacity_ = newCapacity;
        mask_ = newCapacity - 1;
        count_ = 0;
        for (const Entry& e : old) {
            if (e.src) insertNoGrow(e.src, e.dst);
        }
    }
};

}