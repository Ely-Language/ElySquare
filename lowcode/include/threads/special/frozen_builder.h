// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>
#include <vector>

#include "meta/type_info.h"
#include "gc/visited_map.h"
#include "threads/messages/frozen.h"

namespace es {

/**
 * @brief Builds an immutable Frozen snapshot of an object graph.
 * Rejects non-serializable (TypeKind::Custom) objects.
 */
class FrozenBuilder {
public:
    static Frozen build(const void* obj);

private:
    static void encodeObject(const void* obj, std::vector<char>& out,
                             VisitedMap& visited, sizeT depth);
    static void encodeField(const void* fieldValue, const FieldDescriptor& fd,
                            std::vector<char>& out, VisitedMap& visited,
                            sizeT depth);
};

}