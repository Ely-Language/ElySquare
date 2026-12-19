// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include "gc/object_header.h"

namespace es {

/// Increment the reference count of a GC-managed object (user-data pointer).
inline void gcRetain(void* obj) {
    if (obj) gcRef(obj);
}

/// Decrement the reference count and destroy/free the object when it
/// reaches zero and no weak references remain.
void gcRelease(void* obj);

}