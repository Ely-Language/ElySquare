// SPDX-License-Identifier: MIT

// OS memory management — platform-specific virtual memory operations.
// Wraps Windows VirtualAlloc/VirtualProtect and POSIX mmap/mprotect/munmap
// to provide a unified API for page allocation, commitment, protection,
// and release.

#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) || defined(_WIN64)
    #ifndef ESL_OS_WINDOWS
    #define ESL_OS_WINDOWS
    #endif
    #include <windows.h>
#else
    #ifdef ESL_OS_LINUX
    #define ESL_OS_LINUX
    #endif
    #include <sys/mman.h>
#endif

/**
 * @brief Memory page protection flags for allocatePages / protectPages.
 */
enum class PagePermissions {
    Read,            ///< Read-only page.
    ReadExecute,     ///< Read and execute (no write).
    ReadWrite,       ///< Read and write (no execute).
    ReadWriteExecute,///< Read, write, and execute.
    NoAccess,        ///< No access (typically used for guard pages).
};

namespace ESLowcode {

// allocates page in kbytes
// @details it will allocate the closest value to `bytes` (value // 4)
void* allocatePages(size_t bytes, PagePermissions flag);

// reserves page in kbytes
void* reservePages(size_t bytes);

// commits bytes to reserved address
bool commitPages(void* address, size_t bytes, PagePermissions flag);

// decomits bytes from reserved address
bool decommitPages(void* address, size_t bytes);

// returns reserved pages to OS
bool releaseReservedPages(void* address, size_t bytes);

// returns allocated memory pages to system
inline bool freePages(void* address, size_t bytes) {
    return ::ESLowcode::releaseReservedPages(address, bytes);
}

// changes permissions of chosen memory page
bool protectPages(void* address, size_t bytes, PagePermissions flag);

}
