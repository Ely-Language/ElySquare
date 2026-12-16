// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>

#include "backend/include/typing/typing.hpp"

/**
 * @brief Simple dynamic array template (work-in-progress).
 *
 * @tparam T Element type.
 */
template<typename T>
class arr {
    sizeT length; ///< Number of elements currently in the array.
};