// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "errors/errors.h"
#include "collections/array/array.h"
#include "strings/str.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <istream>
#include <limits>
#include <ostream>
#include <sstream>
#include <string>

#include "meta/starid.h"
#include "threads/context.h"

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

stuff::tempStr str::makeBoxed(const char* s, sizeT len) const {
    if (len == 0) {
        // The empty string is interned like any other value; this keeps
        // length()/cStr() consistent and avoids special-casing empty atoms.
        static const char empty = '\0';
        atom a = ::es::getThread()->getALAR()->staridize(
            const_cast<char*>(&empty), 0
        );
        return stuff::tempStr(a, 0);
    }
    if (!s) return stuff::tempStr(brokenAtom, 0);
    atom a = ::es::getThread()->getALAR()->staridize(
        const_cast<char*>(s), len
    );
    return stuff::tempStr(a, len);
}

// ---------------------------------------------------------------------------
// Constructors / assignment
// ---------------------------------------------------------------------------

void str::adoptAtom(atom a) {
    atom old = this->localAtom;
    this->localAtom = a;
    ::ESLowcode::releaseCurrentAtom(old);
}

void str::retainAtom(atom a) {
    if (a) ::ESLowcode::retainCurrentAtom(a);
    adoptAtom(a);
}

void str::releaseOwnedAtom() {
    atom old = this->localAtom;
    this->localAtom = 0;
    ::ESLowcode::releaseCurrentAtom(old);
}

str::str(const str& other) : localAtom(other.localAtom) {
    if (localAtom) ::ESLowcode::retainCurrentAtom(localAtom);
}

str::str(str&& other) noexcept : localAtom(other.localAtom) {
    other.localAtom = 0;
}

str::~str() {
    releaseOwnedAtom();
}

str::str(stuff::tempStr temp) {
    adoptAtom(temp.localAtom);
}

void str::unpack(stuff::tempStr temp) {
    adoptAtom(temp.localAtom);
    changeVersion();
}

str::str(rawAtomTag, atom a) {
    adoptAtom(a);
}

str::str() {
    stuff::tempStr t = makeBoxed(nullptr, 0);
    adoptAtom(t.localAtom);
}
str::str(const char* s) {
    if (!s) {
        stuff::tempStr t = makeBoxed(nullptr, 0);
        adoptAtom(t.localAtom);
        return;
    }
    stuff::tempStr t = makeBoxed(s, std::strlen(s));
    adoptAtom(t.localAtom);
}
str::str(const char* s, sizeT len) {
    if (!s && len != 0) {
        len = 0;
    }
    stuff::tempStr t = makeBoxed(s, len);
    adoptAtom(t.localAtom);
}
str::str(char* s) {
    stuff::tempStr t = makeBoxed(s, s ? std::strlen(s) : 0);
    adoptAtom(t.localAtom);
}
str::str(std::string s) {
    stuff::tempStr t = makeBoxed(s.data(), s.size());
    adoptAtom(t.localAtom);
}
str::str(::ESLowcode::taggedValue v) {
    if (::ESLowcode::extractTag(v) == ::ESLowcode::TypeTag::symbol) {
        retainAtom(::ESLowcode::unboxAtom(v));
    } else {
        stuff::tempStr t = makeBoxed(nullptr, 0);
        adoptAtom(t.localAtom);
    }
}
str::str(any val) : localAtom(0) {
    const ::ESLowcode::taggedValue v = val.getRaw();
    if (::ESLowcode::extractTag(v) == ::ESLowcode::TypeTag::symbol) {
        retainAtom(::ESLowcode::unboxAtom(v));
    } else {
        stuff::tempStr t = makeBoxed(nullptr, 0);
        adoptAtom(t.localAtom);
    }
}

str &str::operator=(str other) {
    if (this != &other) {
        releaseOwnedAtom();
        this->localAtom = other.localAtom;
        other.localAtom = 0;
    }
    return *this;
}
str &str::operator=(any other) {
    const ::ESLowcode::taggedValue v = other.getRaw();
    if (::ESLowcode::extractTag(v) == ::ESLowcode::TypeTag::symbol) {
        retainAtom(::ESLowcode::unboxAtom(v));
    } else {
        stuff::tempStr t = makeBoxed(nullptr, 0);
        adoptAtom(t.localAtom);
    }
    return *this;
}
str &str::operator=(const char* s) {
    stuff::tempStr t = makeBoxed(s, s ? std::strlen(s) : 0);
    adoptAtom(t.localAtom);
    return *this;
}
str &str::operator=(char* s) {
    return (*this = static_cast<const char*>(s));
}

