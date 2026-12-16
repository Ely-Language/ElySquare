// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief Reduction queue — per-worker work-stealing queue.
 *
 * Each worker thread has a local deque for tasks. Idle workers
 * can steal tasks from other workers' queues for load balancing.
 *
 * TODO: Implement LIFO deque with work-stealing support.
 */
