#include "strings/str.h"

using namespace std;

// STUFF

stuff::tempStr str::makeBoxed(char* s) const {
    const size_t length = strlen(s);
    if (length < 4) {
        atom local = ::ESLowcode::charToAtom(s);
        auto tagged = ::ESLowcode::boxAtom(local);
        return stuff::tempStr(tagged, local, length);
    } else {
        atom local = ::es::getThread()->getALAR()->staridize(s, length);
        auto tagged = ::ESLowcode::boxAtom(local);
        return stuff::tempStr(tagged, local, length);
    }
}

// CONSTRUCTORS

str::str() {
    stuff::tempStr t = this->makeBoxed("");
    this->unpack(t);
}
str::str(const char* s) {
    size_t len = strlen(s);
    char unconst[len];
    memcpy(unconst, s, len);
    stuff::tempStr t = this->makeBoxed(unconst);
    unpack(t);
}
str::str(const char* s, sizeT len) {
    char unconst[len];
    memcpy(unconst, s, len);
    stuff::tempStr t = this->makeBoxed(unconst);
    unpack(t);
}
str::str(char* s) {
    stuff::tempStr t = this->makeBoxed(s);
    this->unpack(t);
}
str::str(string s) {
    stuff::tempStr t = this->makeBoxed(s.data());
    this->unpack(t);
}
str::str(::ESLowcode::taggedValue v) {
    auto type = ::ESLowcode::extractTag(v);
    switch (type) {
        case ::ESLowcode::TypeTag::symbol:
            atom a = ::ESLowcode::unboxAtom(v);
            char buffer[8] = {};
            ::ESLowcode::atomToBufferChar(a, buffer, 8);
            auto tra = stuff::tempStr(v, a, strlen(buffer));
            this->unpack(tra);
            break;
        default:
            stuff::tempStr t = this->makeBoxed("");
            this->unpack(t);
            break;
    }
}
str::str(any val) {
    str(val.getRaw());
}

// OPERATORS
// =
str &str::operator=(str other) {
    const char* s = other.cStr();
    size_t len = strlen(s);
    char unconst[len];
    memcpy(unconst, s, len);
    stuff::tempStr t = this->makeBoxed(unconst);
    unpack(t);
    return *this;
}
str &str::operator=(any other) {
    ::ESLowcode::taggedValue v = other.getRaw();
    auto type = ::ESLowcode::extractTag(v);
    switch (type) {
        case ::ESLowcode::TypeTag::symbol:
            atom a = ::ESLowcode::unboxAtom(v);
            char buffer[8] = {};
            ::ESLowcode::atomToBufferChar(a, buffer, 8);
            auto tra = stuff::tempStr(v, a, strlen(buffer));
            this->unpack(tra);
            break;
        default:
            stuff::tempStr t = this->makeBoxed("");
            this->unpack(t);
            break;
    }
    return *this;
}
str &str::operator=(const char* s) {
    size_t len = strlen(s);
    char unconst[len];
    memcpy(unconst, s, len);
    stuff::tempStr t = this->makeBoxed(unconst);
    unpack(t);
    return *this;
}
str &str::operator=(char* s) {
    size_t len = strlen(s);
    char unconst[len];
    memcpy(unconst, s, len);
    stuff::tempStr t = this->makeBoxed(unconst);
    unpack(t);
    return *this;
}

// ==
bool str::operator==(const str &other) const {
    return (other.localAtom == other.localAtom);
}
bool str::operator==(char* other) const {
    sizeT otherLen = strlen(other);
    return (
        (otherLen == this->length()) &&
        (memcmp(other, this->cStr(), otherLen))
    );
}
bool str::operator==(const char* other) const {
    sizeT otherLen = strlen(other);
    return (
        (otherLen == this->length()) &&
        (memcmp(other, this->cStr(), otherLen) == otherLen)
    );
}
bool str::operator==(string &other) const {
    sizeT otherLen = other.length();
    return (
        (otherLen == this->length()) &&
        (memcmp(other.data(), this->cStr(), otherLen) == otherLen)
    );
}

