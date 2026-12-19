// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
  #define NOMINMAX
  #endif
  #ifndef _WINDOWS_
  #ifndef byte
  #define byte es_windows_byte
  #define ESL_RESTORE_BYTE_MACRO
  #endif
  #define ESL_WINDOWS_BYTE_RENAMED
  #include <windows.h>
  #ifdef ESL_RESTORE_BYTE_MACRO
  #undef byte
  #undef ESL_RESTORE_BYTE_MACRO
  #endif
  #else
  #include <windows.h>
  #endif
#else
  #include <pthread.h>
  #include <unistd.h>
#endif

namespace ESLowcode {

/**
 * @brief Payload handed to a freshly created OS thread.
 *
 * The caller owns this struct and must keep it alive until the new thread
 * has read fn/arg (safe rule: until osJoinThread()).
 */
struct OsThreadStart {
    void (*fn)(void*);
    void* arg;
};

#if defined(_WIN32)
using OsThreadHandle = HANDLE;
#else
using OsThreadHandle = pthread_t;
#endif

namespace detail {

#if defined(_WIN32)
inline unsigned long __stdcall osThreadTrampoline(void* p) {
    auto* s = static_cast<OsThreadStart*>(p);
    s->fn(s->arg);
    return 0;
}
#else
inline void* osThreadTrampoline(void* p) {
    auto* s = static_cast<OsThreadStart*>(p);
    s->fn(s->arg);
    return nullptr;
}
#endif

} // namespace detail

/**
 * @brief Create a native OS thread running start->fn(start->arg).
 * @return Handle for osJoinThread(). On Windows: NULL on failure.
 *         On POSIX: zero-initialized pthread_t on failure.
 */
inline OsThreadHandle osCreateThread(OsThreadStart* start) {
#if defined(_WIN32)
    return CreateThread(nullptr, 0, &detail::osThreadTrampoline,
                        start, 0, nullptr);
#else
    pthread_t tid{};
    if (pthread_create(&tid, nullptr, &detail::osThreadTrampoline, start) != 0) {
        return OsThreadHandle{};
    }
    return tid;
#endif
}

/**
 * @brief Block until the thread terminates, then release its handle.
 */
inline void osJoinThread(OsThreadHandle h) {
#if defined(_WIN32)
    if (!h) return;
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
#else
    pthread_join(h, nullptr);
#endif
}

/**
 * @brief Check whether a thread handle returned by osCreateThread() is valid.
 */
inline bool osThreadIsValid(OsThreadHandle h) {
#if defined(_WIN32)
    return h != nullptr;
#else
    return !pthread_equal(h, pthread_t{});
#endif
}

/**
 * @brief Number of hardware threads (default WorkerPool size).
 */
inline unsigned osHardwareConcurrency() {
#if defined(_WIN32)
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1u;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? static_cast<unsigned>(n) : 1u;
#endif
}

}