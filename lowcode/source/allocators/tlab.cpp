// SPDX-License-Identifier: MIT

#include "include/allocators/tlab.h"

namespace es {

template<typename T, typename... Args>
T* TLAB::create(Args&&... args) {
    void* mem = alloc(sizeof(T));
    if (!mem) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "TLAB::create: allocation failed",
            "include/allocators/tlab.h",
            __LINE__ - 6
        );
    }
    return ::new (mem) T(std::forward<Args>(args)...);
}

template<typename T>
void TLAB::destroy(T* ptr) noexcept {
    if (!ptr) return;
    std::destroy_at(ptr);
    free(ptr);
}

namespace {
    constexpr size_t kMaxRegion = size_t(1ULL << stuff::MAX_ORDER);   // 4MB
    constexpr size_t kMinRegion = size_t(1ULL << stuff::MIN_ORDER);   // 16B
}

TLAB::TLAB(size_t initialRegionSize) {
    _initialSize     = std::clamp(initialRegionSize, kMinRegion, kMaxRegion);
    _nextRegionSize = _initialSize;

    BuddyAllocator* ba = makeRegion(_initialSize);
    if (!ba) {
        raiseble::panic(ErrorCode::OutOfMemory,
                        "TLAB: failed to create first region",
                        __FILE__, __LINE__);
    }
    appendRegion(ba);
    _current = ba;
}

TLAB::~TLAB() {
    freeAllRegions();
}

BuddyAllocator* TLAB::makeRegion(size_t bytes) {
    bytes = std::clamp(bytes, kMinRegion, kMaxRegion);
    bytes = (bytes + ESL_PAGE_SIZE - 1) & ~(ESL_PAGE_SIZE - 1);
    if (bytes == 0) bytes = ESL_PAGE_SIZE;

    void* mem = ::operator new(sizeof(BuddyAllocator), std::nothrow);
    if (!mem) return nullptr;
    return ::new (mem) BuddyAllocator(bytes, /*GC=*/true);
}

void TLAB::growRegionsTable() {
    size_t newCap = _regionCap ? _regionCap * 2 : 4;
    auto* nr = static_cast<Region*>(
        ::operator new(sizeof(Region) * newCap, std::nothrow));
    if (!nr) return;
    if (_regionCount)
        std::memcpy(nr, _regions, sizeof(Region) * _regionCount);
    ::operator delete(_regions);
    _regions = nr;
    _regionCap = newCap;
}

void TLAB::appendRegion(BuddyAllocator* ba) {
    if (_regionCount == _regionCap) growRegionsTable();
    _regions[_regionCount++] = Region{ ba, ba->sizeBytes() };

    _nextRegionSize = ::std::min(_nextRegionSize * 2, kMaxRegion);
}

void TLAB::freeAllRegions() noexcept {
    for (size_t i = 0; i < _regionCount; ++i) {
        _regions[i].allocator->~BuddyAllocator();
        ::operator delete(_regions[i].allocator);
    }
    ::operator delete(_regions);
    _regions = nullptr;
    _regionCount = 0;
    _regionCap = 0;
    _current = nullptr;
}

void* TLAB::alloc(size_t size) noexcept {
    if (size == 0) return nullptr;
    if (size + sizeof(::es::BuddyAllocator::BlockHeader) > kMaxRegion) return nullptr;

    // Current region
    if (_current) {
        if (void* p = _current->alloc(size)) return p;
    }

    // Other regions
    for (size_t i = 0; i < _regionCount; ++i) {
        if (_regions[i].allocator == _current) continue;
        if (void* p = _regions[i].allocator->alloc(size)) return p;
    }

    // new polygon
    size_t want = ::std::max(size + sizeof(::es::BuddyAllocator::BlockHeader) * 2, _nextRegionSize);
    want = ::std::min(want, kMaxRegion);

    BuddyAllocator* ba = makeRegion(want);
    if (!ba) return nullptr;    // system heap OOM

    appendRegion(ba);
    _current = ba;
    return ba->alloc(size);
}

void TLAB::free(void* ptr) noexcept {
    if (!ptr) return;

    auto* p = static_cast<uint8_t*>(ptr);
    for (size_t i = 0; i < _regionCount; ++i) {
        uint8_t* base = _regions[i].allocator->baseAddr();
        if (p >= base && p < base + _regions[i].size) {
            _regions[i].allocator->free(ptr);
            return;
        }
    }
}

} // namespace es