// ---------------------------------------------------------------------------
// Equality
// ---------------------------------------------------------------------------

bool str::operator==(const str &other) const {
    return this->localAtom == other.localAtom;
}
bool str::operator==(char* other) const {
    return (*this == static_cast<const char*>(other));
}
bool str::operator==(const char* other) const {
    if (!other) return this->length() == 0;
    const sizeT otherLen = std::strlen(other);
    if (otherLen != this->length()) return false;
    return otherLen == 0 || std::memcmp(other, this->cStr(), otherLen) == 0;
}
bool str::operator==(const std::string &other) const {
    if (other.size() != this->length()) return false;
    return other.empty() || std::memcmp(other.data(), this->cStr(), other.size()) == 0;
}

bool str::operator!=(const str &other) const   { return !(*this == other); }
bool str::operator!=(char* other) const        { return !(*this == other); }
bool str::operator!=(const char* other) const  { return !(*this == other); }
bool str::operator!=(const std::string &other) const { return !(*this == other); }

// ---------------------------------------------------------------------------
// Access
// ---------------------------------------------------------------------------

char str::operator[](sizeT index) {
    if (index >= length()) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String index is out of bounds",
            __FILE__, __LINE__
        );
    }
    return cStr()[index];
}

sizeT str::length() {
    return ::es::getThread()->getALAR()->lenOf(this->localAtom);
}
const sizeT str::length() const {
    return ::es::getThread()->getALAR()->lenOf(this->localAtom);
}

const char* str::cStr() {
    return ::es::getThread()->getALAR()->getRaw(this->localAtom);
}
const char* str::cStr() const {
    return ::es::getThread()->getALAR()->getRaw(this->localAtom);
}

str str::fromRaw(const char* data, sizeT n) const {
    if (n == 0) return str();
    stuff::tempStr temp = makeBoxed(data, n);
    return str(temp);
}

// ---------------------------------------------------------------------------
// Slicing / case
// ---------------------------------------------------------------------------

str str::substr(sizeT position, sizeT charCount) {
    const sizeT slen = length();
    if (position > slen) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String index is out of bounds",
            __FILE__, __LINE__
        );
    }
    if (charCount > slen - position) charCount = slen - position;
    return fromRaw(cStr() + position, charCount);
}

str str::upper() {
    return static_cast<const str&>(*this).upper();
}
str str::upper() const {
    const sizeT slen = length();
    if (slen == 0) return *this;
    const char* src = cStr();
    std::string out(slen, '\0');
    for (sizeT i = 0; i < slen; ++i) {
        out[i] = static_cast<char>(
            std::toupper(static_cast<unsigned char>(src[i]))
        );
    }
    return fromRaw(out.data(), out.size());
}

str str::lower() {
    return static_cast<const str&>(*this).lower();
}
str str::lower() const {
    const sizeT slen = length();
    if (slen == 0) return *this;
    const char* src = cStr();
    std::string out(slen, '\0');
    for (sizeT i = 0; i < slen; ++i) {
        out[i] = static_cast<char>(
            std::tolower(static_cast<unsigned char>(src[i]))
        );
    }
    return fromRaw(out.data(), out.size());
}

// ---------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------

sizeT str::find(const str &sub, sizeT pos) const {
    const sizeT subLen = sub.length();
    const sizeT thisLen = this->length();
    if (pos > thisLen) return NPOS;
    if (subLen == 0) return pos;
    if (subLen > thisLen - pos) return NPOS;
    if (subLen == 1) return this->find(sub.cStr()[0], pos);

    const char* base = cStr();
    const char* haystack = base + pos;
    const char* haystackEnd = base + thisLen;
    const char* needle = sub.cStr();
    const char* needleEnd = needle + subLen;

    const char* it;
    if (subLen < 8) {
        it = std::search(haystack, haystackEnd, needle, needleEnd);
    } else {
        it = std::search(haystack, haystackEnd,
                         std::boyer_moore_searcher(needle, needleEnd));
    }
    return (it == haystackEnd) ? NPOS : static_cast<sizeT>(it - base);
}

