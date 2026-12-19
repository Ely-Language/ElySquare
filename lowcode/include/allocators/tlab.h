// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <utility>

#include "allocators/buddy.h"
#include "errors/error_codes.h"
#include "errors/panic.h"

#ifndef ESL_THREAD_SIZE
#define ESL_THREAD_SIZE (4 * 1024 * 1024)
#endif

namespace es {

/**
 * @brief Thread-Local Allocation Buffer (TLAB).
 *
 * Each Ely thread owns a TLAB for lock-free object allocation.
 * Internally, a TLAB manages multiple BuddyAllocator regions and
 * allocates from the current region using bump-pointer semantics.
 * When the current region is exhausted, a new one is appended.
 *
 * Memory is returned to the TLAB (not per-object) via free(),
 * which returns it to the underlying BuddyAllocator for merging.
 */
class TLAB {
public:
    /**
     * @brief Construct a TLAB with the given initial region size.
     * @param initialRegionSize Size of the first BuddyAllocator region in bytes.
     */
    explicit TLAB(size_t initialRegionSize = ESL_THREAD_SIZE);

    /**
     * @brief Destroy the TLAB and free all regions.
     */
    ~TLAB();

    TLAB(const TLAB&) = delete;
    TLAB& operator=(const TLAB&) = delete;
    TLAB(TLAB&&) = delete;
    TLAB& operator=(TLAB&&) = delete;

    /**
     * @brief Allocate raw memory without invoking constructors.
     *
     * Uses bump-pointer allocation from the current region.
     * If the current region is exhausted, a new one is appended.
     *
     * @param size Number of bytes to allocate.
     * @return Pointer to the allocated memory, or nullptr if size == 0
     *         or size exceeds the maximum order minus header.
     */
    [[nodiscard]] void* alloc(size_t size) noexcept;

    /**
     * @brief Return memory to the thread-local pool.
     *
     * Delegates to the underlying BuddyAllocator's free(), which may
     * merge the block with its buddy.
     *
     * @param ptr Pointer previously returned by alloc().
     */
    void free(void* ptr) noexcept;

    /**
     * @brief Allocate a block sized for type T (no constructors).
     * @tparam T Target type.
     * @return Pointer to the allocated block, or nullptr on failure.
     */
    template<typename T>
    [[nodiscard]] inline T* allocof() noexcept {
        return static_cast<T*>(alloc(sizeof(T)));
    }

    /**
     * @brief Allocate and construct an object of type T.
     *
     * Allocates memory via alloc() and value-initializes T in place
     * using placement new.
     *
     * @tparam T Target type (must be default-constructible).
     * @tparam Args Constructor argument types.
     * @return Pointer to the constructed object.
     * @throws Propagates exceptions from T's constructor.
     */
    template<typename T, typename... Args>
    [[nodiscard]] T* create(Args&&... args) {
        void* mem = alloc(sizeof(T));
        if (!mem) [[unlikely]] {
            ::es::raiseble::panic(
                ::es::ErrorCode::OutOfMemory,
                "TLAB::create: allocation failed",
                __FILE__, __LINE__
            );
        }
        return ::new (mem) T(::std::forward<Args>(args)...);
    }

    /**
     * @brief Destroy and free an object.
     *
     * Invokes T's destructor (if non-trivial) and returns the memory
     * to the TLAB via free().
     *
     * @tparam T Object type.
     * @param ptr Pointer to the object to destroy.
     */
    template<typename T>
    void destroy(T* ptr) noexcept {
        if (!ptr) return;
        ::std::destroy_at(ptr);
        free(ptr);
    }

    /**
     * @brief Return the number of regions currently managed.
     * @return Region count.
     */
    size_t regionCount() const noexcept { return _regionCount; }

private:
    /**
     * @brief A single BuddyAllocator region within this TLAB.
     */
    struct Region {
        BuddyAllocator* allocator; ///< Underlying buddy allocator.
        size_t size;               ///< Region size in bytes (== allocator->sizeBytes()).
        struct ObjEntry { void* start; uint32_t size; };
        ObjEntry* objects = nullptr;
        uint32_t objCount = 0;
        uint32_t objCap = 0;
    };

    Region*         _regions = nullptr;       ///< Array of region descriptors.
    size_t          _regionCount = 0;         ///< Number of regions currently allocated.
    size_t          _regionCap = 0;           ///< Capacity of the _regions array.
    BuddyAllocator* _current = nullptr;       ///< Currently allocating from this region.
    size_t          _initialSize = 0;         ///< Initial region size passed to constructor.
    size_t          _nextRegionSize = 0;      ///< Size for the next appended region (may grow).

    /**
     * @brief Double the capacity of the _regions array.
     */
    void growRegionsTable();

    /**
     * @brief Append a new BuddyAllocator region to the TLAB.
     * @param ba Pointer to the new BuddyAllocator.
     */
    void appendRegion(BuddyAllocator* ba);

    /**
     * @brief Free all regions and reset state.
     */
    void freeAllRegions() noexcept;

    /**
     * @brief Create a new BuddyAllocator region of the given size.
     * @param bytes Size in bytes.
     * @return Pointer to the newly created BuddyAllocator.
     */
    static BuddyAllocator* makeRegion(size_t bytes);

};


} // namespace es