// !=
bool str::operator!=(str &other) const {
    return !(*this == other);
}

bool str::operator!=(char* other) const {
    return !(*this == other);
}

bool str::operator!=(const char* other) const {
    return !(*this == other);
}

bool str::operator!=(string &other) const {
    return !(*this == other);
}

// strObj[i]
char str::operator[](sizeT index) {
    if (index >= length()) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String index is out of bounds",
            __FILE__,
            __LINE__ - 6
        );
    }
    return cStr()[index];
}

// FUNCTIONS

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

str str::substr(sizeT position, sizeT charCount = 1) {
    sizeT slen = length();
    if (position > slen || position + charCount - 1 > slen) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String index is out of bounds",
            __FILE__,
            __LINE__ - 6
        );
    }
    const char* cStr = this->cStr();
    const char* newStrBuffer = cStr + position;
    
    return str(newStrBuffer);        
}

str str::upper() {
    sizeT slen = length();
    const char* cStr = this->cStr();
    char newStrBuffer[slen];

    for (sizeT i=0; i < slen; i++) {
        newStrBuffer[i] = toupper(cStr[i]);
    }

    return str(newStrBuffer);
}
str str::upper() const {
    sizeT slen = length();
    const char* cStr = this->cStr();
    char newStrBuffer[slen];

    for (sizeT i=0; i < slen; i++) {
        newStrBuffer[i] = toupper(cStr[i]);
    }

    return str(newStrBuffer);
}

str str::lower() {
    sizeT slen = length();
    const char* cStr = this->cStr();
    char newStrBuffer[slen];

    for (sizeT i=0; i < slen; i++) {
        newStrBuffer[i] = tolower(cStr[i]);
    }

    return str(newStrBuffer);
}
str str::lower() const {
    sizeT slen = length();
    const char* cStr = this->cStr();
    char newStrBuffer[slen];

    for (sizeT i=0; i < slen; i++) {
        newStrBuffer[i] = tolower(cStr[i]);
    }

    return str(newStrBuffer);
}

sizeT str::find(const str &sub, sizeT pos = 0) const {
    const sizeT subLen = sub.length();
    if (subLen == 1) {
        return this->find(sub.cStr()[0], pos); 
    }
    const sizeT thisLen = this->length();
    
    if (pos > thisLen || subLen > thisLen - pos) return NPOS;
    if (subLen == 0) return pos;

    const char* base = cStr();
    const char* haystack = base + pos;
    const char* haystackEnd = base + thisLen;
    const char* needle = sub.cStr();
    const char* needleEnd = needle +subLen;

    const char* it;

    
    if (subLen < 8) {
        it = search(haystack, haystackEnd, needle, needleEnd);
    } else {
        it = search(haystack, haystackEnd, boyer_moore_searcher(needle, needleEnd));
    }

    return (it == haystackEnd) ? NPOS : static_cast<sizeT>(it - base);
}
sizeT str::find(char c, sizeT pos = 0) const {
    const sizeT thisLen = length();

    if (pos >= thisLen) return NPOS;

    const char* p = static_cast<const char*>(memchr(cStr() + pos, c, thisLen - pos));

    return p ? static_cast<sizeT>(p - cStr()) : NPOS;
}

