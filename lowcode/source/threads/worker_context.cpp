// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/workers/worker_context.h"
#include "threads/context.h"
#include "platform/futex.h"

namespace emstc {

void WorkerContext::park() {
    for (;;) {
        if (!runqueue.empty() || isShutdown()) return;

        // Transition 0 -> 1 (running -> parked).
        uint64_t expected = 0;
        if (!::ESLowcode::atomicCompareExchange(&parkWord, &expected, 1)) {
            continue;
        }

        // Re-check after publishing the parked state to avoid a missed wakeup.
        if (!runqueue.empty() || isShutdown()) {
            uint64_t exp1 = 1;
            ::ESLowcode::atomicCompareExchange(&parkWord, &exp1, 0);
            return;
        }

        ::ESLowcode::futexWait32(
            reinterpret_cast<uint32_t*>(&parkWord),
            1
        );
    }
}

void WorkerContext::wake() {
    if (::ESLowcode::atomicLoad(&parkWord) != 1) return;

    uint64_t expected = 1;
    if (::ESLowcode::atomicCompareExchange(&parkWord, &expected, 0)) {
        ::ESLowcode::futexWakeOne32(
            reinterpret_cast<uint32_t*>(&parkWord)
        );
    }
}

}