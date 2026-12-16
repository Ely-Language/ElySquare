// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief GC Engine — mark-sweep garbage collector implementation.
 *
 * Manages object allocation, marking, sweeping, and compaction.
 * Coordinates with write barriers, finalizers, and root scanners
 * to maintain heap consistency.
 *
 * TODO: Implement full mark-sweep GC engine.
 */
