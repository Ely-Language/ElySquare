// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <functional>
#include <iosfwd>
#include <string>

#include "any/any.h"
#include "collections/array/array_fwd.h"
#include "typing/typing.hpp"

#include "meta/exbox_core.h"

// SUBSTRING NOT FOUND
static constexpr sizeT NPOS = ~sizeT(0);

/**
 * @brief Temporary structure used during string construction / boxing.
 *
 * Holds the atom identifier and length of a string before it is
 * unpacked into the final `str` representation.
 */
namespace stuff {
struct tempStr {
    atom localAtom;
    size_t length;
    tempStr(atom atomValue, size_t len)
    : localAtom(atomValue), length(len) {}
};
}

class alignas(8) any;

/**
 * @brief A reference-counted, atom-interned string type for the Ely language.
 *
 * `str` is the primary string type in Ely. Unlike `std::string`, it uses
 * **atom-based interning** for efficient equality comparison and lookup:
 *
 * - All strings are interned in the thread-local `ALAR` (Arena-Local
 *   Atom Registry) and referenced by a 32-bit StarID atom.
 * - Explicit lengths are preserved, so embedded NUL bytes are supported.
 *
 * Equality comparison is O(1) — it compares `localAtom` values, not
 * character-by-character content.
 *
 * @note All string data is owned by the ALAR. The `str`
 *       object itself is only 8 bytes (atom (4) + version (1) + padding (3)).
 *
 * @par Example
 * @code
 *   str s1 = "Hello";
 *   str s2 = str("Hello");
 *   bool same = (s1 == s2);           // O(1) atom comparison
 *
 *   str s3 = "  Hello, World!  ";
 *   str upper = s3.trim().upper();    // "HELLO, WORLD!"
 *
 *   auto parts = s3.split(',');       // arr<str>
 *   for (auto& part : parts) {
 *       console.print(part.trim());
 *   }
 * @endcode
 */
class alignas(8) str 
{
private:
    atom localAtom = 0;
    uint8_t version = 0;

    /**
     * @brief Intern a raw byte range into the thread-local ALAR.
     *
     * Unlike the public constructors this accepts an explicit length,
     * so embedded NUL bytes are preserved.
     *
     * @param s   Raw data pointer (may be nullptr only when len == 0).
     * @param len Number of bytes.
     * @return Interned atom + length.
     */
    stuff::tempStr makeBoxed(const char* s, sizeT len) const;

    /**
     * @brief Construct directly from an interned tempStr.
     */
    explicit str(stuff::tempStr temp);

    /**
     * @brief Increment the version counter.
     *
     * Called after every mutation to signal that cached shape/inline
     * cache entries may need invalidation.
     */
    inline void changeVersion() { version++; }

    /**
     * @brief Unpack a `tempStr` into this object's internal state.
     *
     * @param temp The boxed representation to unpack.
     */
    void unpack(stuff::tempStr temp);

    str fromRaw(const char* data, sizeT n) const;

    friend class any;

public:
    /// Tag type for constructing a str from an already interned atom without
    /// touching the thread-local ALAR.
    struct rawAtomTag {};

    str(rawAtomTag, atom a);

    str(const str& other);
    str(str&& other) noexcept;
    ~str();

    // Constructors

    /**
     * @brief Default constructor — creates an empty string `""`.
     *
     * @code str s; // s == "" @endcode
     */
    str();
    /**
     * @brief Construct from a null-terminated C string.
     *
     * @param s Null-terminated string. May not be `nullptr`.
     *
     * @code str s = "Hello, World!"; @endcode
     */
    str(const char* s);
    /**
     * @brief Construct from a pointer and explicit length.
     *
     * @param s Pointer to string data.
     * @param len Number of characters.
     *
     * @code str s = str("binary data", 10); @endcode
     */
    str(const char* s, sizeT len);
    /**
     * @brief Construct from a mutable C string.
     *
     * @param s Mutable null-terminated string.
     *
     * @code char buf[] = "world"; str s(buf); @endcode
     */
    str(char* s);
    /**
     * @brief Construct from a `std::string`.
     *
     * @param s Standard C++ string.
     *
     * @code str s = std::string("hello"); @endcode
     */
    str(::std::string s);
    /**
     * @brief Construct from a tagged value (ex-boxing representation).
     *
     * Handles `ssoStr`, `symbol`, and other tags. Falls back to `""`
     * for unrecognized tags.
     *
     * @param v A 64-bit tagged value.
     *
         */
    str(::ESLowcode::taggedValue v);
    /**
     * @brief Construct from an `any` value.
     *
     * Unwraps the internal `taggedValue` and delegates to the
     * `taggedValue` constructor.
     *
     * @param val An `any` instance.
     *
     * @code any a = ...; str s(a); @endcode
     */
    str(any val);

