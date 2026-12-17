// SPDX-License-Identifier: MIT

// Ex-Boxing — 64-bit value representation with 3-bit type tags.
// Packs GC pointers, fixnums (61-bit), floats (49-bit mantissa), booleans,
// Error IDs, atoms, FFI pointers, and null/sentinel values
// into a single machine word for fast type dispatch.

#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

#include "backend/include/typing/typing.hpp"
#include "errors/error_codes.h"
#include "errors/panic.h"

/**
 * @brief Mask for the 3-bit type tag (bits 0–2).
 */
#define TAG_MASK 0x7ULL

/**
 * @brief Mask to extract the payload (clears the 3-bit tag).
 */
#define PTR_MASK ~0x7ULL

/**
 * @brief Exponent mask for double-precision float detection.
 */
#define EXP_MASK 0x7FF0000000000000ULL

/** Tag 000: GC-managed pointer to a large object. */
#define TAG_GC_PTR 0x00ULL
/** Tag 001: 61-bit signed integer (fixnum). */
#define TAG_FIXNUM 0x01ULL
/** Tag 010: IEEE 754 double with lossy 49-bit mantissa. */
#define TAG_FLTNUM 0x02ULL
/** Tag 011: Boolean or short scalar. */
#define TAG_BOOL_SCALAR 0x03ULL
/** Tag 100: Error ID */
#define TAG_ERROR 0x04ULL
/** Tag 101: Interned atom / symbol (hash identifier for Shapes). */
#define TAG_SYMBOL 0x05ULL
/** Tag 110: Raw C/FFI pointer (outside GC control). */
#define TAG_RAWFFI 0x06ULL
/** Tag 111: Sentinel — null or undefined. */
#define TAG_NOTHING 0x07ULL

#define TAG_SSOSTR TAG_ERROR // deprecated alias

