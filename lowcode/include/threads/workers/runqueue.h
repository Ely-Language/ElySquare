// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>
#include <cstddef>

#include "threads/special/spinlock.h"

namespace es {
class ThreadContext;
}

namespace emstc {


/**
 * @brief Per-worker runqueue of Ready Ely Threads.
 *
 * Thread-safe MPSC queue (multiple producers, single consumer — the owner
 * worker). Implemented as an intrusive singly-linked list: each ThreadContext
 * provides its own `runqueueNext` node, so no allocations happen on push.
 *
 * FIFO order. Pop removes from the head; push appends to the tail.
 *
 * Thread safety:
 *  - push() may be called from any thread (spawn, wake of a parked thread).
 *  - pop() is intended for the owner worker only, but is lock-protected
 *    for safety.
 *  - empty() is lock-protected.
 */
class RunQueue {
private:
    ::es::ThreadContext* _head = nullptr;
    ::es::ThreadContext* _tail = nullptr;
    size_t _count = 0;
    mutable SpinLock _mu;

public:
    RunQueue() = default;
    RunQueue(const RunQueue&)            = delete;
    RunQueue& operator=(const RunQueue&) = delete;

    /**
     * @brief Append a Ready thread to the tail of the queue.
     *
     * @pre t != nullptr, t->getState() == ThreadState::Ready (not enforced).
     * @note Sets t->runqueueNext internally.
     */
    void push(::es::ThreadContext* t);

    /**
     * @brief Remove and return the thread at the head of the queue.
     * @return The popped thread, or nullptr if the queue is empty.
     */
    ::es::ThreadContext* pop();

    /**
     * @brief Check whether the queue has no elements.
     */
    bool empty() const;

    /**
     * @brief Number of threads currently in the queue.
     */
    size_t size() const;
};

}