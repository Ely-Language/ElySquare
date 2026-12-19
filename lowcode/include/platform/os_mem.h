// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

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
    #ifndef ESL_OS_WINDOWS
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