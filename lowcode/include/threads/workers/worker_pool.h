// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>

#include "platform/os_thread.h"

namespace emstc {

class WorkerContext;

/**
 * @brief Pool of native worker threads hosting Ely Threads.
 *
 * Manages N native OS threads, each running workerLoop().
 * Storage for workers and their slots is carved from a single PageManager
 * chunk (no heap allocations).
 */
class WorkerPool {
private:
    WorkerPool() = default;
    public:
    ~WorkerPool();
private:
    
    WorkerPool& operator=(const WorkerPool&) = delete;

    struct WorkerSlot {
        WorkerContext* worker;
        ::ESLowcode::OsThreadStart start;
        ::ESLowcode::OsThreadHandle handle;
    };

    WorkerSlot* slots_     = nullptr;  ///< Carved from a PageManager chunk.
    size_t      slotPages_ = 0;        ///< Pages requested for slots_ + workers.
    size_t      count_     = 0;
    uint32_t    nextRR_    = 0;

public:
    static WorkerPool& instance();

    /**
     * @brief Create N native worker threads, each running workerLoop().
     * @param workerCount Number of workers (0 = hardware concurrency).
     */
    void init(size_t workerCount);

    /**
     * @brief Request shutdown, wake parked workers, join native threads,
     *        destroy workers, release storage.
     */
    void shutdown();

    size_t size() const { return count_; }
    WorkerContext* get(uint32_t id);
    WorkerContext* pickRoundRobin();
};

/// Thread-local current worker (nullptr outside workers).
extern thread_local WorkerContext* g_worker;

/// Runs on each native thread; returns only on shutdown.
void workerLoop(WorkerContext* self);

}