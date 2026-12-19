// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// StarID — string interning via the Arena-Local Atom Registry (ALAR).
// Strings are interned into compact 32-bit atoms that support O(1)
// equality comparison, stack storage, and use as hash keys.

#pragma once

#include <algorithm>
#include <cstring>
#include <cstdint>

#include "typing/typing.hpp"

#ifndef _ES_STARID_MAX_COUNT
#define _ES_STARID_MAX_COUNT 256U // ~4kb
#endif

namespace ESLowcode {

class MetaArena;

/**
 * @brief Constants for StarID encoding and GC marking.
 */
namespace stuff {
namespace stringFlags {
    /**
     * @brief GC mark bit — set in lenAndMark to indicate the entry is alive.
     */
    const sizeT GC_MARK_RAW_MASK = 0x8000000000000000ULL;

    /**
     * @brief Mask to detect StarID format — if set, the atom is a "*xxxxxx" interned string.
     */
    const atom STARID_STAR_MASK = 0x80000000;

    /**
     * @brief Mask to extract the numeric index from a StarID atom.
     */
    const atom STARID_INDEX_MASK = 0x80000000 - 1;
}

/**
 * @brief Base-36 charset for "*xxxxxx" StarID encoding.
 */
constexpr char starIDCharset[] = "0123456789abcdefghijklmnopqrstuvwxyz";

/**
 * @brief FNV-1a hash function for raw strings.
 *
 * Uses the FNV-1a algorithm with the offset basis 14695981039346656037
 * and prime 1099511628211. Suitable for string interning lookups.
 *
 * @param str Pointer to the string data.
 * @param len Number of bytes to hash.
 * @return 64-bit hash value.
 */
inline uint64_t hashString(const char* str, sizeT len) {
    uint64_t hash = 14695981039346656037ULL;
    for (sizeT i = 0; i < len; ++i) {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(str[i]));
        hash *= 1099511628211ULL;
    }
    return hash;
}

}

/**
 * @brief Arena-Local Atom Registry — string interning per MetaArena.
 *
 * ALAR maintains a hash table of interned strings referenced by compact
 * 32-bit StarID atoms. The table grows automatically when full.
 *
 * Supports GC marking — each entry tracks whether it is alive during
 * the mark phase, and sweepPlaces() collects dead entries.
 */
class ALAR {
private:
    /**
     * @brief A single entry in the ALAR hash table.
     *
     * Stores a pointer to the interned string data and a combined
     * length/GC-mark field.
     */
    struct StarPlace {
        char** ptr;         ///< Pointer to the interned string data.
        sizeT lenAndMark = 0ULL; ///< Combined length (lower 63 bits) + GC mark (bit 63).

        /**
         * @brief Extract the string length.
         * @return Length in characters.
         */
        inline sizeT len() const {
            return lenAndMark & ~(stuff::stringFlags::GC_MARK_RAW_MASK);
        }

        /**
         * @brief Check if this entry is marked alive by GC.
         * @return true if the GC mark bit is set.
         */
        inline bool isMarkedAlive() const {
            return (lenAndMark & stuff::stringFlags::GC_MARK_RAW_MASK) != 0;
        }

        /**
         * @brief Set or clear the GC mark.
         * @param mark true to mark alive, false to clear.
         */
        inline void setMarkedAlive(bool mark) {
            if (mark) {
                lenAndMark |= stuff::stringFlags::GC_MARK_RAW_MASK;
            } else {
                lenAndMark &= ~stuff::stringFlags::GC_MARK_RAW_MASK;
            }
        }

        /**
         * @brief Set the string length.
         * @param len New length (preserves GC mark).
         */
        inline void setLen(sizeT len) {
            lenAndMark = (len & ~(stuff::stringFlags::GC_MARK_RAW_MASK));
        }
    };

    ::ESLowcode::MetaArena* arena;     ///< Owning MetaArena.
    StarPlace* placelist;              ///< Hash table entries.
    umore* hashCache;                  ///< LRU-style hash cache.
    uint starIDMaxCount;               ///< Maximum number of entries.
    ubyte* idmap;                      ///< Atom-to-index mapping.
    uint createdPlacesCount = 0;       ///< Current number of entries.

    /// Reallocate the internal tables at double capacity.
    void growPlaces();

public:
    /**
     * @brief Construct a new ALAR.
     * @param arenaCreatingIn The MetaArena that owns this registry.
     * @param starIDMaxCount Maximum number of interned strings (default: 256).
     */
    ALAR(::ESLowcode::MetaArena* arenaCreatingIn, uint starIDMaxCount = _ES_STARID_MAX_COUNT);

    /**
     * @brief Destroy the ALAR.
      */
    ~ALAR();

    /**
     * @brief Convert a numeric index to a StarID atom.
     * @param num Zero-based index in the placelist.
     * @return Atom with STARID_STAR_MASK set.
     */
    atom numToStarId(uint num);

