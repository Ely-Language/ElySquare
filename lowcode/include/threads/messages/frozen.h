// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>

#include "meta/type_info.h"
#include "gc/visited_map.h"

namespace es {

/**
 * @brief Serialized representation of an object graph.
 *
 * Format: [Header][Payload]. The payload is a tagged binary encoding of
 * the graph. Frozen owns its payload on the heap so it can be moved
 * between threads safely.
 */
struct Frozen {
    uint32_t typeHash = 0;      ///< FNV-1a hash of the root TypeInfo name.
    uint32_t payloadSize = 0;   ///< Size of payload in bytes.
    char* payload = nullptr;    ///< Owned heap buffer.

    Frozen() = default;
    ~Frozen();

    Frozen(const Frozen&) = delete;
    Frozen& operator=(const Frozen&) = delete;

    Frozen(Frozen&& other) noexcept;
    Frozen& operator=(Frozen&& other) noexcept;
};

}