// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include "gc/object_header.h"

namespace es {

/// Type-erased collection hook used by TypeKind::Array / TypeKind::Dict fields.
/// `collection` points at the inline container object (arr<T>/dict<T> by value).
struct GCCollectionHooks {
    void (*trace)(const void* collection) = nullptr;
};

/// Mark the GC object stored in the pointer-sized slot at `slot`.
void gcMarkPointerSlot(const void* slot);

/// Element trace policy for inline collections.  Raw pointers to GC objects
/// are traced; owning Ptr<T>/any values are self-rooted via refcount and are
/// skipped; nested arr<T>/dict<T> specialize this trait below.
template<typename T>
struct GCCollectionElement {
    static void trace(const T&) {}
};

template<typename T>
struct GCCollectionElement<T*> {
    static void trace(T* const& slot) {
        gcMarkPointerSlot(static_cast<const void*>(&slot));
    }
};

/// Increment the reference count of a GC-managed object (user-data pointer).
inline void gcRetain(void* obj) {
    if (obj) gcRef(obj);
}

/// Decrement the reference count and destroy/free the object when it
/// reaches zero and no weak references remain.
void gcRelease(void* obj);

}