    str &operator=(str other);
    str &operator=(any other);
    str &operator=(const char* s);
    str &operator=(char* s);

private:
    void adoptAtom(atom a);
    void retainAtom(atom a);
    void releaseOwnedAtom();

public:

    bool operator==(const str &other) const;
    bool operator==(char* other) const;
    bool operator==(const char* other) const;
    bool operator==(const std::string &other) const;

    bool operator!=(const str &other) const;
    bool operator!=(char* other) const;
    bool operator!=(const char* other) const;
    bool operator!=(const std::string &other) const;

    char operator[](sizeT index);

    atom getAtom() const {
        return localAtom;
    }

    /**
     * @brief Returns the string length in characters.
     *
     * Looks up the length from the ALAR using `localAtom`.
     *
     * @return Number of characters.
     *
     * @code str s = "hello"; sizeT len = s.length(); // 5 @endcode
     */
    sizeT length();
    /**
     * @brief Returns the string length in characters.
     *
     * Looks up the length from the ALAR using `localAtom`.
     *
     * @return Number of characters.
     *
     * @code str s = "hello"; sizeT len = s.length(); // 5 @endcode
     */
    const sizeT length() const;

    /**
     * @brief Returns a pointer to the underlying null-terminated character data.
     *
     * The returned pointer is valid as long as this `str` is not mutated.
     *
     * @return `const char*` to the internal string data.
     *
     * @code str s = "hello"; const char* c = s.cStr(); @endcode
     */
    const char* cStr();
    /**
     * @brief Returns a pointer to the underlying null-terminated character data.
     *
     * The returned pointer is valid as long as this `str` is not mutated.
     *
     * @return `const char*` to the internal string data.
     *
     * @code str s = "hello"; const char* c = s.cStr(); @endcode
     */
    const char* cStr() const;

    /**
     * @brief Extract a substring starting at @p position.
     *
     * @param position Zero-based index of the first character.
     * @param charCount Number of characters to extract (default: 1); clamped
     *        to the end of the string.
     * @return A new `str` containing the extracted portion.
     * @throws Calls `es::raiseble::panic` if position is out of bounds.
     *
     * @code str s = "Hello, World!";
     *       str sub = s.substr(7, 5);   // "World"
     *       str ch  = s.substr(0, 1);   // "H"
     * @endcode
     */
    str substr(sizeT position, sizeT charCount = 1);

    /**
     * @brief Returns a new string with all characters uppercased.
     *
     * Uses `std::toupper` for each character. Non-alphabetic characters
     * are passed through unchanged.
     *
     * @return New `str` in uppercase.
     *
     * @code str s = "hello"; str u = s.upper(); // "HELLO" @endcode
     */
    str upper();
    /**
     * @brief Returns a new string with all characters uppercased.
     *
     * Uses `std::toupper` for each character. Non-alphabetic characters
     * are passed through unchanged.
     *
     * @return New `str` in uppercase.
     *
     * @code str s = "hello"; str u = s.upper(); // "HELLO" @endcode
     */
    str upper() const;

    /**
     * @brief Returns a new string with all characters lowercased.
     *
     * Uses `std::tolower` for each character. Non-alphabetic characters
     * are passed through unchanged.
     *
     * @return New `str` in lowercase.
     *
     * @code str s = "HELLO"; str l = s.lower(); // "hello" @endcode
     */
    str lower();
    /**
     * @brief Returns a new string with all characters lowercased.
     *
     * Uses `std::tolower` for each character. Non-alphabetic characters
     * are passed through unchanged.
     *
     * @return New `str` in lowercase.
     *
     * @code str s = "HELLO"; str l = s.lower(); // "hello" @endcode
     */
    str lower() const;

