// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief Mailbox — per-thread message queue with send/receive semantics.
 *
 * Each Ely thread has a mailbox for asynchronous message passing.
 * Supports blocking receive, non-blocking tryReceive, and timeout variants.
 *
 * TODO: Implement message queue, send/receive, and blocking primitives.
 */
