// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>

#include "typing/typing.hpp"

namespace es {
namespace stuff {
const constexpr sizeT CHUNK_SIZE = 16;
}

template<typename T, sizeT chunkSize = ::es::stuff::CHUNK_SIZE>
class arr;
}