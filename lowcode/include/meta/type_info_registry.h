// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>

#include "threads/special/spinlock.h"
#include "meta/type_info.h"

namespace es {

/**
 * @brief Global registry mapping type name hash → TypeInfo*.
 * Populated at startup (emstc::init) and read-only afterwards.
 * Thread-safe for lookup (lock-free after init).
 */
class TypeInfoRegistry {
public:
    static TypeInfoRegistry& instance();
    
    /// Register a TypeInfo (called from emstc::init).
    void registerType(const TypeInfo* info);
    
    /// Lookup TypeInfo by name hash. Returns nullptr if not found.
    const TypeInfo* lookup(uint32_t nameHash) const;
    
    /// Compute FNV-1a hash of a type name.
    static uint32_t hashName(const char* name);
    
private:
    TypeInfoRegistry() = default;
    
    struct Entry {
        uint32_t hash;
        const TypeInfo* info;
        Entry* next;
    };
    
    static constexpr size_t BUCKET_COUNT = 256;
    Entry* buckets_[BUCKET_COUNT] = {};
    ::emstc::SpinLock mu_;
    bool initialized_ = false;
};

/// Register a TypeInfo in the global registry (convenience wrapper).
void registerTypeInfo(const TypeInfo* info);

} // namespace es