    /**
     * @brief Find the first occurrence of substring @p sub.
     *
     * Uses `std::search` for short substrings (< 8 chars) and
     * `std::boyer_moore_searcher` for longer ones.
     *
     * @param sub Substring to search for.
     * @param pos Zero-based index to start searching from (default: 0).
     * @return Index of the first occurrence, or `NPOS` if not found.
     *
     * @code str s = "Hello, World!";
     *       sizeT idx = s.find("World");  // 7
     *       sizeT notFound = s.find("xyz"); // NPOS
     * @endcode
     */
    sizeT find(const str &sub, sizeT pos = 0) const;
    /**
     * @brief Find the first occurrence of character @p c.
     *
     * Uses `std::memchr` for efficient single-character search.
     *
     * @param c Character to search for.
     * @param pos Zero-based index to start searching from (default: 0).
     * @return Index of the first occurrence, or `NPOS` if not found.
     *
     * @code str s = "Hello"; sizeT idx = s.find('l'); // 2 @endcode
     */
    sizeT find(char c, sizeT pos = 0) const;

    /**
     * @brief Replace a range of characters with another string.
     *
     * Replaces `count` characters starting at index `pos` with the contents of `with`.
     * Performs clamping like `std::string::replace`: if `pos > length()`, it is
     * treated as `length()`; if `count` exceeds the remaining tail, it is truncated.
     * Single allocation, two `memcpy` calls, no search.
     *
     * @param pos   Zero-based index at which the replacement begins.
     * @param count Number of characters to remove (clamped to the remaining tail).
     * @param with  String whose contents replace the removed range.
     * @return New string with the specified range replaced.
     *
     * @code str s = "Hello"; str r = s.replace(1, 3, "i"); // "Hio" @endcode
     */
    str replace(sizeT pos, sizeT count, const str &with) const;
    /**
     * @brief Replace all non-overlapping occurrences of @p from with @p to.
     *
     * Two-pass algorithm: first counts occurrences without allocating, then
     * allocates the exact-size buffer and copies chunks in a single pass.
     * If @p from is empty, returns an unmodified copy (avoids infinite loop).
     * If no occurrences are found, returns an unmodified copy.
     *
     * @param from Substring to search for (must be non-empty to have effect).
     * @param to   Replacement string.
     * @return New string with every non-overlapping occurrence replaced.
     *
     * @code str s = "aaa"; str r = s.replace("aa", "b"); // "ba" @endcode
     */
    str replace(const str &from, const str &to) const;

    /**
     * @brief Count occurrences of a single character.
     *
     * Uses `std::memchr` in a loop for SIMD-accelerated scanning.
     * No allocations; single pass over the string.
     *
     * @param c Character to count.
     * @return Number of times @p c appears in the string.
     *
     * @code str s = "banana"; sizeT n = s.count('a'); // 3 @endcode
     */
    sizeT count(char c) const;
    /**
     * @brief Count non-overlapping occurrences of @p sub.
     *
     * Uses `memchr` + `memcmp` for efficient searching. Occurrences do not
     * overlap: for `"aaaa"` and `"aa"` the result is `2`, not `3`.
     * An empty @p sub yields `length() + 1` (matches in every position, Python-style).
     *
     * @param sub Substring to count.
     * @return Number of non-overlapping occurrences of @p sub.
     *
     * @code str s = "aaaa"; sizeT n = s.count("aa"); // 2 @endcode
     */
    sizeT count(const str &sub) const;
    /**
     * @brief Count overlapping occurrences of @p sub.
     *
     * Like `count(const str&)`, but advances by one character after each match
     * instead of by the pattern length. For `"aaaa"` and `"aa"` the result is `3`.
     * An empty @p sub yields `length() + 1`.
     *
     * @param sub Substring to count.
     * @return Number of overlapping occurrences of @p sub.
     *
     * @code str s = "aaaa"; sizeT n = s.countOverlapping("aa"); // 3 @endcode
     */
    sizeT countOverlapping(const str &sub) const;

    /**
     * @brief Count the number of parts `split(delim)` would produce.
     *
     * Returns the number of delimiters plus one. Uses `std::memchr` for
     * SIMD-accelerated scanning. No allocations; single pass over the string.
     * An empty string yields `1` (one empty part).
     *
     * @param delim Delimiter character.
     * @return Number of parts that `split(delim)` would yield (≥ 1).
     *
     * @code str s = "a,b,c"; sizeT n = s.countSplits(','); // 3 @endcode
     */
    sizeT countSplits(char delim) const;
    /**
     * @brief Count the number of parts `split(delim)` would produce.
     *
     * Returns the number of non-overlapping delimiter occurrences plus one.
     * An empty @p delim yields `1` (the whole string is one part).
     * An empty string yields `1` (one empty part).
     *
     * @param delim Delimiter substring.
     * @return Number of parts that `split(delim)` would yield (≥ 1).
     *
     * @code str s = "a::b::c"; sizeT n = s.countSplits("::"); // 3 @endcode
     */
    sizeT countSplits(const str &delim) const;

