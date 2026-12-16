// SPDX-License-Identifier: MIT
#pragma once

#include "meta/exbox_core.h"
#include "strings/str.h"

typedef class alignas(8) str;

/**
 * @brief Generic value type — wraps a taggedValue for type-safe access.
 *
 * any is a thin wrapper around ESLowcode::taggedValue.
 * It provides a single accessor (getRaw()) and is used
 * as the universal value type throughout the Ely runtime.
 */
typedef class alignas(8) any {
private:
    ::ESLowcode::taggedValue rawValue; ///< The underlying tagged value.

public:
    /**
     * @brief Get the raw tagged value.
     * @return The underlying taggedValue.
     */
    ::ESLowcode::taggedValue getRaw() {
        return this->rawValue;
    }
};