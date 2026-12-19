// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// ElySquare Low-level OS part
// ===========================
#pragma once

#if defined(_WIN32) || defined(_WIN64)
    #ifndef ESL_OS_WINDOWS
    #define ESL_OS_WINDOWS
    #endif
#elif defined(__linux__)
    #ifndef ESL_OS_LINUX
    #define ESL_OS_LINUX
    #endif
#endif

// ELYSQUARE LOWCODE MARCOS

// MAX MEMORY PAGES COUNT
// #define ESLM_MAX_PAGE_COUNT