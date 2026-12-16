// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief Cage pointer — GC-managed pointer with cage-based bounds checking.
 *
 * Wraps a raw GC pointer and validates that it points within the
 * expected memory cage before dereferencing.
 *
 * TODO: Implement cage-based pointer validation.
 */
