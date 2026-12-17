// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

#include "strings/str.h"
#include "any/any.h"
#include "collections/array/array.h"
#include "collections/dictionary/dictionary.h"

/**
 * @brief Type aliases for the ElySquare runtime.
 *
 * Provides compact type names used throughout the codebase:
 * - Integer types: byte, ubyte, ushort, uint, more, umore, sizeT
 * - Float types: flt (double), noised (double, in-progress)
 * - String types: str, atom
 * - Sentinel types: sentinel, null, undefined
 */

typedef class alignas(8) any;

// INT ========================================================================

/// 8-bit signed integer.
typedef int8_t byte;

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

// FLOAT ==========================================================================

/// Floating-point type (in-progress, currently same as flt).
typedef double noised;

/// Basic floating-point type — IEEE 754 double.
typedef double flt;

// STR ============================================================================

/// Ely string type — reference to the str class.
typedef class alignas(8) str;

/// Atom type — 32-bit interned string identifier.
typedef uint32_t atom;

/// Sentinel value for broken/corrupted atoms.
const atom brokenAtom = UINT32_MAX;

// NULL ===========================================================================

/// Opaque sentinel type.
typedef void sentinel;

/// Null sentinel value type.
typedef sentinel null;

/// Undefined sentinel value type.
typedef sentinel undefined;

/**
 * @brief Sentinel state enumeration.
 */
enum SentinelState : uint8_t {
    null,       ///< Represents null/nil.
    undefined   ///< Represents undefined/uninitialized.
};

/// Sentinel value for invalid indices.
#define invalidIndex UINT16_MAX
