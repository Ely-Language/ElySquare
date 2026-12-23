// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "errors/panic.h"
#include "meta/meta_arena.h"
#include "threads/context.h"

#include "meta/starid.h"

#include <cstring>

namespace ESLowcode {

ALAR::ALAR(::ESLowcode::MetaArena* arenaCreatingIn, uint starIDMaxCount) {
    if (arenaCreatingIn == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::InternalError,
            "Couldn't create ALAR for Thread: there is no arena for it",
            __FILE__,
            __LINE__
        );
    }
    if (starIDMaxCount == 0) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::InternalError,
            "Couldn't create ALAR with zero capacity",
            __FILE__,
            __LINE__
        );
    }

    const sizeT arenaStarIDSize = sizeof(ALAR::StarPlace) * starIDMaxCount;
    const sizeT hashCacheSize = sizeof(umore) * starIDMaxCount;

    void* ptr = arenaCreatingIn->metalloc(
        sizeof(::ESLowcode::MetaArena),
        alignof(::ESLowcode::MetaArena)
    );
    if (ptr == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Couldn't create ALAR for Thread: there is no memory",
            __FILE__,
            __LINE__
        );
    }

    this->arena = new(ptr) ::ESLowcode::MetaArena(arenaStarIDSize * 4 + 4096, false);

    void* placeListPtr = this->arena->metalloc(
        arenaStarIDSize, alignof(StarPlace)
    );
    if (placeListPtr == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Couldn't create ALAR for Thread: there is no memory",
            __FILE__,
            __LINE__
        );
    }
    this->placelist = new (placeListPtr) StarPlace[starIDMaxCount]();

    void* hashCachePtr = this->arena->metalloc(
        hashCacheSize, alignof(umore)
    );
    if (hashCachePtr == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Couldn't create ALAR for Thread: there is no memory",
            __FILE__,
            __LINE__
        );
    }
    this->hashCache = new (hashCachePtr) umore[starIDMaxCount]();

    void* idmapPtr = this->arena->metalloc(
        sizeof(ubyte) * starIDMaxCount, alignof(ubyte)
    );
    if (idmapPtr == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Couldn't create ALAR for Thread: there is no memory",
            __FILE__,
            __LINE__
        );
    }
    this->idmap = new (idmapPtr) ubyte[starIDMaxCount]();

    this->starIDMaxCount = starIDMaxCount;
}

ALAR::~ALAR() {
    // The sub-arena itself lives in the parent MetaArena's storage, but its
    // own chunks (the strings) must be released by running its destructor.
    if (this->arena) {
        this->arena->~MetaArena();
        this->arena = nullptr;
    }
}

atom ALAR::numToStarId(uint num) {
    if (num > stuff::stringFlags::STARID_INDEX_MASK) return brokenAtom;
    char buffer[8]; // "*xxxxxx\0"
    buffer[0] = '*';
    buffer[7] = '\0';

    ubyte idx = 6;
    atom n = num;
    do {
        buffer[idx--] = stuff::starIDCharset[n % 36];
        n /= 36;
    } while (n > 0 && idx > 0);
    while (idx > 0) {
        buffer[idx--] = '0';
    }
    return charToAtom(buffer);
}

uint ALAR::starIdToNum(atom starID) {
    return static_cast<uint>(starID & stuff::stringFlags::STARID_INDEX_MASK);
}

atom ALAR::getNewStarId() {
    if (createdPlacesCount >= starIDMaxCount) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "String ALAR overflow!",
            __FILE__,
            __LINE__
        );
    }
    return this->numToStarId(createdPlacesCount++);
}

atom ALAR::getStarIdOf(const char* raw, sizeT length) {
    if (!raw && length != 0) return brokenAtom;
    const uint64_t targetHash = stuff::hashString(raw ? raw : "", length);

    for (uint i = 0; i < createdPlacesCount; i++) {
        if (idmap[i] == 0) continue;
        if (hashCache[i] != targetHash) continue;

        const StarPlace& place = placelist[i];
        if (place.len() == length && (length == 0 ||
            (place.ptr && *place.ptr &&
             std::memcmp(*place.ptr, raw, length) == 0))) {
            return numToStarId(i);
        }
    }

#ifdef DEBUG
    ::es::raiseble::warning(
        ::es::ErrorCode::RuntimeError,
        "Failed to find same char in ALAR",
        __FILE__,
        __LINE__
    );
#endif

    return brokenAtom;
}

