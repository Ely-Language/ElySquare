// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief Write barrier — intercepts pointer stores to maintain GC invariants.
 *
 * Called whenever a GC-managed pointer is written to. Ensures that
 * remembered sets are updated for generational GC or that concurrent
 * mark sets are maintained for concurrent collectors.
 *
 * TODO: Implement write barrier for the target GC algorithm.
 */
