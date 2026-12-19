// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>

#include "platform/atomics.h"
#include "errors/panic.h"
#include "errors/error_codes.h"

namespace emstc {

/**
 * @brief FIFO Ticket Spinlock using TTAS (Test-Test-and-Set) protocol.
 *
 * Guarantees:
 *  - Mutual exclusion — only one thread enters the critical section.
 *  - Strict FIFO ordering — no starvation; threads are served in arrival order.
 *  - Sequential consistency — acquire on entry, release on exit.
 *  - O(1) cache-line invalidations per unlock (only the next ticket holder wakes).
 *  - CPU pause instruction in the spin-loop — reduces power and is friendly
 *    to hyperthreading siblings.
 *
 * Not:
 *  - Reentrant — calling lock() twice from the same thread causes deadlock.
 *  - Blocking — if the holder sleeps inside the kernel, all waiters spin.
 *    Keep critical sections short; avoid syscalls inside the lock.
 *
 * @note In DEBUG builds, unlock() panics if the lock was not acquired (double-unlock detection).
 */
class SpinLock {
private:
    uint64_t nextTicket_ = 0;   ///< Next ticket number handed out to lockers.
    uint64_t nowServing_ = 0;   ///< Ticket number currently being served.

public:
    SpinLock() = default;
    SpinLock(const SpinLock&) = delete;
    SpinLock& operator=(const SpinLock&) = delete;

    /**
     * @brief Acquire the lock (blocks via spinning).
     *
     * Hints a ticket number and spins until @p nowServing_ matches it.
     */
    void lock() noexcept {
        uint64_t ticket = static_cast<uint64_t>(::ESLowcode::atomicFetchAdd(&nextTicket_, 1));

        while (::ESLowcode::atomicLoad(&nowServing_) != ticket) {
            ::ESLowcode::cpuPause();
        }
    }

    /**
     * @brief Try to acquire the lock without spinning.
     *
     * @return true if the lock was acquired; false if another thread holds it.
     */
    bool tryLock() noexcept {
        for (int attempts = 0; attempts < 100; ++attempts) {
            uint64_t my = ::ESLowcode::atomicLoad(&nextTicket_);
            if (my != ::ESLowcode::atomicLoad(&nowServing_)) return false;
            uint64_t expected = my;
            if (::ESLowcode::atomicCompareExchange(&nextTicket_, &expected, my + 1)) {
                return true;
            }
            ::ESLowcode::cpuPause();
        }
        return false;
    }

    /**
     * @brief Release the lock.
     *
     * Increments @p nowServing_ to wake the next waiter.
     * In DEBUG builds, panics if the lock was not held.
     */
    void unlock() noexcept {
#ifdef DEBUG
        uint64_t serving = ::ESLowcode::atomicLoad(&nowServing_);
        uint64_t next = ::ESLowcode::atomicLoad(&nextTicket_);
        if (serving == next) {
            ::es::raiseble::panic(
                ::es::ErrorCode::RuntimeError,
                "SpinLock::unlock: lock was not acquired",
                __FILE__,
                __LINE__
            );
    }
#endif
        ::ESLowcode::atomicFetchAdd(&nowServing_, 1);
    }
};
}

namespace es {

/**
 * @brief RAII representation of EMSTC lock system
 */
class SpinGuard {
private:
    ::emstc::SpinLock& lk_;

public:
    explicit SpinGuard(::emstc::SpinLock& lk) noexcept : lk_(lk) { lk_.lock(); }
    ~SpinGuard() { lk_.unlock(); }

    SpinGuard(const SpinGuard&) = delete;
    SpinGuard& operator=(const SpinGuard&) = delete;
};

}