// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include <cstddef>
#include "gc/object_header.h"
#include "gc/visited_map.h"
#include "gc/foreign_object.h"
#include "errors/errors.h"

namespace es {

/// Maximum recursion depth for deepCopy. Prevents stack overflow on
/// pathological graphs. Real cycle detection is via VisitedMap.
constexpr sizeT DEEPCOPY_MAX_DEPTH = 256;

/// Deep-copy context: carries visited map + recursion depth.
/// Lives on the stack of the caller (or inside Mailbox::send).
struct DeepCopyContext {
    VisitedMap visited;
    sizeT      depth = 0;

    void init(sizeT expectedObjects = 16) {
        const sizeT want = expectedObjects > (SIZE_MAX / 2) ? SIZE_MAX : expectedObjects * 2;
        visited.init(want < 16 ? 16 : want);
    }
    void release() {
        visited.release();
    }
};

/// Freeze: validate that the object graph is serializable.
/// Walks the graph WITHOUT copying. Returns false and sets lastError
/// if a non-serializable type is encountered (e.g., ForeignObject).
bool freeze(const void* obj, DeepCopyContext& ctx);

/// Cook: actually copy the object graph into the current thread's TLAB.
/// Assumes freeze() has already passed.
void* cook(const void* obj, DeepCopyContext& ctx);

/** Combined entry point: freeze + cook in one pass.
 * @param obj Pointer to user data of a GC object (with header).
 * @return Pointer to the copied user data (with new header), allocated in
 *         the current thread's TLAB. On error, calls doraise and returns
 *         the appropriate null value for the caller's return type.
 */
void* deepCopy(const void* obj);

} // namespace es