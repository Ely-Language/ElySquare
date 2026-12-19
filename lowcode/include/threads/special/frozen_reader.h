// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include "meta/type_info.h"
#include "gc/visited_map.h"
#include "threads/messages/frozen.h"

namespace es {

/**
 * @brief Restores an object graph from a Frozen payload.
 * All allocations happen in the current thread's TLAB.
 */
class FrozenReader {
public:
    static void* read(const Frozen& frozen);

private:
    static void* decodeObject(const char*& in, const char* start, const char* end,
                              VisitedMap& visited, sizeT depth);
    static void decodeField(void* dstField, const FieldDescriptor& fd,
                            const char*& in, const char* start, const char* end,
                            VisitedMap& visited, sizeT depth);
};

}