str str::replace(sizeT pos, sizeT count, const str &with) const {
    const sizeT thisLen = length();

    if (pos > thisLen) pos = thisLen;
    if (count > thisLen - pos) count = thisLen-pos;

    const sizeT withLen = with.length();
    const sizeT tailLen = thisLen - pos - count;
    const sizeT newLen = pos + withLen + tailLen;

    char* out = static_cast<char*>(::es::getThread()->getTLAB()->alloc(newLen));
    char* dst = out;

    memcpy(dst, cStr(), pos);
    dst += pos;
    if (withLen) {
        memcpy(dst, with.cStr(), withLen);
        dst += withLen;
    }
    if (tailLen) {
        memcpy(dst, cStr() + pos + count, tailLen);
        dst += tailLen;
    }

    str result = str(out, newLen);

    ::es::getThread()->getTLAB()->free(out);

    return result;
}
str str::replace(const str &from, const str &to) const {
    const sizeT thisLen = length();
    const sizeT fromLen = from.length();
    const sizeT toLen = to.length();

    if (fromLen == 0) return *this;

    sizeT hits = 0, pos = 0;
    while (true) {
        const sizeT hit = find(from, pos);
        if (hit == NPOS) break;
        hits++;
        pos = hit + fromLen;
    }
    if (hits == 0) return *this;

    const sizeT newLen = thisLen - hits * fromLen + hits * toLen;

    char* out = static_cast<char*>(::es::getThread()->getTLAB()->alloc(newLen));
    char* dst = out;
    const char* src = cStr();
    const char* repl = to.cStr();

    pos = 0;
    while (true) {
        const sizeT hit = find(from, pos);

        if (hit == NPOS) {
            const sizeT tail = thisLen - pos;
            if (tail) { memcpy(dst, src + pos, tail); dst += tail; }
            break;
        }

        const sizeT chunk = hit - pos;

        if (chunk) {
            memcpy(dst, src + pos, chunk);
            dst += chunk;
        }
        if (toLen) {
            memcpy(dst, repl, toLen);
            dst += toLen;
        }

        pos = hit + fromLen;
    }

    str result = str(out, newLen);

    ::es::getThread()->getTLAB()->free(out);
    return result;
}

sizeT str::count(char c) const {
    const char* base = cStr();
    const char* p = base;
    const char* end = base + length();
    sizeT cnt = 0;

    while (p < end) {
        const char* hit = static_cast<const char*>(
            memchr(p, c, static_cast<sizeT>(end - p))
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

    sizeT cnt = 0;
    sizeT pos = 0;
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

    sizeT cnt = 0;
    sizeT pos = 0;
    while (true) {
        const sizeT hit = find(sub, pos);
        if (hit == NPOS) break;
        cnt++;
        pos = hit + 1;
    }

    return cnt;
}

sizeT str::countSplits(char delim) const {
    const char* base = cStr();
    const char* p = base;
    const char* end = base + length();
    sizeT cnt = 0;

    while (p < end) {
        const char* hit = static_cast<const char*>(
            memchr(p, delim, static_cast<sizeT>(end - p))
        );
        if (!hit) break;
        cnt++;
        p = hit + 1;
    }

    return cnt + 1;
}
sizeT str::countSplits(const str &delim) const {
    const sizeT dLen = delim.length();
    if (dLen == 0) return 1;

    sizeT cnt = 0, pos = 0;
    while (true) {
        const sizeT hit = find(delim, pos);
        if (hit == NPOS) break;
        cnt++;
        pos = hit + dLen;
    }

    return cnt + 1;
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
            memchr(p, delim, static_cast<size_t>(end - p))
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
    
    if (delim.length() == 0) {
        result.emplace(cStr(), length());
        return result;
    }

    const char* base = cStr();
    const char* end = base + length();
    const char* p = base;
    
    const char* dStr = delim.cStr();
    sizeT dLen = delim.length();

    while (p < end) {
        const char* hit = nullptr;
        const char* search_end = end - dLen + 1;

        for (const char* curr = p; curr <= search_end; ++curr) {
            if (curr[0] == dStr[0] && memcmp(curr, dStr, dLen) == 0) {
                hit = curr;
                break;
            }
        }

        if (!hit) {
            result.emplace(p, static_cast<sizeT>(end - p));
            break;
        }

        result.emplace(p, static_cast<sizeT>(hit - p));
        
        p = hit + dLen;
    }

    return result;
}

// ---- private helpers ----

str str::fromRaw(const char* data, sizeT n) const {
    if (n == 0) return str();

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(n + 1));
    memcpy(buf, data, n);
    buf[n] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);

    return str(temp);
}

// ---- isEmpty / charAt ----

bool str::isEmpty() const {
    return length() == 0;
}

char str::charAt(sizeT index) const {
    if (index >= length()) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String index is out of bounds",
            __FILE__,
            __LINE__ - 6
        );
    }
    return cStr()[index];
}

// ---- rfind ----

