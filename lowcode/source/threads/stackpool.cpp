// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/special/stackpool.h"
#include "platform/os_mem.h"
#include "errors/errors.h"

namespace emstc {

StackPool::StackPool(sizeT stackPages) {
    _stackPages = stackPages;
    _blockPages = stackPages + GUARD_PAGES;
    _blocksPerRegion = BLOCKS_PER_REGION;
}

void StackPool::init(sizeT initialBlocks) {
    ::es::SpinGuard g(mu);
    sizeT regions = (initialBlocks + _blocksPerRegion - 1) / _blocksPerRegion;
    
    if (regions == 0) regions = 1;
    
    for (sizeT i = 0; i < regions; i++) {
        allocateRegionLocked();
    }
}

StackPool::~StackPool() {
    Region* next;
    while (_regions != nullptr) {
        next = _regions->next;
        freeRegionLocked(_regions);
        _regions = next;
    }
}

StackPool::Region* StackPool::allocateRegionLocked() {
    const sizeT totalPages = 1 + _blocksPerRegion * _blockPages;

    void* raw = ::es::ESPageManager.requestPageChunk(totalPages);
    if (!raw) ::es::raiseble::panic(
        ::es::ErrorCode::OutOfMemory,
        "Failed to get memory for the stack pool",
        __FILE__,
        __LINE__ - 5
    );

    Region* r = reinterpret_cast<Region*>(raw);
    r->base = raw;
    r->pages = totalPages;
    r->freeList = nullptr;
    r->freeCount = 0;
    r->next = _regions;
    r->prev = nullptr;
    if (_regions) _regions->prev = r;
    _regions = r;
    _currentRegion = r;

    char* blocksBase = static_cast<char*>(raw) + STACK_PAGE_SIZE;

    const size_t blockBytes = _blockPages * STACK_PAGE_SIZE;

    for (sizeT i = 0; i < _blocksPerRegion; i++) {
        char* blockBaseAddr = blocksBase + i * blockBytes;
        void* blockBase = static_cast<void*>(blockBaseAddr);

        mprotectGuard(blockBase);

        FreeNode* n = freeNodeOf(blockBase, GUARD_PAGES * STACK_PAGE_SIZE);

        n->next = _currentRegion->freeList;
        _currentRegion->freeList = n;
        _currentRegion->freeCount++;
        _freeCount++;
    }

    _regionsCount++;

    return r;
}

void StackPool::mprotectGuard(void* blockBase) noexcept {
    ::ESLowcode::protectPages(
        blockBase,
        STACK_PAGE_SIZE,
        ::PagePermissions::NoAccess
    );
}

StackPool::FreeNode* StackPool::freeNodeOf(void* blockBase, sizeT guardBytes) noexcept {
    return reinterpret_cast<FreeNode*>(
        static_cast<char*>(blockBase) + guardBytes
    );
}

StackPool::Region* StackPool::findRegion(StackHandle h) const noexcept {
    if (!h.base) return nullptr;

    const size_t blockBytes = _blockPages * STACK_PAGE_SIZE;
    if (h.size != blockBytes) return nullptr;

    const uintptr_t base = reinterpret_cast<uintptr_t>(h.base);

    for (Region* r = _regions; r; r = r->next) {
        const uintptr_t rBase       = reinterpret_cast<uintptr_t>(r);
        const uintptr_t blocksStart = rBase + STACK_PAGE_SIZE;          // после заголовка
        const uintptr_t blocksEnd   = blocksStart + _blocksPerRegion * blockBytes;

        if (base < blocksStart || base >= blocksEnd) continue;

        if (((base - blocksStart) % blockBytes) != 0) return nullptr;

        return r;
    }
    return nullptr;
}

void StackPool::freeRegionLocked(Region* r) noexcept {
    if (r->prev) r->prev->next = r->next;
    else _regions = r->next;

    if (r->next) r->next->prev = r->prev;

    _regionsCount--;

    const sizeT freedCount = r->freeCount;
    const sizeT pages = r->pages;
    if (_currentRegion == r) _currentRegion = _regions;
    ::es::ESPageManager.releasePageChunk(r, pages);
    _freeCount -= freedCount;
}

bool StackPool::isValid(StackPool::StackHandle h) const noexcept {
    return findRegion(h) != nullptr;
}

StackPool::StackHandle StackPool::acquire() {
    ::es::SpinGuard g(mu);

    if (_currentRegion && _currentRegion->freeCount > 0) {
        return popFromRegion(_currentRegion);
    }

    for (Region* r = _regions; r; r = r->next) {
        if (r->freeCount > 0) {
            _currentRegion = r;
            return popFromRegion(r);
        }
    }

    _currentRegion = allocateRegionLocked();
    return popFromRegion(_currentRegion);
}

void StackPool::release(StackPool::StackHandle h) noexcept {
    ::es::SpinGuard g(mu);
    Region* r = findRegion(h);
    if (!r) doraise(::InvalidTypeCastError,);

    FreeNode* n = freeNodeOf(h.base, GUARD_PAGES * STACK_PAGE_SIZE);
    for (FreeNode* p = r->freeList; p; p = p->next) {
        if (p == n) return; // double release
    }
    n->next = r->freeList;
    r->freeList = n;
    r->freeCount++;
    _freeCount++;
    _acquired--;

    if (r->freeCount == _blocksPerRegion && _regionsCount > 1) {
        freeRegionLocked(r);
    }
}

StackPool::StackHandle StackPool::popFromRegion(Region* r) {
#ifdef DEBUG
    if (!r || !r->freeList || r->freeCount == 0) {
        ::es::raiseble::panic(
            ::es::ErrorCode::DanglingPointer,
            "StackPool::popFromRegion: invariant violated (empty region)",
            __FILE__, 
            __LINE__
        );
    }
#endif
    FreeNode* n = r->freeList;
    r->freeList = n->next;

    r->freeCount--;
    _freeCount--;
    _acquired++;

    void* blockBase = reinterpret_cast<char*>(n) - GUARD_PAGES * STACK_PAGE_SIZE;

    return StackHandle{ blockBase, _blockPages * STACK_PAGE_SIZE };
}

size_t StackPool::totalCount() const noexcept {
    ::es::SpinGuard g(mu);
    return _freeCount + _acquired;
}

size_t StackPool::freeCount() const noexcept {
    ::es::SpinGuard g(mu);
    return _freeCount;
}

size_t StackPool::acquiredCount() const noexcept {
    ::es::SpinGuard g(mu);
    return _acquired;
}

size_t StackPool::stackBytes() const noexcept {
    return _stackPages * STACK_PAGE_SIZE;
}

size_t StackPool::regionCount() const noexcept {
    ::es::SpinGuard g(mu);
    return _regionsCount;
}

StackPool& getStackPool() {
    static StackPool* pool = new StackPool();
    return *pool;
}

void StackPool::shutdown() {
    ::es::SpinGuard g(mu);
    if (_acquired > 0) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "StackPool::shutdown: there are still acquired stacks",
            __FILE__, __LINE__
        );
    }
    Region* r = _regions;
    while (r) {
        Region* next = r->next;
        ::es::ESPageManager.releasePageChunk(r, r->pages);
        r = next;
    }
    _regions = nullptr;
    _currentRegion = nullptr;
    _freeCount = 0;
    _regionsCount = 0;
}

}