namespace ESLowcode {

/**
 * @brief 64-bit tagged value — the fundamental value representation in Ely.
 *
 * The top 61 bits hold the payload; the bottom 3 bits hold the type tag.
 * This enables fast type dispatch via simple bitwise operations.
 */
typedef unsigned long long taggedValue;

/**
 * @brief Type tag enumeration — maps to the 3-bit tag values.
 */
enum TypeTag : uint8_t {
    gcPtr = 0,       ///< GC-managed pointer.
    fixNum = 1,      ///< 61-bit signed integer.
    fltNum = 2,      ///< IEEE 754 double.
    boolOrScalar = 3,///< Boolean or short scalar.
    error = 4,      ///< Short string (≤7 chars).
    symbol = 5,      ///< Interned atom/symbol.
    rawOrFFI = 6,    ///< Raw C/FFI pointer.
    nothing = 7      ///< Sentinel (null/undefined).
};

/**
 * @brief Extract the TypeTag from a raw 8-bit tag value.
 * @param tag Raw tag byte.
 * @return The corresponding TypeTag.
 */
inline TypeTag getTypeTagByTag(uint8_t tag) {
    return static_cast<TypeTag>(tag & TAG_MASK);
}

// ---------------------------------------------------------------------------
// TAG IDENTIFICATION
// ---------------------------------------------------------------------------

/**
 * @brief Extract the type tag from a taggedValue.
 * @param rawValue The 64-bit tagged value.
 * @return The TypeTag encoded in bits 0–2.
 */
inline TypeTag extractTag(taggedValue rawValue) {
    return static_cast<TypeTag>(rawValue & TAG_MASK);
}

/**
 * @brief Check if a taggedValue is a GC pointer.
 * @param rawValue The 64-bit tagged value.
 * @return true if the tag is TAG_GC_PTR.
 */
inline bool isGCPointer(taggedValue rawValue) {
    return (rawValue & TAG_MASK) == TAG_GC_PTR;
}

// ---------------------------------------------------------------------------
// GC POINTERS MANAGEMENT
// ---------------------------------------------------------------------------

/**
 * @brief Header for GC-managed objects (opaque).
 */
typedef void GCObjectHeader;

/**
 * @brief Extract a raw GC pointer from a taggedValue.
 * @param rawValue The tagged value.
 * @return The untagged pointer.
 */
inline GCObjectHeader* extractGCPointer(taggedValue rawValue) {
    return reinterpret_cast<GCObjectHeader*>(rawValue & PTR_MASK);
}

/**
 * @brief Box a GC pointer into a taggedValue.
 *
 * Clears the bottom 3 bits of the address and sets TAG_GC_PTR.
 * In DEBUG builds, warns if the pointer is not 8-byte aligned.
 *
 * @param ptr Pointer to a GC-managed object.
 * @return Tagged value containing the pointer.
 */
inline taggedValue boxGCPointer(GCObjectHeader* ptr) {
    auto addr = reinterpret_cast<uintptr_t>(ptr);
#ifdef DEBUG
    if ((addr & TAG_MASK) != 0) {
        ::es::raiseble::warning(
            ::es::ErrorCode::DanglingPointerAccess,
            "alignment of GC ptr isn't 8!",
            "ElySquare/lowcode/meta/exbox_core.h",
            __LINE__
        );
    }
#endif
    return (addr & PTR_MASK) | TAG_GC_PTR;
}

// ---------------------------------------------------------------------------
// FLOATS — Lossy 49-bit mantissa floating-point boxing
// ---------------------------------------------------------------------------

/**
 * @brief Box a double into a taggedValue with lossy 49-bit mantissa.
 *
 * Stores the IEEE 754 bit pattern with TAG_FLTNUM in the bottom 3 bits.
 * Precision is reduced to 49-bit mantissa to leave room for tagging.
 * 
 * @param value The double to box.
 * @return Tagged value containing the float.
 */
inline taggedValue boxFloat(flt value) {
    uint64_t bits = ::std::bit_cast<uint64_t>(value);
    return (bits & PTR_MASK) | TAG_FLTNUM;
}

/**
 * @brief Unbox a taggedValue back to a double.
 * @param rawValue The tagged value (must have TAG_FLTNUM).
 * @return The unboxed double.
 */
inline flt unboxFlt(taggedValue rawValue) {
    return ::std::bit_cast<flt>(rawValue & PTR_MASK);
}

// ---------------------------------------------------------------------------
// ATOMS
// ---------------------------------------------------------------------------

/** THIS COMMENTED CODE IS LEGACY NOW""" */
// /**
//  * @brief Box a short string (≤7 ASCII chars) into a taggedValue.
//  *
//  * Layout (little-endian): [length (3 bits)] [tag (3 bits)] [7 bytes of string data]
//  *
//  * @param string Pointer to the string data.
//  * @param length Number of characters (clamped to 7).
//  * @return Tagged value containing the SSO string.
//  */
// inline taggedValue boxSSO(const char* string, uint8_t length) {
//     if (length > 7) {
// #ifdef DEBUG
//         ::es::raiseble::warning(
//             ::es::ErrorCode::ContainerContainsOther,
//             "String is too long to be boxed like SSO str",
//             "ElySquare/lowcode/meta/exbox_core.h",
//             __LINE__
//         );
// #endif
//         length = 7;
//     }
//     if (!string) return TAG_ERROR;

//     taggedValue result = (static_cast<taggedValue>(length) << 3) | TAG_ERROR;

//     if constexpr (std::endian::native == std::endian::little) [[likely]] {
//         std::memcpy(reinterpret_cast<char*>(&result) + 1, string, length);
//     } else {
//         for (uint8_t i = 0; i < length; ++i) {
//             result |= (static_cast<taggedValue>(static_cast<uint8_t>(string[i])) << (8 + (i * 8)));
//         }
//     }

//     return result;
// }
// /**
//  * @brief Extract a single character from an SSO-tagged value.
//  * @param rawValue The tagged value.
//  * @param index Character index (0–6).
//  * @return The character at the given index.
//  */
// inline char unboxSSOChar(taggedValue rawValue, uint8_t index) {
//     return static_cast<char>((rawValue >> (8 + (index * 8))) & 0xFFULL);
// }

// /**
//  * @brief Unbox an SSO string into a null-terminated buffer.
//  * @param rawValue The tagged value.
//  * @param outBuffer Destination buffer (must hold at least 8 bytes).
//  */
// inline void unboxSSOString(taggedValue rawValue, char* outBuffer) {
//     uint8_t length = static_cast<uint8_t>((rawValue >> 3) & 0x1FULL);

//     if constexpr (std::endian::native == std::endian::little) [[likely]] {
//         std::memcpy(outBuffer, reinterpret_cast<const char*>(&rawValue) + 1, length);
//     } else {
//         for (uint8_t i = 0; i < length; ++i) {
//             outBuffer[i] = unboxSSOChar(rawValue, i);
//         }
//     }
//     outBuffer[length] = '\0';
// }

/**
 * @brief Box an error
 * @param errorId the int id of this error (`Error.getId()`)
 * @return Tagged value with TAG_ERROR
 */
inline taggedValue boxError(uint64_t errorId) {
    return (static_cast<taggedValue>(errorId) << 3) | TAG_ERROR;
}

/**
 * @brief Unbox the error ID from `taggedValue`
 * @param value taggedValue
 * @return error ID (uint64_t)
 */
inline uint64_t unboxError(taggedValue value) {
    return value >> 3;
}

/**
 * @brief Box an atom (interned string identifier) into a taggedValue.
 * @param stringHash The 32-bit atom value.
 * @return Tagged value with TAG_SYMBOL.
 */
inline taggedValue boxAtom(atom stringHash) {
    return (static_cast<taggedValue>(stringHash) << 3) | TAG_SYMBOL;
}

/**
 * @brief Unbox a symbol-tagged value back to an atom.
 * @param rawValue The tagged value (must have TAG_SYMBOL).
 * @return The 32-bit atom.
 */
inline atom unboxAtom(taggedValue rawValue) {
    return static_cast<uint32_t>(rawValue >> 3);
}

/**
 * @brief Box a raw C/FFI pointer (outside GC control).
 *
 * In DEBUG builds, warns if the pointer is not 8-byte aligned.
 *
 * @param rawCPointer The raw C pointer.
 * @return Tagged value with TAG_RAWFFI.
 */
inline taggedValue boxForeign(void* rawCPointer) {
    uintptr_t addr = reinterpret_cast<uintptr_t>(rawCPointer);
    #ifdef DEBUG
    if ((addr & TAG_MASK) != 0) {
        ::es::raiseble::warning(
            ::es::ErrorCode::DanglingPointerAccess,
            "alignment of ptr isn't 8!",
            "ElySquare/lowcode/meta/exbox_core.h",
            __LINE__
        );
    }
#endif
    return (addr & PTR_MASK) | TAG_RAWFFI;
}

/**
 * @brief Unbox a raw FFI pointer from a taggedValue.
 * @param rawValue The tagged value (must have TAG_RAWFFI).
 * @return The raw C pointer.
 */
inline void* unboxForeign(taggedValue rawValue) {
    return reinterpret_cast<void*>(rawValue & PTR_MASK);
}

/**
 * @brief Create a sentinel value (null or undefined).
 * @param state The sentinel state.
 * @return Tagged value with TAG_NOTHING.
 */
inline taggedValue makeSentinel(SentinelState state) {
    return (static_cast<taggedValue>(state) << 3) | TAG_NOTHING;
}

// ---------------------------------------------------------------------------
// FIXNUM — 61-bit signed integer boxing
// ---------------------------------------------------------------------------

/**
 * @brief Box a 64-bit integer into a taggedValue (truncates to 61 bits).
 * @param value The integer to box.
 * @return Tagged value with TAG_FIXNUM.
 */
inline taggedValue boxFixnum(int64_t value) {
    return (static_cast<taggedValue>(value) << 3) | TAG_FIXNUM;
}

/**
 * @brief Unbox a fixnum-tagged value back to a 64-bit integer.
 * @param rawValue The tagged value (must have TAG_FIXNUM).
 * @return The unboxed signed integer (sign-extended from 61 bits).
 */
inline int64_t unboxFixnum(taggedValue rawValue) {
    return static_cast<int64_t>(rawValue) >> 3;
}

// ---------------------------------------------------------------------------
// BOOL & SCALARS
// ---------------------------------------------------------------------------

/**
 * @brief Box a boolean into a taggedValue.
 * @param value The boolean value.
 * @return Tagged value with TAG_BOOL_SCALAR.
 */
inline taggedValue boxBool(bool value) {
    return (static_cast<taggedValue>(value) << 3) | TAG_BOOL_SCALAR;
}

/**
 * @brief Unbox a boolean from a taggedValue.
 * @param rawValue The tagged value (must have TAG_BOOL_SCALAR).
 * @return The unboxed boolean.
 */
inline bool unboxBool(taggedValue rawValue) {
    return static_cast<bool>((rawValue >> 3) & 0x01);
}

// ---------------------------------------------------------------------------
// SENTINEL CHECKS
// ---------------------------------------------------------------------------

/**
 * @brief Check if a taggedValue is the undefined sentinel.
 * @param rawValue The tagged value.
 * @return true if it represents undefined.
 */
inline bool isUndefined(taggedValue rawValue) {
    return rawValue == makeSentinel(SentinelState::undefined);
}

/**
 * @brief Check if a taggedValue is the null sentinel.
 * @param rawValue The tagged value.
 * @return true if it represents null.
 */
inline bool isNull(taggedValue rawValue) {
    return rawValue == makeSentinel(SentinelState::null);
}

// --------------------------------------------------------------------------
// NON-SENTINEL CHECKS
// --------------------------------------------------------------------------

inline TypeTag getTypeTag(taggedValue v) {
    return getTypeTagByTag(extractTag(v));
}

inline bool isFixnum(taggedValue v) {
    return getTypeTag(v) == TypeTag::fixNum;
}

inline bool isFloat(taggedValue v) {
    return getTypeTag(v) == TypeTag::fltNum;
}

inline bool isBool(taggedValue v) {
    return getTypeTag(v) == TypeTag::boolOrScalar;
}

inline bool isAtom(taggedValue v) {
    return getTypeTag(v) == TypeTag::symbol;
}

inline bool isError(taggedValue v) {
    return getTypeTag(v) == TypeTag::error;
}

inline bool isForeign(taggedValue v) {
    return getTypeTag(v) == TypeTag::rawOrFFI;
}


} // namespace ESLowcode
