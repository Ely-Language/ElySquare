// SPDX-License-Identifier: MIT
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
  #include <windows.h>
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
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
#else
    pthread_join(h, nullptr);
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