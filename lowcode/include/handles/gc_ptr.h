// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief GC pointer — smart pointer for GC-managed objects.
 *
 * Automatically registers/deregisters with the GC root scanner
 * and supports safe dereferencing with write barriers.
 *
 * TODO: Implement GC-aware smart pointer with root registration.
 */