    /**
     * @brief Split the string into a single part (no delimiter).
     *
     * Returns an array containing the whole string as one part.
     * Zero-copy: the part references the original buffer.
     *
     * @return Array containing one `str` equal to `*this`.
     *
     * @code str s = "Hello"; auto parts = s.split(); // ["Hello"] @endcode
     */
    ::es::arr<str> split() const;

    /**
     * @brief Split the string by a delimiter character.
     *
     * Produces parts between occurrences of @p delim. Every part is preserved,
     * including leading, trailing, and consecutive empty parts.
     *
     * @param delim Delimiter character.
     * @return Array of the resulting parts.
     *
     * @code str s = "a,b,c"; auto parts = s.split(','); // ["a", "b", "c"] @endcode
     */
    ::es::arr<str> split(char delim) const;

    /**
     * @brief Split the string by a delimiter substring.
     *
     * Produces parts between non-overlapping occurrences of @p delim.
     * An empty @p delim yields the whole string as a single part.
     *
     * @param delim Delimiter substring.
     * @return Array of the resulting parts.
     *
     * @code str s = "a::b::c"; auto parts = s.split("::"); // ["a", "b", "c"] @endcode
     */
    ::es::arr<str> split(str delim) const;

    /**
     * @brief Checks if the string is empty.
     *
     * @return `true` if `length() == 0`.
     *
     * @code str("").isEmpty();  // true
     *       str("a").isEmpty(); // false @endcode
     */
    bool isEmpty() const;

    /**
     * @brief Safe access to a character by index.
     *
     * Unlike `operator[]`, it checks bounds and panics.
     *
     * @param index Zero-based index.
     * @return The character at position @p index.
     * @throws Panics on out-of-bounds access.
     */
    char charAt(sizeT index) const;

    /**
     * @brief Finds the last occurrence of substring @p sub.
     *
     * Search proceeds backwards from @p pos. If @p pos == `NPOS`, 
     * it starts from the end of the string.
     *
     * @param sub The substring to search for.
     * @param pos Maximum starting index (defaults to the end of the string).
     * @return Index of the last occurrence or `NPOS`.
     *
     * @code str("abab").rfind("ab"); // 2 @endcode
     */
    sizeT rfind(const str &sub, sizeT pos = NPOS) const;

    /**
     * @brief Finds the last occurrence of character @p c.
     *
     * @param c The character to search for.
     * @param pos Maximum starting index (defaults to the end of the string).
     * @return Index of the last occurrence or `NPOS`.
     */
    sizeT rfind(char c, sizeT pos = NPOS) const;

    /**
     * @brief Checks if the string starts with @p prefix.
     *
     * @code str("Hello").startsWith("He"); // true @endcode
     */
    bool startsWith(const str &prefix) const;

    /**
     * @brief Checks if the string ends with @p suffix.
     *
     * @code str("Hello").endsWith("lo"); // true @endcode
     */
    bool endsWith(const str &suffix) const;

    /**
     * @brief Checks if the string contains substring @p sub.
     *
     * @code str("Hello").contains("ell"); // true @endcode
     */
    bool contains(const str &sub) const;

    /**
     * @brief Checks if the string contains character @p c.
     */
    bool contains(char c) const;

    /**
     * @brief Removes leading and trailing whitespace characters.
     *
     * Whitespace characters are determined via `isspace` 
     * (space, tab, newline, etc.).
     *
     * @return A new trimmed string.
     *
     * @code str("  hi \n").trim(); // "hi" @endcode
     */
    str trim() const;

    /**
     * @brief Removes only leading whitespace characters.
     */
    str trimLeft() const;

    /**
     * @brief Removes only trailing whitespace characters.
     */
    str trimRight() const;

    /**
     * @brief Returns a string with reversed character order.
     *
     * @code str("abc").reverse(); // "cba" @endcode
     */
    str reverse() const;