sizeT str::find(char c, sizeT pos) const {
    const sizeT thisLen = length();
    if (pos >= thisLen) return NPOS;
    const char* base = cStr();
    const char* p = static_cast<const char*>(std::memchr(base + pos, c, thisLen - pos));
    return p ? static_cast<sizeT>(p - base) : NPOS;
}

sizeT str::rfind(const str &sub, sizeT pos) const {
    const sizeT thisLen = length();
    const sizeT subLen  = sub.length();
    if (subLen == 0) return (pos < thisLen) ? pos : thisLen;
    if (subLen > thisLen) return NPOS;
    if (pos > thisLen - subLen) pos = thisLen - subLen;

    const char* base   = cStr();
    const char* needle = sub.cStr();
    for (sizeT i = pos + 1; i-- > 0; ) {
        if (std::memcmp(base + i, needle, subLen) == 0) return i;
    }
    return NPOS;
}

sizeT str::rfind(char c, sizeT pos) const {
    const sizeT thisLen = length();
    if (thisLen == 0) return NPOS;
    if (pos >= thisLen) pos = thisLen - 1;
    const char* base = cStr();
    for (sizeT i = pos + 1; i-- > 0; ) {
        if (base[i] == c) return i;
    }
    return NPOS;
}

// ---------------------------------------------------------------------------
// Replace
// ---------------------------------------------------------------------------

str str::replace(sizeT pos, sizeT count, const str &with) const {
    const sizeT thisLen = length();
    if (pos > thisLen) pos = thisLen;
    if (count > thisLen - pos) count = thisLen - pos;
    const sizeT withLen = with.length();
    const sizeT tailLen = thisLen - pos - count;
    std::string out;
    out.reserve(pos + withLen + tailLen);
    if (pos) out.append(cStr(), pos);
    if (withLen) out.append(with.cStr(), withLen);
    if (tailLen) out.append(cStr() + pos + count, tailLen);
    return fromRaw(out.data(), out.size());
}

str str::replace(const str &from, const str &to) const {
    const sizeT fromLen = from.length();
    if (fromLen == 0) return *this;

    const sizeT thisLen = length();
    sizeT hits = 0, pos = 0;
    while (true) {
        const sizeT hit = find(from, pos);
        if (hit == NPOS) break;
        hits++;
        pos = hit + fromLen;
    }
    if (hits == 0) return *this;

    std::string out;
    const sizeT toLen = to.length();
    out.reserve(thisLen + hits * toLen - hits * fromLen);
    pos = 0;
    while (true) {
        const sizeT hit = find(from, pos);
        if (hit == NPOS) {
            if (thisLen > pos) out.append(cStr() + pos, thisLen - pos);
            break;
        }
        if (hit > pos) out.append(cStr() + pos, hit - pos);
        if (toLen) out.append(to.cStr(), toLen);
        pos = hit + fromLen;
    }
    return fromRaw(out.data(), out.size());
}

// ---------------------------------------------------------------------------
// Counting / splitting
// ---------------------------------------------------------------------------

sizeT str::count(char c) const {
    const char* base = cStr();
    const char* end = base + length();
    const char* p = base;
    sizeT cnt = 0;
    while (p < end) {
        const char* hit = static_cast<const char*>(
            std::memchr(p, c, static_cast<sizeT>(end - p))
        );
        if (!hit) break;
        cnt++;
        p = hit + 1;
    }
    return cnt;
}
sizeT str::count(const str &sub) const {
    const sizeT subLen = sub.length();
    if (subLen == 0) return length() + 1;
    sizeT cnt = 0, pos = 0;
    while (true) {
        const sizeT hit = find(sub, pos);
        if (hit == NPOS) break;
        cnt++;
        pos = hit + subLen;
    }
    return cnt;
}
sizeT str::countOverlapping(const str &sub) const {
    const sizeT subLen = sub.length();
    if (subLen == 0) return length() + 1;
    sizeT cnt = 0, pos = 0;
    while (true) {
        const sizeT hit = find(sub, pos);
        if (hit == NPOS) break;
        cnt++;
        pos = hit + 1;
    }
    return cnt;
}