    /**
     * @brief Convert a StarID atom back to its numeric index.
     * @param starID Atom with STARID_STAR_MASK set.
     * @return Zero-based index, or 0 if not a StarID.
     */
    uint starIdToNum(atom starID);

    /**
     * @brief Allocate a new StarID atom number.
     * @return Next available StarID atom.
     */
    atom getNewStarId();

    /**
     * @brief Get or create an interned string.
     *
     * If the string already exists in the registry, returns its atom.
     * Otherwise, interns it and returns a new atom.
     *
     * @param raw Pointer to the raw string data.
     * @param length Number of characters.
     * @return Atom representing the interned string.
     */
    atom getStarIdOf(const char* raw, sizeT length);

    /**
     * @brief Intern a mutable string in place.
     *
     * Similar to getStarIdOf but takes a mutable pointer (for
     * compiler-generated strings that are already in the arena).
     *
     * @param text Pointer to the string data.
     * @param length Number of characters.
     * @return Atom representing the interned string.
     */
    atom staridize(char* text, sizeT length);

    /**
     * @brief Get the raw string data for a StarID atom.
     * @param starId Atom returned by getStarIdOf or staridize.
     * @return Pointer to the null-terminated string, or nullptr.
     */
    const char* getRaw(atom starId);

    /**
     * @brief Get the length of an interned string.
     * @param starID Atom representing the string.
     * @return Length in characters.
     */
    sizeT lenOf(atom starID);

    /**
     * @brief Sweep dead entries from the ALAR (called after GC mark phase).
     *
     * Removes entries that were not marked alive during GC and compact
     * the hash table.
     *
     * @return Number of entries removed.
     */
    sizeT sweepPlaces();
};

// namespace stuff {

/**
 * @brief Check if a string length qualifies for SSO (Short String Optimization).
 * @param len String length in characters.
 * @return true if len < 8 (SSO), false if it needs StarID interning.
 */
inline constexpr bool isSSO(sizeT len) {
    return (len < 8);
}

/**
 * @brief Convert a raw C string to an atom.
 *
 * For strings starting with '*', decodes the base-36 number as a StarID.
 * For other strings, copies up to 4 bytes into the atom value (SSO encoding).
 *
 * @param text Null-terminated string.
 * @return Atom representing the string.
 */
inline atom charToAtom(const char* text) {
    if (!text) return 0;

    if (text[0] == '*') {
        text++;

        uint num = 0;
        while (*text != '\0') {
            num *= 36;
            char c = *text;

            if (c >= '0' && c <= '9') num += (c - '0');
            else if (c >='a' && c <= 'z') num += (c - 'a' + 10);
            else if (c >= 'A' && c <= 'Z') num += (c - 'A' + 10);

            text++;
        }

        return stuff::stringFlags::STARID_STAR_MASK | static_cast<atom>(num);
    }

    atom ssoVal = 0;
    ::std::memcpy(&ssoVal, text, ::std::min(size_t(4), ::std::strlen(text)));

    ssoVal &= ~stuff::stringFlags::STARID_STAR_MASK;
    return ssoVal;
}

/**
 * @brief Convert an atom back to a human-readable string.
 *
 * For StarID atoms (STARID_STAR_MASK set), decodes the base-36 index
 * into "*xxxxxx" format. For SSO atoms, copies the raw bytes.
 *
 * @param a The atom to convert.
 * @param outBuffer Destination buffer (must hold at least 8 bytes).
 * @param bufferSize Size of the destination buffer (default: 8).
 */
inline void atomToBufferChar(atom a, char* outBuffer, sizeT bufferSize = 8) {
    if (!outBuffer || bufferSize == 0) return;
    if (a == brokenAtom) [[unlikely]] {
        outBuffer[0] = '\0';
        return;
    }

    char encoded[8] = {};
    if ((a & stuff::stringFlags::STARID_STAR_MASK) != 0) {
        uint num = static_cast<uint>(a & stuff::stringFlags::STARID_INDEX_MASK);

        encoded[0] = '*';
        encoded[7] = '\0';

        ubyte idx = 6;
        atom n = num;
        do {
            encoded[idx--] = stuff::starIDCharset[n % 36];
            n /= 36;
        } while (n > 0 && idx > 0);
        while (idx > 0) {
            encoded[idx--] = '0';
        }
    } else {
        ::std::memcpy(encoded, &a, 4);
        encoded[4] = '\0';
    }

    const sizeT copyLen = std::min(bufferSize - 1, sizeT(7));
    ::std::memcpy(outBuffer, encoded, copyLen);
    outBuffer[copyLen] = '\0';
}

/**
 * @brief Convert an atom to its first character.
 * @param a The atom to convert.
 * @return First character of the atom's string representation.
 */
inline char atomToChar(atom a) {
    char out[8];

    atomToBufferChar(a, out, 8);
    return *out;
}

// }

}