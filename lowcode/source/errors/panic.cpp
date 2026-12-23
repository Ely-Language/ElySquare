// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

#include "errors/panic.h"
#include <cstdlib>
#include <iostream>
#include <cstdio>
#if defined(_WIN32) || defined(_WIN64)
#ifndef byte
#define byte es_windows_byte
#define ESL_RESTORE_BYTE_MACRO
#endif
#include <windows.h>
#ifdef ESL_RESTORE_BYTE_MACRO
#undef byte
#undef ESL_RESTORE_BYTE_MACRO
#endif
#else
#if __has_include(<execinfo.h>)
#include <execinfo.h>
#define ESL_HAS_EXECINFO 1
#else
#define ESL_HAS_EXECINFO 0
#endif
#include <unistd.h>
#endif
#ifndef ESL_HAS_EXECINFO
#define ESL_HAS_EXECINFO 0
#endif

constexpr int MAX_FRAMES = 64;

namespace es {

[[noreturn]] void triggerPanic(ErrorCode code, const char* message, const char* file, int line) {
    void* stackBuffer[MAX_FRAMES];
    int numcode;
    switch (code) {
        case ErrorCode::Success: numcode = 0; break;
        case ErrorCode::OutOfMemory: numcode = 1; break;
        case ErrorCode::DanglingPointer: numcode = 2; break;
        case ErrorCode::TypeNotRegistered: numcode = 3; break;
        case ErrorCode::MailboxKeyNotFound: numcode = 4; break;
        case ErrorCode::SafepointTimeout: numcode = 5; break;
        case ErrorCode::ContainerMismatch: numcode = 6; break;
        case ErrorCode::InternalError: numcode = 7; break;
        case ErrorCode::RuntimeError: numcode = 8; break;
        default: numcode = -1; break;
    }
    // printing error
    std::cerr << "[ElySquare][PANIC][ERROR CODE:" << numcode << "][" << file << ':' << line << "]: " << message << "\n";
// STACKTRACE DUMP
// WIN32
#if defined(ESL_OS_WINDOWS)
    USHORT capturedFrames = CaptureStackBackTrace(0, MAX_FRAMES, stackBuffer, nullptr);
    for (USHORT i = 0; i < capturedFrames; ++i) {
        std::cerr << "[ElySquare][PANIC][" << i << "] Address: " << stackBuffer[i] << "\n";
    }
// POSIX
#elif defined(ESL_OS_LINUX)
#if ESL_HAS_EXECINFO
    int capturedFrames = backtrace(stackBuffer, MAX_FRAMES);
    char** symbols = backtrace_symbols(stackBuffer, capturedFrames);
    if (symbols != nullptr) {
        for (int i = 0; i < capturedFrames; ++i) {
            std::cerr << "[ElySquare][PANIC][" << i << "] " << symbols[i] << "\n";
        }
        free(symbols);
    } else {
        for (int i = 0; i < capturedFrames; ++i) {
            std::cerr << "[ElySquare][PANIC][" << i << "] Address: " << stackBuffer[i] << "\n";
        }
    }
#else
    (void)stackBuffer;
    std::cerr << "[ElySquare][PANIC] Stacktrace is unavailable on this libc\n";
#endif
#endif
    std::cerr << "[ElySquare][PANIC] Stacktrace end";
    std::abort();
}

void raiseWarning(ErrorCode code, const char* message, const char* file, int line) {
    int numcode;
    switch (code) {
        case ErrorCode::Success: numcode = 0; break;
        case ErrorCode::OutOfMemory: numcode = 1; break;
        case ErrorCode::DanglingPointer: numcode = 2; break;
        case ErrorCode::TypeNotRegistered: numcode = 3; break;
        case ErrorCode::MailboxKeyNotFound: numcode = 4; break;
        case ErrorCode::SafepointTimeout: numcode = 5; break;
        case ErrorCode::ContainerMismatch: numcode = 6; break;
        case ErrorCode::InternalError: numcode = 7; break;
        case ErrorCode::RuntimeError: numcode = 8; break;
        default: numcode = -1; break;
    }
    // printing error
    std::cerr << "[ElySquare][WARNING][CODE:" << numcode << "][" << file << ':' << line << "]: " << message << "\n";
    return;
}

}