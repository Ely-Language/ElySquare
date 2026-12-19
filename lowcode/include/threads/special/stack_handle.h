// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>

#include "typing/typing.hpp"

namespace emstc {

/// Value handle for one stack block acquired from StackPool.
struct StackHandle {
    void* base;
    sizeT size;
};

}