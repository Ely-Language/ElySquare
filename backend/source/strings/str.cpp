#include "strings/str.h"

using namespace std;

// STUFF

stuff::tempStr str::makeBoxed(char* s) const {
    const size_t length = strlen(s);
    if (length < 4) {
        atom local = ::ESLowcode::charToAtom(s);
        auto tagged = ::ESLowcode::boxAtom(local);
        return stuff::tempStr(tagged, local, length);
    } else if (length < 8) {
        atom local = ::es::getThread()->getALAR()->staridize(s, length);
        auto tagged = ::ESLowcode::boxSSO(s, length);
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
        case ::ESLowcode::TypeTag::ssoStr:
            char buffer[8] = {};
            ::ESLowcode::unboxSSOString(v, buffer);
            auto trs = this->makeBoxed(buffer);
            this->unpack(trs);
            break;
        case ::ESLowcode::TypeTag::symbol:
            atom a = ::ESLowcode::unboxAtom(v);
            char bufferOfStrRepr[8] = {};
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
        case ::ESLowcode::TypeTag::ssoStr:
            char buffer[8] = {};
            ::ESLowcode::unboxSSOString(v, buffer);
            auto trs = this->makeBoxed(buffer);
            this->unpack(trs);
            break;
        case ::ESLowcode::TypeTag::symbol:
            atom a = ::ESLowcode::unboxAtom(v);
            char bufferOfStrRepr[8] = {};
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

::es::dynIter<char> str::split() const {
    const sizeT len = length();
    void* arrPtr = ::es::getThread()->getTLAB()->alloc(sizeof(char) * len);
    char* arr = new (arrPtr) char[len];
    const char* raw = cStr();

    for (sizeT i; i < len; i++) {
        arr[i] = raw[i];
    }

    ::es::dynIter<char> iter(len, *arr);

    ::es::getThread()->getTLAB()->destroy(arr);
    return iter;
}
::es::dynIter<str> str::split(char delim) const {
    const sizeT len = length();
    const sizeT countOfSplits = countSplits(delim);

    void* arrPtr = ::es::getThread()->getTLAB()->alloc(sizeof(str) * countOfSplits);
    str* arr = new (arrPtr) str[countOfSplits]();

    const char* base = cStr();
    const char* p = base;
    const char* end = base + len;
    sizeT start = 0, k = 0;

    while (p < end) {
        const char* hit = static_cast<const char*>(
            memchr(p, delim, static_cast<sizeT>(end - p))
        );

        if (!hit) break;

        const sizeT i = static_cast<sizeT>(hit - base);
        arr[k++] = { base + start, i - start };
        start = i + 1;
        p = hit + 1;
    }
    arr[k++] = { base + start, len - start };

    ::es::dynIter iter(len, *arr);

    ::es::getThread()->getTLAB()->free(arr);

    return iter;
}
::es::dynIter<str> str::split(str delim) const {
    const char* cDelim = delim.cStr();
    const sizeT len = length();
    const sizeT countOfSplits = countSplits(delim);

    void* arrPtr = ::es::getThread()->getTLAB()->alloc(sizeof(str) * countOfSplits);
    str* arr = new (arrPtr) str[countOfSplits]();

    const char* base = cStr();
    const char* p = base;
    const char* end = base + len;
    sizeT start = 0, k = 0;

    while (p < end) {
        const char* hit = static_cast<const char*>(
            memchr(p, *cDelim, static_cast<sizeT>(end - p))
        );

        if (!hit) break;

        const sizeT i = static_cast<sizeT>(hit - base);
        arr[k++] = { base + start, i - start };
        start = i + 1;
        p = hit + 1;
    }
    arr[k++] = { base + start, len - start };

    ::es::dynIter iter(len, *arr);

    ::es::getThread()->getTLAB()->free(arr);

    return iter;
}
