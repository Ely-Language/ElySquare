// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Error codes — enumerated error identifiers used throughout ElySquare.
// Each code maps to a specific failure category for structured error handling.

#pragma once

namespace es {

/**
 * @brief Error categorization for structured panic/warning reporting.
 */
enum class ErrorCode {
    Success         = 0,   ///< Operation completed without errors.
    OutOfMemory     = 1,   ///< Virtual memory pool exhausted.
    DanglingPointer = 2,   ///< Access to a pointer that has been freed.
    TypeNotRegistered = 3, ///< Serialized or unpacked type not registered.
    MailboxKeyNotFound = 4,///< Mailbox lookup key does not exist.
    SafepointTimeout  = 5, ///< Thread did not respond to GC stop request in time.
    ContainerMismatch = 6, ///< Container does not contain the expected property.
    InternalError     = 7, ///< Internal system bug or invariant violation.
    RuntimeError      = 8, ///< Runtime error (developer-facing diagnostic).
};

}