sizeT str::rfind(const str &sub, sizeT pos) const {
    const sizeT thisLen = length();
    const sizeT subLen  = sub.length();

    if (subLen == 0) return (pos < thisLen) ? pos : thisLen;
    if (subLen > thisLen) return NPOS;

    if (pos == NPOS || pos > thisLen - subLen) {
        pos = thisLen - subLen;
    }

    const char* base   = cStr();
    const char* needle = sub.cStr();

    sizeT i = pos;
    while (true) {
        if (memcmp(base + i, needle, subLen) == 0) return i;
        if (i == 0) return NPOS;
        --i;
    }
}

sizeT str::rfind(char c, sizeT pos) const {
    const sizeT thisLen = length();
    if (thisLen == 0) return NPOS;

    if (pos == NPOS || pos >= thisLen) pos = thisLen - 1;

    const char* base = cStr();
    sizeT i = pos;
    while (true) {
        if (base[i] == c) return i;
        if (i == 0) return NPOS;
        --i;
    }
}

// ---- startsWith / endsWith / contains ----

bool str::startsWith(const str &prefix) const {
    const sizeT pLen = prefix.length();
    if (pLen > length()) return false;
    return memcmp(cStr(), prefix.cStr(), pLen) == 0;
}

bool str::endsWith(const str &suffix) const {
    const sizeT sLen    = suffix.length();
    const sizeT thisLen = length();
    if (sLen > thisLen) return false;
    return memcmp(cStr() + (thisLen - sLen), suffix.cStr(), sLen) == 0;
}

bool str::contains(const str &sub) const {
    return find(sub) != NPOS;
}

bool str::contains(char c) const {
    return find(c) != NPOS;
}

// ---- trim / trimLeft / trimRight ----

str str::trim() const {
    const char* base = cStr();
    const sizeT len  = length();

    sizeT start = 0;
    sizeT end   = len;

    while (start < end && isspace(static_cast<unsigned char>(base[start]))) start++;
    while (end > start && isspace(static_cast<unsigned char>(base[end - 1]))) end--;

    if (start == 0 && end == len) return *this;

    return fromRaw(base + start, end - start);
}

str str::trimLeft() const {
    const char* base = cStr();
    const sizeT len  = length();

    sizeT start = 0;
    while (start < len && isspace(static_cast<unsigned char>(base[start]))) start++;

    if (start == 0) return *this;
    return fromRaw(base + start, len - start);
}

str str::trimRight() const {
    const char* base = cStr();
    const sizeT len  = length();

    sizeT end = len;
    while (end > 0 && isspace(static_cast<unsigned char>(base[end - 1]))) end--;

    if (end == len) return *this;
    return fromRaw(base, end);
}

// ---- reverse / repeat ----

str str::reverse() const {
    const sizeT n = length();
    if (n <= 1) return *this;

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(n + 1));
    const char* src = cStr();
    for (sizeT i = 0; i < n; i++) {
        buf[i] = src[n - 1 - i];
    }
    buf[n] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

str str::repeat(sizeT times) const {
    if (times == 0) return str();

    const sizeT srcLen = length();
    const sizeT n      = srcLen * times;

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(n + 1));
    const char* src = cStr();
    for (sizeT i = 0; i < times; i++) {
        memcpy(buf + i * srcLen, src, srcLen);
    }
    buf[n] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

// ---- concat / operator+ / operator+= ----

str str::concat(const str &other) const {
    const sizeT a = length();
    const sizeT b = other.length();
    const sizeT n = a + b;

    if (n == 0) return str();

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(n + 1));
    memcpy(buf, cStr(), a);
    memcpy(buf + a, other.cStr(), b);
    buf[n] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

str str::operator+(const str &other) const {
    return concat(other);
}

str str::operator+(const char* other) const {
    return concat(str(other));
}

str &str::operator+=(const str &other) {
    *this = concat(other);
    return *this;
}

str &str::operator+=(const char* other) {
    *this = concat(str(other));
    return *this;
}

str &str::operator+=(char c) {
    char buf[2] = { c, '\0' };
    *this = concat(str(buf));
    return *this;
}

