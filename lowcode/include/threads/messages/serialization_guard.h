// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include "errors/errors.h"
#include "gc/foreign_object.h"
#include "threads/context.h"

namespace es {

// Default - serializeble
template <typename T>
inline constexpr bool is_foreign_object_v = false;

template <>
inline constexpr bool is_foreign_object_v<ForeignObject> = true;

/**
 * @brief Guard function to prevent ForeignObject from being serialized/sent.
 * Elica codegen should emit this check before `send`, `call`, or `freeze`.
 * 
 * @tparam T Type being checked.
 * @return bool Always returns true if successful, otherwise triggers doraise.
 */
template <typename T>
inline bool ensure_serializable() {
    if constexpr (is_foreign_object_v<T>) {
        // doraise requires a return value. We assume the calling
        // function returns a bool or a pointer. Here, we use nullptr as a generic fallback,
        // but in the actual Elica code generation, the appropriate return value will be substituted. 
        // For demonstration purposes, we use panic or return false, if the context allows.
        ::es::getThread()->setLastError(&NotSerializableError);
        return false;
    }
    return true;
}

} // namespace es