    /**
     * @brief Repeats the string @p times times.
     *
     * @param times Number of repetitions (0 → `""`).
     * @return Concatenation of `times` copies.
     *
     * @code str("ab").repeat(3); // "ababab" @endcode
     */
    str repeat(sizeT times) const;

    /**
     * @brief Concatenates the string with @p other.
     *
     * Single TLAB allocation, two `memcpy`s, null-termination.
     *
     * @param other The string to append.
     * @return A new concatenated string.
     */
    str concat(const str &other) const;

    str operator+(const str &other) const;
    str operator+(const char* other) const;
    str operator+(char c) const;
    str operator+(const std::string &other) const;
    str &operator+=(const str &other);
    str &operator+=(const char* other);
    str &operator+=(char c);
    str &operator+=(const std::string &other);

    /**
     * @brief String slice with support for negative indices (Python-style).
     *
     * Negative indices count from the end:
     * `-1` is the last character, `-3` is the third from the end.
     * Out-of-bounds indices are clamped to the string length.
     *
     * @param start Starting index (inclusive).
     * @param end   Ending index (exclusive). Defaults to the end of the string.
     * @return A new sliced string.
     *
     * @code str("Hello").slice(1, 4);  // "ell"
     *       str("Hello").slice(-3);    // "llo"
     *       str("Hello").slice(0, -1); // "Hell" @endcode
     */
    str slice(ptrdiff_t start, ptrdiff_t end = PTRDIFF_MAX) const;

    /**
     * @brief Lexicographical comparison.
     *
     * @return < 0 if `*this < other`, 0 if equal, > 0 if `*this > other`.
     */
    int compare(const str &other) const;

    bool operator<(const str &other) const;
    bool operator>(const str &other) const;
    bool operator<=(const str &other) const;
    bool operator>=(const str &other) const;

    /**
     * @brief Inserts @p toInsert at position @p pos.
     *
     * @param pos      Insertion point (clamped to `length()`).
     * @param toInsert The string to insert.
     * @return A new string.
     *
     * @code str("Hello").insert(2, "XX"); // "HeXXllo" @endcode
     */
    str insert(sizeT pos, const str &toInsert) const;

    /**
     * @brief Removes @p count characters starting from @p pos.
     *
     * @param pos   Starting index (clamped to `length()`).
     * @param count Number of characters to remove (clamped to the end of the string).
     * @return A new string.
     *
     * @code str("Hello").remove(1, 3); // "Ho" @endcode
     */
    str remove(sizeT pos, sizeT count) const;

    /**
     * @brief Pads the string on the left to a width of @p width.
     *
     * If the length is already ≥ @p width, returns `*this`.
     *
     * @param width   Target width.
     * @param padChar Padding character (default `' '`).
     *
     * @code str("42").padLeft(5, '0'); // "00042" @endcode
     */
    str padLeft(sizeT width, char padChar = ' ') const;

    /**
     * @brief Pads the string on the right to a width of @p width.
     *
     * @code str("42").padRight(5, '.'); // "42..." @endcode
     */
    str padRight(sizeT width, char padChar = ' ') const;

    /**
     * @brief Converts to `std::string`.
     */
    std::string toStdString() const;

    /**
     * @brief Parses the string as an `int` (via `atoi`).
     *
     * @return The parsed number or `0` on error.
     */
    int toInt() const;

    /**
     * @brief Parses the string as a `double` (via `atof`).
     *
     * @return The parsed number or `0.0` on error.
     */
    double toDouble() const;

    /**
     * @brief Interprets the string as a boolean value.
     *
     * Empty string, `"0"`, `"false"`, `"no"`, `"off"` (case-insensitive) 
     * → `false`; everything else → `true`.
     */
    bool toBool() const;

};

// Concatenation with str on the right-hand side.
inline str operator+(const char* lhs, const str& rhs) {
    return str(lhs) + rhs;
}
inline str operator+(char lhs, const str& rhs) {
    return str(&lhs, sizeT(1)) + rhs;
}
inline std::string operator+(const std::string& lhs, const str& rhs) {
    return lhs + rhs.toStdString();
}
inline std::string& operator+=(std::string& lhs, const str& rhs) {
    lhs += rhs.toStdString();
    return lhs;
}

/// Stream output writes the raw string bytes (binary safe).
std::ostream& operator<<(std::ostream& os, const str& value);
/// Stream input reads one whitespace-delimited token.
std::istream& operator>>(std::istream& is, str& value);