sizeT str::countSplits(char delim) const {
    return count(delim) + 1;
}
sizeT str::countSplits(const str &delim) const {
    const sizeT dLen = delim.length();
    if (dLen == 0) return 1;
    return count(delim) + 1;
}

::es::arr<str> str::split() const {
    ::es::arr<str> result;
    result.emplace(cStr(), length());
    return result;
}

::es::arr<str> str::split(char delim) const {
    ::es::arr<str> result;
    const char* base = cStr();
    const char* end = base + length();
    const char* p = base;
    while (true) {
        const char* hit = static_cast<const char*>(
            std::memchr(p, delim, static_cast<size_t>(end - p))
        );
        if (!hit) {
            result.emplace(p, static_cast<sizeT>(end - p));
            break;
        }
        result.emplace(p, static_cast<sizeT>(hit - p));
        p = hit + 1;
    }
    return result;
}

::es::arr<str> str::split(str delim) const {
    ::es::arr<str> result;
    const sizeT dLen = delim.length();
    if (dLen == 0) {
        result.emplace(cStr(), length());
        return result;
    }
    const sizeT thisLen = length();
    sizeT pos = 0;
    while (true) {
        const sizeT hit = find(delim, pos);
        if (hit == NPOS) {
            result.emplace(cStr() + pos, thisLen - pos);
            break;
        }
        result.emplace(cStr() + pos, hit - pos);
        pos = hit + dLen;
    }
    return result;
}

// ---------------------------------------------------------------------------
// Predicates / trimming
// ---------------------------------------------------------------------------

bool str::isEmpty() const {
    return length() == 0;
}

char str::charAt(sizeT index) const {
    if (index >= length()) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String index is out of bounds",
            __FILE__, __LINE__
        );
    }
    return cStr()[index];
}

bool str::startsWith(const str &prefix) const {
    const sizeT pLen = prefix.length();
    if (pLen > length()) return false;
    return pLen == 0 || std::memcmp(cStr(), prefix.cStr(), pLen) == 0;
}
bool str::endsWith(const str &suffix) const {
    const sizeT sLen = suffix.length();
    const sizeT thisLen = length();
    if (sLen > thisLen) return false;
    return sLen == 0 ||
        std::memcmp(cStr() + (thisLen - sLen), suffix.cStr(), sLen) == 0;
}
bool str::contains(const str &sub) const { return find(sub) != NPOS; }
bool str::contains(char c) const { return find(c) != NPOS; }

str str::trim() const {
    const char* base = cStr();
    const sizeT len = length();
    sizeT start = 0, end = len;
    while (start < end && std::isspace(static_cast<unsigned char>(base[start]))) start++;
    while (end > start && std::isspace(static_cast<unsigned char>(base[end - 1]))) end--;
    if (start == 0 && end == len) return *this;
    return fromRaw(base + start, end - start);
}
str str::trimLeft() const {
    const char* base = cStr();
    const sizeT len = length();
    sizeT start = 0;
    while (start < len && std::isspace(static_cast<unsigned char>(base[start]))) start++;
    if (start == 0) return *this;
    return fromRaw(base + start, len - start);
}
str str::trimRight() const {
    const char* base = cStr();
    const sizeT len = length();
    sizeT end = len;
    while (end > 0 && std::isspace(static_cast<unsigned char>(base[end - 1]))) end--;
    if (end == len) return *this;
    return fromRaw(base, end);
}

// ---------------------------------------------------------------------------
// Transformations
// ---------------------------------------------------------------------------

str str::reverse() const {
    const sizeT n = length();
    if (n <= 1) return *this;
    std::string out(n, '\0');
    const char* src = cStr();
    for (sizeT i = 0; i < n; ++i) out[i] = src[n - 1 - i];
    return fromRaw(out.data(), out.size());
}

str str::repeat(sizeT times) const {
    if (times == 0) return str();
    const sizeT srcLen = length();
    if (srcLen == 0) return *this;
    if (times > std::numeric_limits<sizeT>::max() / srcLen) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String repeat size overflow",
            __FILE__, __LINE__
        );
    }
    const sizeT n = srcLen * times;
    std::string out;
    out.reserve(n);
    const char* src = cStr();
    for (sizeT i = 0; i < times; ++i) out.append(src, srcLen);
    return fromRaw(out.data(), out.size());
}

