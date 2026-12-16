// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief Finalizer — deferred cleanup callback for GC-collected objects.
 *
 * Registers a cleanup function that runs after an object is determined
 * to be unreachable during the GC mark-sweep phase.
 *
 * TODO: Implement finalizer queue and post-sweep execution.
 */
