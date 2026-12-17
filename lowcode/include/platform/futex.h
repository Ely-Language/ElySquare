// SPDX-License-Identifier: MIT
#pragma once

#if defined(_WIN32) || defined(_WIN64)
    #ifndef ESL_OS_WINDOWS
    #define ESL_OS_WINDOWS
    #endif
    #include <windows.h>
    #include <synchapi.h>
#else
    #ifdef ESL_OS_LINUX
    #define ESL_OS_LINUX
    #endif
    #include <linux/futex.h>
    #include <sys/syscall.h>
    #include <unistd.h>
    #include <climits>
#endif

#include <cstdint>

namespace ESLowcode {

/**
 * @brief Suspends the current thread until *addr != expected.
 *
 * Returns immediately if *addr != expected on entry.
 * May return spuriously — caller must re-check the condition in a loop.
 *
 * @param addr     Pointer to a 32-bit atomic word.
 * @param expected Expected value; if *addr differs, does not sleep.
 */
void futexWait32(uint32_t* addr, uint32_t expected) {
#ifdef ESL_OS_WINDOWS
    WaitOnAddress(addr, &expected, sizeof(uint32_t), INFINITE);
#endif
#ifdef ESL_OS_LINUX
    syscall(SYS_futex, addr, FUTEX_WAIT_PRIVATE, expected, nullptr, nullptr, 0);
#endif
}

/**
 * @brief Wakes one thread currently waiting on addr (if any).
 */
void futexWakeOne32(uint32_t* addr) {
#ifdef ESL_OS_WINDOWS
    WakeByAddressSingle(addr);
#endif
#ifdef ESL_OS_LINUX
    syscall(SYS_futex, addr, FUTEX_WAKE_PRIVATE, 1, nullptr, nullptr, 0);
#endif
}

/**
 * @brief Wakes all threads currently waiting on addr (if any).
 */
void futexWakeAll32(uint32_t* addr) {
#ifdef ESL_OS_WINDOWS
    WakeByAddressAll(addr);    
#endif
#ifdef ESL_OS_LINUX
    syscall(SYS_futex, addr, FUTEX_WAKE_PRIVATE, INT_MAX, nullptr, nullptr, 0);
#endif
}

} // namespace es