str str::concat(const str &other) const {
    const sizeT a = length();
    const sizeT b = other.length();
    if (a == 0) return other;
    if (b == 0) return *this;
    std::string out;
    out.reserve(a + b);
    out.append(cStr(), a);
    out.append(other.cStr(), b);
    return fromRaw(out.data(), out.size());
}

str str::operator+(const str &other) const { return concat(other); }
str str::operator+(const char* other) const { return concat(str(other)); }
str str::operator+(char c) const { return concat(str(&c, sizeT(1))); }
str str::operator+(const std::string &other) const { return concat(str(other)); }
str &str::operator+=(const str &other) { *this = concat(other); return *this; }
str &str::operator+=(const char* other) { *this = concat(str(other)); return *this; }
str &str::operator+=(char c) { *this = concat(str(&c, sizeT(1))); return *this; }
str &str::operator+=(const std::string &other) { *this = concat(str(other)); return *this; }

str str::slice(ptrdiff_t start, ptrdiff_t end) const {
    const ptrdiff_t len = static_cast<ptrdiff_t>(length());
    if (start < 0) start += len;
    if (end < 0) end += len;
    if (start < 0) start = 0;
    if (start > len) start = len;
    if (end < 0) end = 0;
    if (end > len) end = len;
    if (end < start) end = start;
    return fromRaw(cStr() + start, static_cast<sizeT>(end - start));
}