void ALAR::growPlaces() {
    if (starIDMaxCount > (1U << 20)) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "ALAR of Thread is full!",
            __FILE__, __LINE__
        );
    }
    const uint newMax = starIDMaxCount * 2;

    void* placesPtr = arena->metalloc(sizeof(StarPlace) * newMax, alignof(StarPlace));
    void* hashPtr = arena->metalloc(sizeof(umore) * newMax, alignof(umore));
    void* idPtr = arena->metalloc(sizeof(ubyte) * newMax, alignof(ubyte));
    if (!placesPtr || !hashPtr || !idPtr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "ALAR growth failed",
            __FILE__, __LINE__
        );
    }

    StarPlace* newPlaces = new (placesPtr) StarPlace[newMax]();
    umore* newHash = new (hashPtr) umore[newMax]();
    ubyte* newId = new (idPtr) ubyte[newMax]();

    for (uint i = 0; i < starIDMaxCount; ++i) {
        newPlaces[i] = placelist[i];
        newHash[i] = hashCache[i];
        newId[i] = idmap[i];
    }
    placelist = newPlaces;
    hashCache = newHash;
    idmap = newId;
    starIDMaxCount = newMax;
}

atom ALAR::staridize(char* text, sizeT length) {
    if (!text && length != 0) return brokenAtom;
    atom forFound = getStarIdOf(text, length);
    if (forFound != brokenAtom) {
        // Return an owned reference: str/any adopt it, and the last owner
        // releases it back into the ALAR free list.
        retainAtom(forFound);
        return forFound;
    }

    uint i = 0;
    while (i < starIDMaxCount && idmap[i] != 0) i++;
    if (i >= starIDMaxCount) {
        growPlaces();
        i = 0;
        while (i < starIDMaxCount && idmap[i] != 0) i++;
        if (i >= starIDMaxCount) [[unlikely]] {
            ::es::raiseble::panic(
                ::es::ErrorCode::OutOfMemory,
                "ALAR of Thread is full!",
                __FILE__,
                __LINE__
            );
        }
    }

    // One extra byte for the NUL terminator.
    if (length == SIZE_MAX) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "String is too large to intern",
            __FILE__,
            __LINE__
        );
    }
    char* refText = static_cast<char*>(
        arena->metalloc(length + 1, alignof(char))
    );
    if (refText == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Can't write new string",
            __FILE__,
            __LINE__
        );
    }
    if (length) std::memcpy(refText, text ? text : "", length);
    refText[length] = '\0';

    char** ptrToRef = static_cast<char**>(
        arena->metalloc(sizeof(char*), alignof(char*))
    );
    if (ptrToRef == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Can't write new string pointer",
            __FILE__,
            __LINE__
        );
    }
    *ptrToRef = refText;

    placelist[i].ptr = ptrToRef;
    placelist[i].setLen(length);
    placelist[i].refs = 1; // owned reference handed to the caller
    hashCache[i] = stuff::hashString(refText, length);
    idmap[i] = 1;
    if (i >= createdPlacesCount) createdPlacesCount = i + 1;

    return numToStarId(i);
}

namespace {
// SSO atoms (legacy/manual) are not stored in the ALAR. Decode the packed
// bytes into a small thread-local buffer on demand.
thread_local char ssoBuffer[5] = {};
inline bool atomIsStarId(atom a) {
    return (a & stuff::stringFlags::STARID_STAR_MASK) != 0;
}
}

const char* ALAR::getRaw(atom starId) {
    if (starId == brokenAtom || (starId & stuff::stringFlags::STARID_STAR_MASK) == 0) {
        if (starId == brokenAtom) return "";
        // Keep SSO byte order consistent with charToAtom/atomToBufferChar.
        for (size_t i = 0; i < 4; ++i)
            ssoBuffer[i] = static_cast<char>((starId >> (8 * i)) & 0xFFU);
        ssoBuffer[4] = '\0';
        return ssoBuffer;
    }
    const uint idx = starIdToNum(starId);
    if (idx >= createdPlacesCount || idx >= starIDMaxCount ||
        idmap[idx] == 0 || placelist[idx].ptr == nullptr ||
        *(placelist[idx].ptr) == nullptr) {
        return "";
    }
    return *(placelist[idx].ptr);
}

