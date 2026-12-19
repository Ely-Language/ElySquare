// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "meta/type_info_registry.h"
#include "gc/foreign_object.h"

namespace es {

const TypeInfo ForeignObjectTypeInfo{
    "ForeignObject",
    TypeKind::Custom,
    sizeof(ForeignObject),
    alignof(ForeignObject),
    nullptr,
    0
};

TypeInfoRegistry& TypeInfoRegistry::instance() {
    static TypeInfoRegistry registry;
    return registry;
}

uint32_t TypeInfoRegistry::hashName(const char* name) {
    uint32_t h = 2166136261u;
    if (!name) return h;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(name); *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

void TypeInfoRegistry::registerType(const TypeInfo* info) {
    if (!info || !info->name) return;
    const uint32_t h = hashName(info->name);
    ::es::SpinGuard lock(mu_);
    for (Entry* e = buckets_[h % BUCKET_COUNT]; e; e = e->next) {
        if (e->hash == h) {
            // Replace with the newest registration.
            const_cast<Entry*>(e)->info = info;
            initialized_ = true;
            return;
        }
    }
    Entry* e = new Entry{h, info, buckets_[h % BUCKET_COUNT]};
    buckets_[h % BUCKET_COUNT] = e;
    initialized_ = true;
}

const TypeInfo* TypeInfoRegistry::lookup(uint32_t nameHash) const {
    ::es::SpinGuard lock(const_cast<::emstc::SpinLock&>(mu_));
    for (const Entry* e = buckets_[nameHash % BUCKET_COUNT]; e; e = e->next) {
        if (e->hash == nameHash) return e->info;
    }
    return nullptr;
}

void registerTypeInfo(const TypeInfo* info) {
    TypeInfoRegistry::instance().registerType(info);
}

}