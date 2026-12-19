// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>

#include "threads/workers/runqueue.h"
#include "platform/atomics.h"
#include "threads/workers/worker_pool.h"

namespace es {
class ThreadContext;
}

namespace emstc {
static constexpr size_t REDUCTIONS_BUDGET = 4000;

/**
 * @brief Context of a worker (native OS thread from the pool).
 *
 * A worker hosts many Ely Threads (ThreadContext). It runs a loop that
 * pops Ready threads from its runqueue, switches into them, and handles
 * their state on yield.
 *
 * Owns:
 *  - runqueue: threads Ready to run on this worker
 *  - budget:   reductions remaining for the current thread slice
 *  - park:     futex word for idle sleep
 *
 * Does NOT own the threads it hosts (they own themselves; lifecycle managed
 * by WorkerPool::spawn/stop).
 */
class WorkerContext {
private:
    uint32_t id = 0;                        ///< Worker index (0..N-1).
    ::es::ThreadContext* current = nullptr;///< Thread currently running, or nullptr.
    RunQueue runqueue;                      ///< Ready threads queued for this worker.
    int32_t budget = 0;                     ///< Remaining reductions in current slice.

    // Park state for futex. 1 = parked, 0 = running.
    uint64_t parkWord = 0;
    // Shutdown flag. 0 = running, 1 = shutdown requested.
    uint64_t shutdown = 0;

public:
    WorkerContext() = default;
    WorkerContext(const WorkerContext&) = delete;
    WorkerContext& operator=(const WorkerContext&) = delete;

    uint32_t getId() const { return id; }
    void setId(uint32_t newId) { id = newId; }

    ::es::ThreadContext* getCurrent() const { return current; }
    void setCurrent(::es::ThreadContext* t) { current = t; }

    RunQueue& getRunQueue() { return runqueue; }
    const RunQueue& getRunQueue() const { return runqueue; }

    /**
     * @brief Consume one reduction. Returns true if the budget is exhausted
     *        (caller must yield).
     */
    bool consumeReduction() noexcept {
        return --budget <= 0;
    }

    /**
     * @brief Reset the reductions budget for a fresh thread slice.
     */
    void resetBudget() noexcept {
        budget = REDUCTIONS_BUDGET;
    }

    int32_t getBudget() const noexcept { return budget; }

    // park / wake

    /**
     * @brief Sleep until the runqueue is non-empty or shutdown is requested.
     *
     * Uses the double-check pattern to avoid missed wakeups:
     *   1. Check runqueue; if non-empty, return.
     *   2. Set parkWord_ = 1.
     *   3. Re-check runqueue; if non-empty, clear parkWord_ and return.
     *   4. futexWait(parkWord_ == 1).
     *
     * A waker must push to the runqueue first, then set parkWord_ = 0 and
     * futexWake if it was 1.
     */
    void park();

    /**
     * @brief Wake this worker from park (if parked).
     *
     * Safe to call from any thread. No-op if the worker is not parked.
     */
    void wake();

    // lifecycle

    bool isShutdown() const noexcept {
        return ::ESLowcode::atomicLoad(const_cast<uint64_t*>(&shutdown)) != 0;
    }

    void requestShutdown() noexcept {
        ::ESLowcode::atomicStore(&shutdown, 1);
    }
};

/**
 * @brief Get the current worker (OS thread) on which this code runs.
 * @return Pointer to the current WorkerContext, or nullptr if not on a worker.
 */
inline WorkerContext* getWorker() { return g_worker; }

}