#include "threads/workers/worker_context.h"
#include "threads/context.h"
#include "platform/futex.h"

namespace emstc {

void WorkerContext::park() {
    for (;;) {
        if (!runqueue.empty()) return;

        // Try to transition 0 -> 1 (running -> parked).
        uint64_t expected = 0;
        if (!::ESLowcode::atomicCompareExchange(&parkWord, &expected, 1)) {
            continue;
        }

        // We set parkWord_ = 1. Re-check runqueue in case a waker pushed
        // before seeing parkWord_ == 1 (missed-wakeup prevention).
        if (!runqueue.empty()) {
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