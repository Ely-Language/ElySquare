// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Panic and warning system — structured error reporting with file/line info.
// `panic()` aborts execution; `warning()` logs a non-fatal issue.

#pragma once

#include "errors/error_codes.h"

#if defined(_WIN32) || defined(_WIN64)
    #ifndef ESL_OS_WINDOWS
    #define ESL_OS_WINDOWS
    #endif
#else
    #ifndef ESL_OS_WINDOWS
    #define ESL_OS_LINUX
    #endif
#endif

namespace es {

[[noreturn]] void triggerPanic(
    ErrorCode code,
    const char* message,
    const char* file,
    int line
);

void raiseWarning(
    ErrorCode code,
    const char* message,
    const char* file,
    int line
);

// For u, my dear user ♥
namespace raiseble {
    [[noreturn]] inline void panic(
        ErrorCode code,      // Error Code
        const char* message, // Error Message
        const char* file,    // Current source code file
        int line             // Line number
    ) { ::es::triggerPanic(code, message, file, line); }

    inline void warning (
        ErrorCode code,      // Error Code
        const char* message, // Error Message
        const char* file,    // Current source code file
        int line             // Line number
    ) { ::es::raiseWarning(code, message, file, line); }
}

// TODO AFTER HANDLES
// void registerPanicCallback(
//     PanicHandlerFunc callback, // ptr: void(*)(ErrorCode, const char*)
// );

}