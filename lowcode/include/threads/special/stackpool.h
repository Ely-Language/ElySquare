// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

#include "allocators/page_mgr.h"
#include "errors/panic.h"

#include "typing/typing.hpp"

#include "threads/special/spinlock.h"
#include "threads/special/stack_handle.h"

namespace emstc {

/**
 * @brief Stack pool for Ely Threads.
 *
 * The only place in EMSTC that reaches into PageManager directly.
 * Outside — only value handles and explicit lifecycle (init/shutdown).
 *
 * Invariants:
 *  - Each block = `stackPages + GUARD_PAGES` pages.
 *  - First page of each block is a guard (PROT_NONE), stack grows down into it.
 *  - All blocks are the same size (fixed-size stack in v1).
 *  - acquire/release are thread-safe (mutex).
 *  - All blocks are freed in shutdown().
 *
 * Does NOT do:
 *  - growable stacks
 *  - zeroing on release (stack isn't security-critical, speed matters more)
 *  - TLAB replacement (stack ≠ user data)
 */
class StackPool {
public:
    using StackHandle = ::emstc::StackHandle;

private:
    struct FreeNode {
        FreeNode* next;
    };

    struct Region {
        void* base;
        sizeT pages;

        FreeNode* freeList;
        sizeT freeCount;
        
        Region* next;
        Region* prev;
    };

    sizeT _stackPages;
    sizeT _blockPages;
    sizeT _blocksPerRegion;

    Region* _currentRegion = nullptr;
    Region* _regions = nullptr;
    
    sizeT _acquired = 0;
    sizeT _freeCount = 0;
    sizeT _regionsCount = 0;

    mutable SpinLock mu;

    Region* allocateRegionLocked();
    void freeRegionLocked(Region* r) noexcept;
    void mprotectGuard(void* blockBase) noexcept;
    Region* findRegion(StackHandle h) const noexcept;
    StackHandle popFromRegion(Region* r);
    bool isValid(StackHandle h) const noexcept;
    static FreeNode* freeNodeOf(void* blockBase, sizeT guardBytes) noexcept;

public:
    static constexpr sizeT STACK_PAGE_SIZE = ESL_PAGE_SIZE;
    static constexpr sizeT GUARD_PAGES = 1;
    static constexpr sizeT DEFAULT_STACK_PAGES = 16;
    static constexpr sizeT BLOCKS_PER_REGION = 32;

    explicit StackPool(sizeT stackPages = DEFAULT_STACK_PAGES);
    ~StackPool();

    StackPool(const StackPool&) = delete;
    StackPool& operator=(const StackPool&) = delete;

    void init(sizeT initialBlocks = 64);
    [[nodiscard]] StackHandle acquire();
    void release(StackHandle h) noexcept;
    void shutdown();

    sizeT totalCount() const noexcept;
    sizeT freeCount() const noexcept;
    sizeT acquiredCount() const noexcept;
    sizeT stackBytes() const noexcept;
    sizeT regionCount() const noexcept;
};

/**
 * @brief Process-wide StackPool instance.
 * @note Constructor is trivial; call init()/shutdown() from emstc.
 */
StackPool& getStackPool();

}