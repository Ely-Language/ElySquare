// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>
#include <cstddef>

/**
 * @brief Core type aliases for the ElySquare runtime.
 *
 * All runtime components use these compact names. Only fundamental types
 * are defined here; containers and strings are declared in their own
 * headers to keep the include graph acyclic.
 */

// INT ========================================================================

/// 8-bit signed integer. If Windows headers were included by user code
/// before this header, `byte` is already their unsigned char typedef and
/// redefining it would be a compile error.
#if defined(_WIN32) && defined(_WINDOWS_) && !defined(ESL_WINDOWS_BYTE_RENAMED)
// Windows' own `byte` typedef is already visible.
#else
typedef int8_t byte;
#endif

/// 64-bit signed integer (extended precision).
typedef signed long long more;

/// 8-bit unsigned integer.
typedef uint8_t ubyte;

/// 16-bit unsigned integer.
typedef unsigned short ushort;

/// 32-bit unsigned integer.
typedef unsigned int uint;

/// 64-bit unsigned integer.
typedef unsigned long long umore;

/// Ely's size type — alias for std::size_t.
typedef size_t sizeT;

// FLOAT ======================================================================

/// Floating-point type (reserved; currently same as flt).
typedef double noised;

/// Basic floating-point type — IEEE 754 double.
typedef double flt;

// STR ========================================================================

/// Forward declaration of the Ely string class.
class alignas(8) str;

/// Atom type — 32-bit interned string identifier.
typedef uint32_t atom;

/// Sentinel value for broken/corrupted atoms.
const atom brokenAtom = UINT32_MAX;

// NULL =======================================================================

/// Opaque sentinel type.
typedef void sentinel;

/// Null sentinel value type.
typedef sentinel null;

/// Undefined sentinel value type.
typedef sentinel undefined;

/**
 * @brief Sentinel state enumeration.
 *
 * Scoped so that enumerator names do not collide with the `null` and
 * `undefined` typedefs above.
 */
enum class SentinelState : uint8_t {
    null,       ///< Represents null/nil.
    undefined   ///< Represents undefined/uninitialized.
};

/// Sentinel value for invalid indices.
constexpr uint16_t invalidIndex = UINT16_MAX;