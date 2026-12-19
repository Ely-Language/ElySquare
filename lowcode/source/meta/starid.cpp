// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "errors/panic.h"
#include "meta/meta_arena.h"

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
    if (forFound != brokenAtom) return forFound;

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
        std::memcpy(ssoBuffer, &starId, 4);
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
        char tmp[5];
        std::memcpy(tmp, &starID, 4);
        tmp[4] = '\0';
        sizeT len = 0;
        while (len < 4 && tmp[len] != '\0') len++;
        return len;
    }
    const uint idx = starIdToNum(starID);
    if (idx >= createdPlacesCount || idx >= starIDMaxCount || idmap[idx] == 0) {
        return 0;
    }
    return this->placelist[idx].len();
}

sizeT ALAR::sweepPlaces() {
    sizeT killed = 0;
    for (uint i = 0; i < createdPlacesCount; i++) {
        if (idmap[i] != 0 && !placelist[i].isMarkedAlive()) {
            StarPlace place = placelist[i];
            if (place.ptr) {
                if (*place.ptr) {
                    arena->metarecycle(*place.ptr, place.len() + 1);
                }
                arena->metarecycle(place.ptr, sizeof(char*));
            }
            placelist[i].lenAndMark = 0;
            placelist[i].ptr = nullptr;
            hashCache[i] = 0;
            idmap[i] = 0;
            killed++;
        } else if (idmap[i] != 0) {
            placelist[i].setMarkedAlive(false);
        }
    }
    return killed;
}

}