// ---- slice ----

str str::slice(ptrdiff_t start, ptrdiff_t end) const {
    const ptrdiff_t len = static_cast<ptrdiff_t>(length());

    if (start < 0) start += len;
    if (end   < 0) end   += len;

    if (start < 0)   start = 0;
    if (start > len) start = len;
    if (end   < 0)   end   = 0;
    if (end   > len) end   = len;
    if (end   < start) end = start;

    return fromRaw(cStr() + start, static_cast<sizeT>(end - start));
}

// ---- compare ----

int str::compare(const str &other) const {
    const sizeT a = length();
    const sizeT b = other.length();
    const sizeT m = (a < b) ? a : b;

    int cmp = memcmp(cStr(), other.cStr(), m);
    if (cmp != 0) return cmp;
    if (a < b) return -1;
    if (a > b) return  1;
    return 0;
}

bool str::operator<(const str &other)  const { return compare(other) <  0; }
bool str::operator>(const str &other)  const { return compare(other) >  0; }
bool str::operator<=(const str &other) const { return compare(other) <= 0; }
bool str::operator>=(const str &other) const { return compare(other) >= 0; }

// ---- insert / remove ----

str str::insert(sizeT pos, const str &toInsert) const {
    const sizeT thisLen = length();
    if (pos > thisLen) pos = thisLen;

    const sizeT insLen = toInsert.length();
    const sizeT newLen = thisLen + insLen;

    if (insLen == 0) return *this;

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(newLen + 1));
    memcpy(buf, cStr(), pos);
    memcpy(buf + pos, toInsert.cStr(), insLen);
    memcpy(buf + pos + insLen, cStr() + pos, thisLen - pos);
    buf[newLen] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

str str::remove(sizeT pos, sizeT count) const {
    const sizeT thisLen = length();
    if (pos > thisLen) pos = thisLen;
    if (count > thisLen - pos) count = thisLen - pos;

    if (count == 0) return *this;

    const sizeT newLen = thisLen - count;
    if (newLen == 0) return str();

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(newLen + 1));
    memcpy(buf, cStr(), pos);
    memcpy(buf + pos, cStr() + pos + count, thisLen - pos - count);
    buf[newLen] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

// ---- padLeft / padRight ----

str str::padLeft(sizeT width, char padChar) const {
    const sizeT thisLen = length();
    if (thisLen >= width) return *this;

    const sizeT padLen = width - thisLen;

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(width + 1));
    memset(buf, padChar, padLen);
    memcpy(buf + padLen, cStr(), thisLen);
    buf[width] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

str str::padRight(sizeT width, char padChar) const {
    const sizeT thisLen = length();
    if (thisLen >= width) return *this;

    const sizeT padLen = width - thisLen;

    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(width + 1));
    memcpy(buf, cStr(), thisLen);
    memset(buf + thisLen, padChar, padLen);
    buf[width] = '\0';

    stuff::tempStr temp = this->makeBoxed(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return str(temp);
}

// ---- toStdString / toInt / toDouble / toBool ----

std::string str::toStdString() const {
    return std::string(cStr(), length());
}

int str::toInt() const {
    const sizeT n = length();
    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(n + 1));
    memcpy(buf, cStr(), n);
    buf[n] = '\0';
    int result = atoi(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return result;
}

double str::toDouble() const {
    const sizeT n = length();
    char* buf = static_cast<char*>(::es::getThread()->getTLAB()->alloc(n + 1));
    memcpy(buf, cStr(), n);
    buf[n] = '\0';
    double result = atof(buf);
    ::es::getThread()->getTLAB()->free(buf);
    return result;
}

bool str::toBool() const {
    if (length() == 0) return false;

    str low = this->lower();
    const char* s = low.cStr();
    const sizeT n = low.length();

    if (n == 1 && s[0] == '0')                    return false;
    if (n == 5 && memcmp(s, "false", 5) == 0)    return false;
    if (n == 2 && memcmp(s, "no", 2) == 0)       return false;
    if (n == 3 && memcmp(s, "off", 3) == 0)      return false;

    return true;
}