sizeT ALAR::lenOf(atom starID) {
    if (starID == brokenAtom) return 0;
    if ((starID & stuff::stringFlags::STARID_STAR_MASK) == 0) {
        sizeT len = 0;
        while (len < 4 && ((starID >> (8 * len)) & 0xFFU) != 0) len++;
        return len;
    }
    const uint idx = starIdToNum(starID);
    if (idx >= createdPlacesCount || idx >= starIDMaxCount || idmap[idx] == 0) {
        return 0;
    }
    return this->placelist[idx].len();
}

void ALAR::recyclePlace(uint index) {
    if (index >= starIDMaxCount || idmap[index] == 0) return;
    StarPlace &place = placelist[index];
    if (place.ptr) {
        if (*place.ptr) {
            arena->metarecycle(*place.ptr, place.len() + 1);
        }
        arena->metarecycle(place.ptr, sizeof(char*));
    }
    place.ptr = nullptr;
    place.lenAndMark = 0;
    place.refs = 0;
    hashCache[index] = 0;
    idmap[index] = 0;
}

void ALAR::retainAtom(atom a) {
    if (a == brokenAtom || (a & stuff::stringFlags::STARID_STAR_MASK) == 0) return;
    const uint idx = starIdToNum(a);
    if (idx >= createdPlacesCount || idx >= starIDMaxCount || idmap[idx] == 0) return;
    if (placelist[idx].refs != UINT32_MAX) placelist[idx].refs++;
}

void ALAR::releaseAtom(atom a) {
    if (a == brokenAtom || (a & stuff::stringFlags::STARID_STAR_MASK) == 0) return;
    const uint idx = starIdToNum(a);
    if (idx >= createdPlacesCount || idx >= starIDMaxCount || idmap[idx] == 0) return;
    if (placelist[idx].refs == 0) return;
    placelist[idx].refs--;
    if (placelist[idx].refs == 0 && !placelist[idx].isMarkedAlive()) {
        recyclePlace(idx);
    }
}

void ALAR::pinAtom(atom a) {
    // Pinned atoms are owned by metadata that outlives ordinary str values
    // (for example Shape property keys).
    retainAtom(a);
}

sizeT ALAR::liveCount() const {
    sizeT n = 0;
    for (uint i = 0; i < createdPlacesCount; ++i)
        if (idmap[i] != 0) ++n;
    return n;
}

sizeT ALAR::sweepPlaces() {
    sizeT killed = 0;
    for (uint i = 0; i < createdPlacesCount; i++) {
        if (idmap[i] != 0 && placelist[i].refs == 0 &&
            !placelist[i].isMarkedAlive()) {
            recyclePlace(i);
            killed++;
        } else if (idmap[i] != 0) {
            placelist[i].setMarkedAlive(false);
        }
    }
    return killed;
}

void retainCurrentAtom(atom a) {
    // No-op for SSO/empty/broken atoms: they are not ALAR slots, and this
    // guard also avoids lazy ThreadContext creation during str construction.
    if (a == 0 || a == brokenAtom || (a & stuff::stringFlags::STARID_STAR_MASK) == 0) return;
    if (auto *t = ::es::getThread()) {
        if (auto *alar = t->getALAR()) alar->retainAtom(a);
    }
}

void releaseCurrentAtom(atom a) {
    if (a == 0 || a == brokenAtom || (a & stuff::stringFlags::STARID_STAR_MASK) == 0) return;
    if (auto *t = ::es::getThread()) {
        if (auto *alar = t->getALAR()) alar->releaseAtom(a);
    }
}

void pinCurrentAtom(atom a) {
    if (a == 0 || a == brokenAtom || (a & stuff::stringFlags::STARID_STAR_MASK) == 0) return;
    if (auto *t = ::es::getThread()) {
        if (auto *alar = t->getALAR()) alar->pinAtom(a);
    }
}

}