int str::compare(const str &other) const {
    const sizeT a = length();
    const sizeT b = other.length();
    const sizeT m = (a < b) ? a : b;
    int cmp = m ? std::memcmp(cStr(), other.cStr(), m) : 0;
    if (cmp != 0) return cmp;
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

bool str::operator<(const str &other) const  { return compare(other) < 0; }
bool str::operator>(const str &other) const  { return compare(other) > 0; }
bool str::operator<=(const str &other) const { return compare(other) <= 0; }
bool str::operator>=(const str &other) const { return compare(other) >= 0; }

str str::insert(sizeT pos, const str &toInsert) const {
    const sizeT thisLen = length();
    if (pos > thisLen) pos = thisLen;
    const sizeT insLen = toInsert.length();
    if (insLen == 0) return *this;
    std::string out;
    out.reserve(thisLen + insLen);
    if (pos) out.append(cStr(), pos);
    out.append(toInsert.cStr(), insLen);
    if (thisLen > pos) out.append(cStr() + pos, thisLen - pos);
    return fromRaw(out.data(), out.size());
}

str str::remove(sizeT pos, sizeT count) const {
    const sizeT thisLen = length();
    if (pos > thisLen) pos = thisLen;
    if (count > thisLen - pos) count = thisLen - pos;
    if (count == 0) return *this;
    std::string out;
    out.reserve(thisLen - count);
    if (pos) out.append(cStr(), pos);
    if (thisLen > pos + count) out.append(cStr() + pos + count, thisLen - pos - count);
    return fromRaw(out.data(), out.size());
}

str str::padLeft(sizeT width, char padChar) const {
    const sizeT thisLen = length();
    if (thisLen >= width) return *this;
    std::string out(width - thisLen, padChar);
    out.append(cStr(), thisLen);
    return fromRaw(out.data(), out.size());
}
str str::padRight(sizeT width, char padChar) const {
    const sizeT thisLen = length();
    if (thisLen >= width) return *this;
    std::string out;
    out.reserve(width);
    out.append(cStr(), thisLen);
    out.append(width - thisLen, padChar);
    return fromRaw(out.data(), out.size());
}

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------

std::string str::toStdString() const {
    return std::string(cStr(), length());
}
int str::toInt() const {
    const std::string s = toStdString();
    return std::atoi(s.c_str());
}
double str::toDouble() const {
    const std::string s = toStdString();
    return std::atof(s.c_str());
}
bool str::toBool() const {
    if (length() == 0) return false;
    const str low = this->lower();
    const char* s = low.cStr();
    const sizeT n = low.length();
    if (n == 1 && s[0] == '0') return false;
    if (n == 5 && std::memcmp(s, "false", 5) == 0) return false;
    if (n == 2 && std::memcmp(s, "no", 2) == 0) return false;
    if (n == 3 && std::memcmp(s, "off", 3) == 0) return false;
    return true;
}

// ---------------------------------------------------------------------------
// any -> str / any helpers defined here to keep include graph acyclic
// ---------------------------------------------------------------------------

any::any(const str& s) {
    rawValue = ::ESLowcode::boxAtom(s.localAtom);
    ::ESLowcode::retainCurrentAtom(s.localAtom);
}
any::any(str&& s) {
    rawValue = ::ESLowcode::boxAtom(s.localAtom);
    // Move the str's owned atom into this any instead of retain+release.
    s.localAtom = 0;
}
any::any(const char* s) {
    str t(s);
    rawValue = ::ESLowcode::boxAtom(t.localAtom);
    t.localAtom = 0;
}
any::any(char* s) {
    str t(s);
    rawValue = ::ESLowcode::boxAtom(t.localAtom);
    t.localAtom = 0;
}
any::any(const char* s, sizeT len) {
    str t(s, len);
    rawValue = ::ESLowcode::boxAtom(t.localAtom);
    t.localAtom = 0;
}
any::any(const ::std::string& s) {
    str t(s);
    rawValue = ::ESLowcode::boxAtom(t.localAtom);
    t.localAtom = 0;
}

str any::asStr() const {
    if (!isAtom()) doraise(InvalidAnyInterpretationError, str());
    return str(rawValue);
}
bool any::tryAsStr(str& out) const {
    if (!isAtom()) return false;
    out = str(rawValue);
    return true;
}

bool any::truthy() const {
    switch (tag()) {
        case ::ESLowcode::TypeTag::nothing:
            return false;
        case ::ESLowcode::TypeTag::boolOrScalar:
            return ::ESLowcode::unboxBool(rawValue);
        case ::ESLowcode::TypeTag::fixNum:
            return ::ESLowcode::unboxFixnum(rawValue) != 0;
        case ::ESLowcode::TypeTag::fltNum:
            return ::ESLowcode::unboxFlt(rawValue) != 0.0;
        case ::ESLowcode::TypeTag::symbol: {
            const str s(rawValue);
            return s.length() != 0;
        }
        case ::ESLowcode::TypeTag::error:
            return ::ESLowcode::unboxError(rawValue) != 0;
        case ::ESLowcode::TypeTag::gcPtr:
            return rawGCPtr() != nullptr;
        case ::ESLowcode::TypeTag::rawOrFFI:
            return ::ESLowcode::unboxForeign(rawValue) != nullptr;
    }
    return false;
}

str any::typeString() const {
    switch (tag()) {
        case ::ESLowcode::TypeTag::nothing:
            return isUndefined() ? "undefined" : "null";
        case ::ESLowcode::TypeTag::boolOrScalar: return "bool";
        case ::ESLowcode::TypeTag::error: return "error";
        case ::ESLowcode::TypeTag::fixNum: return "int";
        case ::ESLowcode::TypeTag::fltNum: return "flt";
        case ::ESLowcode::TypeTag::gcPtr: return "gcPtr";
        case ::ESLowcode::TypeTag::rawOrFFI: return "rawObject";
        case ::ESLowcode::TypeTag::symbol: return "str";
    }
    return "unknown";
}
str any::typeName() const {
    return typeString();
}

str any::toString() const {
    std::ostringstream oss;
    oss << *this;
    return str(oss.str());
}

namespace {
std::string escapeString(const char* data, sizeT len) {
    std::string out;
    out.reserve(len + 2);
    out.push_back('"');
    static const char hex[] = "0123456789abcdef";
    for (sizeT i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(data[i]);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c >= 0x20 && c < 0x7f) {
                    out.push_back(static_cast<char>(c));
                } else {
                    out += "\\x";
                    out.push_back(hex[(c >> 4) & 0xF]);
                    out.push_back(hex[c & 0xF]);
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}
}

str any::repr() const {
    std::ostringstream oss;
    switch (tag()) {
        case ::ESLowcode::TypeTag::nothing:
            return isUndefined() ? "undefined" : "null";
        case ::ESLowcode::TypeTag::boolOrScalar:
            return ::ESLowcode::unboxBool(rawValue) ? "true" : "false";
        case ::ESLowcode::TypeTag::fixNum:
            return ::std::to_string(::ESLowcode::unboxFixnum(rawValue));
        case ::ESLowcode::TypeTag::fltNum: {
            oss << ::std::setprecision(::std::numeric_limits<flt>::max_digits10)
                << ::ESLowcode::unboxFlt(rawValue);
            return str(oss.str());
        }
        case ::ESLowcode::TypeTag::error: {
            const uint64_t id = ::ESLowcode::unboxError(rawValue);
            oss << "error(" << id << ")";
            return str(oss.str());
        }
        case ::ESLowcode::TypeTag::symbol: {
            const str s(rawValue);
            const std::string escaped = escapeString(s.cStr(), s.length());
            return str(escaped);
        }
        case ::ESLowcode::TypeTag::gcPtr:
            oss << "gcPtr(0x" << std::hex
                << reinterpret_cast<uintptr_t>(rawGCPtr()) << ")";
            return str(oss.str());
        case ::ESLowcode::TypeTag::rawOrFFI:
            oss << "foreign(0x" << std::hex
                << reinterpret_cast<uintptr_t>(::ESLowcode::unboxForeign(rawValue))
                << ")";
            return str(oss.str());
    }
    return "unknown";
}

std::ostream& operator<<(std::ostream& os, const any& value) {
    switch (value.tag()) {
        case ::ESLowcode::TypeTag::nothing:
            return os << (value.isUndefined() ? "undefined" : "null");
        case ::ESLowcode::TypeTag::boolOrScalar:
            return os << (::ESLowcode::unboxBool(value.raw()) ? "true" : "false");
        case ::ESLowcode::TypeTag::fixNum:
            return os << ::ESLowcode::unboxFixnum(value.raw());
        case ::ESLowcode::TypeTag::fltNum: {
            const auto oldPrecision = os.precision();
            os << ::std::setprecision(::std::numeric_limits<flt>::max_digits10)
               << ::ESLowcode::unboxFlt(value.raw());
            os.precision(oldPrecision);
            return os;
        }
        case ::ESLowcode::TypeTag::error: {
            const uint64_t id = ::ESLowcode::unboxError(value.raw());
            const error e = ::getErrorById(static_cast<int>(id));
            if (e && e->message) {
                return os << "error(" << id << "): " << e->message;
            }
            return os << "error(" << id << ")";
        }
        case ::ESLowcode::TypeTag::symbol: {
            const str s(value.raw());
            os.write(s.cStr(), static_cast<::std::streamsize>(s.length()));
            return os;
        }
        case ::ESLowcode::TypeTag::gcPtr: {
            const auto oldFlags = os.flags();
            os << "gcPtr(0x" << ::std::hex
               << reinterpret_cast<uintptr_t>(value.asGCPtrRaw()) << ")";
            os.flags(oldFlags);
            return os;
        }
        case ::ESLowcode::TypeTag::rawOrFFI: {
            const auto oldFlags = os.flags();
            os << "foreign(0x" << ::std::hex
               << reinterpret_cast<uintptr_t>(
                      ::ESLowcode::unboxForeign(value.raw()))
               << ")";
            os.flags(oldFlags);
            return os;
        }
    }
    return os;
}

std::istream& operator>>(std::istream& is, any& value) {
    std::string token;
    if (!(is >> token)) return is;

    if (token == "null" || token == "nil") {
        value = any();
        return is;
    }
    if (token == "undefined") {
        value = any::makeUndefined();
        return is;
    }
    if (token == "true") {
        value = any(true);
        return is;
    }
    if (token == "false") {
        value = any(false);
        return is;
    }

    // Integer first.
    {
        errno = 0;
        char* end = nullptr;
        const long long parsed = std::strtoll(token.c_str(), &end, 10);
        if (end == token.c_str() + token.size() && end != token.c_str() &&
            errno != ERANGE) {
            value = any(static_cast<more>(parsed));
            return is;
        }
    }
    // Then floating point.
    {
        errno = 0;
        char* end = nullptr;
        const double parsed = std::strtod(token.c_str(), &end);
        if (end == token.c_str() + token.size() && end != token.c_str() &&
            errno != ERANGE) {
            value = any(parsed);
            return is;
        }
    }
    // Fallback: string token.
    value = any(str(token));
    return is;
}

std::ostream& operator<<(std::ostream& os, const str& value) {
    os.write(value.cStr(), static_cast<::std::streamsize>(value.length()));
    return os;
}

std::istream& operator>>(std::istream& is, str& value) {
    std::string token;
    if (is >> token) {
        value = str(token);
    }
    return is;
}