// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include <cstddef>
#include <cstdlib>
#include <new>
#include <utility>
#include <type_traits>
#include <initializer_list>
#include "typing/typing.hpp"
#include "errors/panic.h"
#include "gc/ops.h"
#include "collections/array/array_fwd.h"

namespace es {

/**
 * @brief Dynamic chunked array container with custom memory allocation.
 * 
 * @details This container stores elements in fixed-size chunks allocated
 *          with the standard heap allocator. It provides O(1) amortized
 *          append operations and efficient memory management for runtime environments.
 * 
 *          The chunked structure allows for:
 *          - Efficient memory allocation in fixed-size blocks
 *          - No reallocation of existing elements during growth
 *          - Better memory locality for sequential access patterns
 * 
 * @tparam T Element type. Must be copy-constructible and destructible.
 * @tparam chunkSize Number of elements per chunk. Defaults to CHUNK_SIZE (16).
 * 
 * @note This container is move-only by default. Copy operations are explicitly
 *       defined and perform deep copies of all elements.
 * 
 * @warning Elements are constructed in-place using placement new and are
 *          destroyed explicitly by the container.
 * 
 * @code
 * // Basic usage
 * es::arr<int> numbers;
 * numbers.append(42);
 * numbers += 100;
 * 
 * // Range-based construction
 * int raw[] = {1, 2, 3, 4, 5};
 * es::arr<int> fromRaw(raw);
 * 
 * // Iteration
 * numbers.foreach([](int& val) {
 *     val *= 2;
 * });
 * 
 * // Copy and assignment
 * es::arr<int> copy = numbers;
 * numbers = {10, 20, 30};
 * @endcode
 */
template<typename T, sizeT chunkSize>
class arr {
public:
    /// GC hook: trace raw GC-pointer elements stored by value in this array.
    static void gcTrace(const void* obj);

private:
    /// First member by contract: GC reads this hook for TypeKind::Array fields.
    inline static const ::es::GCCollectionHooks gcHooks_{&arr::gcTrace};
    const ::es::GCCollectionHooks* gcHook_ = &gcHooks_;
    T** chunks = nullptr;           ///< Array of pointers to memory chunks
    sizeT chunkCapacity = 0;        ///< Number of allocated chunk slots
    sizeT capacity = 0;             ///< Total element capacity (chunkCapacity * chunkSize)
    sizeT _length = 0;              ///< Current number of elements

    /**
     * @brief Calculate the next chunk capacity step.
     * @return New chunk capacity after growth.
     */
    inline sizeT nextStep() {
        return chunkCapacity + chunkSize;
    }

    [[noreturn]] static void oom() {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "arr: out of memory",
            __FILE__, __LINE__
        );
    }

    /**
     * @brief Grow the chunk pointer table to at least @p neededChunks.
     */
    void growTo(sizeT neededChunks) {
        sizeT newCap = chunkCapacity;
        while (newCap < neededChunks) {
            if (newCap > SIZE_MAX - chunkSize) oom();
            newCap += chunkSize;
        }
        if (newCap == chunkCapacity) return;

        void* raw = std::malloc(sizeof(T*) * newCap);
        if (!raw) oom();
        T** fresh = static_cast<T**>(raw);
        for (sizeT i = 0; i < newCap; ++i) fresh[i] = nullptr;
        if (chunks != nullptr) {
            for (sizeT i = 0; i < chunkCapacity; ++i) fresh[i] = chunks[i];
            std::free(chunks);
        }
        chunks = fresh;
        chunkCapacity = newCap;
        capacity = newCap * chunkSize;
    }

    void grow() {
        if (chunkCapacity > SIZE_MAX - chunkSize) oom();
        growTo(chunkCapacity + chunkSize);
    }

    /**
     * @brief Ensure memory is allocated for the given index.
     * @return Pointer to the chunk containing the element.
     */
    T* ensure(sizeT index) {
        if (chunkSize == 0) oom();
        const sizeT ci = index / chunkSize;
        if (ci >= chunkCapacity) growTo(ci + 1);
        if (chunks[ci] == nullptr) {
            void* raw = std::malloc(sizeof(T) * chunkSize);
            if (!raw) oom();
            chunks[ci] = static_cast<T*>(raw);
        }
        return chunks[ci];
    }

    /**
     * @brief Copy elements from another arr instance.
     * 
     * @param other Source array to copy from.
     * 
     * @details Performs deep copy of all elements using placement new.
     *          Assumes this array is empty (no cleanup performed).
     */
    void copyFrom(const arr& other) {
        if (other._length == 0) return;
        for (sizeT i = 0; i < other._length; ++i) {
            sizeT ci = i / chunkSize;
            sizeT off = i % chunkSize;
            T* chunk = ensure(i);
            new (chunk + off) T(other.chunks[ci][off]);
        }
        _length = other._length;
    }

public:
    /// @brief Default constructor. Creates an empty array.
    arr() = default;

    // --------------------------------------------------------------
    // Constructors and Assignment Operators
    // --------------------------------------------------------------

    /**
     * @brief Copy constructor. Performs deep copy of all elements.
     * @param other Source array to copy from.
     */
    arr(const arr& other) {
        copyFrom(other);
    }

    /**
     * @brief Move constructor. Transfers ownership of all chunks.
     * @param other Source array to move from.
     * @post The source array is left in a valid but empty state.
     */
    arr(arr&& other) noexcept 
        : chunks(other.chunks), chunkCapacity(other.chunkCapacity), 
          capacity(other.capacity), _length(other._length) {
        other.chunks = nullptr;
        other.chunkCapacity = 0;
        other.capacity = 0;
        other._length = 0;
    }

    /**
     * @brief Construct from an iterator range [first, last).
     * 
     * @tparam It Input iterator type.
     * @param first Iterator to the first element.
     * @param last Iterator past the last element.
     * 
     * @note This overload is disabled for integral types to avoid ambiguity
     *       with the (size, value) constructor pattern.
     */
    template<typename It, typename = ::std::enable_if_t<!::std::is_integral_v<It>>>
    arr(It first, It last) {
        for (; first != last; ++first) {
            append(*first);
        }
    }

    /**
     * @brief Construct from a C-style array.
     * 
     * @tparam N Compile-time size of the array.
     * @param rawArray Reference to the C-style array.
     * 
     * @code
     * int data[] = {1, 2, 3, 4, 5};
     * es::arr<int> arr(data);
     * @endcode
     */
    template<sizeT N>
    arr(const T (&rawArray)[N]) {
        for (sizeT i = 0; i < N; ++i) {
            append(rawArray[i]);
        }
    }

    /**
     * @brief Construct from an initializer list.
     * 
     * @param init Initializer list of elements.
     * 
     * @code
     * es::arr<int> arr = {1, 2, 3, 4, 5};
     * @endcode
     */
    arr(::std::initializer_list<T> init) {
        for (const auto& val : init) {
            append(val);
        }
    }

    /**
     * @brief Copy assignment operator. Performs deep copy of all elements.
     * @param other Source array to copy from.
     * @return Reference to this array.
     * 
     * @note Self-assignment is safely handled.
     */
    arr& operator=(const arr& other) {
        if (this != &other) {
            clean();
            copyFrom(other);
        }
        return *this;
    }

    /**
     * @brief Assign from a C-style array.
     * 
     * @tparam N Compile-time size of the array.
     * @param rawArray Reference to the C-style array.
     * @return Reference to this array.
     */
    template<sizeT N>
    arr& operator=(const T (&rawArray)[N]) {
        clean();
        for (sizeT i = 0; i < N; ++i) {
            append(rawArray[i]);
        }
        return *this;
    }

    /**
     * @brief Assign from an initializer list.
     * 
     * @param init Initializer list of elements.
     * @return Reference to this array.
     */
    arr& operator=(::std::initializer_list<T> init) {
        clean();
        for (const auto& val : init) {
            append(val);
        }
        return *this;
    }

    /**
     * @brief Move assignment operator. Transfers ownership of all chunks.
     * @param other Source array to move from.
     * @return Reference to this array.
     * @post The source array is left in a valid but empty state.
     */
    arr& operator=(arr&& other) noexcept {
        if (this != &other) {
            clean();
            chunks = other.chunks;
            chunkCapacity = other.chunkCapacity;
            capacity = other.capacity;
            _length = other._length;
            other.chunks = nullptr;
            other.chunkCapacity = 0;
            other.capacity = 0;
            other._length = 0;
        }
        return *this;
    }

    /**
     * @brief Destructor. Calls clean() to destroy all elements and free memory.
     */
    ~arr() {
        clean();
    }

    // --------------------------------------------------------------
    // Element Access and Modification
    // --------------------------------------------------------------

    /**
     * @brief Append a copy of the value to the end of the array.
     * @param value Value to append.
     * 
     * @note Amortized O(1) complexity. May trigger chunk allocation.
     */
    void append(const T& value) {
        T* chunk = ensure(_length);
        const sizeT offset = _length % chunkSize;
        new (chunk + offset) T(value); 
        _length++;
    }

    /**
     * @brief Append a value using move semantics.
     * @param value Value to move into the array.
     * 
     * @note Amortized O(1) complexity. More efficient than copy for rvalues.
     */
    void append(T&& value) {
        T* chunk = ensure(_length);
        const sizeT offset = _length % chunkSize;
        new (chunk + offset) T(::std::move(value));
        _length++;
    }

    /**
     * @brief Construct an element in-place at the end of the array.
     * 
     * @tparam Args Constructor argument types.
     * @param args Arguments to forward to the element constructor.
     * @return Reference to the newly constructed element.
     * 
     * @code
     * struct Point { int x, y; Point(int x, int y) : x(x), y(y) {} };
     * es::arr<Point> points;
     * points.emplace(10, 20); // Constructs Point(10, 20) in-place
     * @endcode
     */
    template<typename... Args>
    T& emplace(Args&&... args) {
        T* chunk = ensure(_length);
        const sizeT off = _length % chunkSize;
        new (chunk + off) T(::std::forward<Args>(args)...);
        _length++;
        return chunk[off];
    }

    /**
     * @brief Get the number of elements in the array.
     * @return Current element count.
     */
    sizeT length() const {
        return _length;
    }

    // --------------------------------------------------------------
    // Iteration
    // --------------------------------------------------------------

    /**
     * @brief Apply a function to each element in the array.
     * 
     * @tparam Func Callable type accepting T&.
     * @param func Function to apply to each element.
     * 
     * @details Iterates through chunks for better cache locality.
     *          The function receives a mutable reference to each element.
     * 
     * @code
     * arr.foreach([](int& val) {
     *     val *= 2;
     * });
     * @endcode
     */
    template<typename Func>
    void foreach(Func&& func) {
        sizeT remaining = _length;
        for (sizeT ci = 0; ci < chunkCapacity && remaining > 0; ++ci) {
            if (chunks[ci]) {
                sizeT count = (remaining > chunkSize) ? chunkSize : remaining;
                for (sizeT off = 0; off < count; ++off) {
                    func(chunks[ci][off]);
                }
                remaining -= count;
            }
        }
    }

    /**
     * @brief Apply a function to each element in the array (const version).
     * 
     * @tparam Func Callable type accepting const T&.
     * @param func Function to apply to each element.
     * 
     * @details Iterates through chunks for better cache locality.
     *          The function receives a const reference to each element.
     */
    template<typename Func>
    void foreach(Func&& func) const {
        sizeT remaining = _length;
        for (sizeT ci = 0; ci < chunkCapacity && remaining > 0; ++ci) {
            if (chunks[ci]) {
                sizeT count = (remaining > chunkSize) ? chunkSize : remaining;
                for (sizeT off = 0; off < count; ++off) {
                    func(chunks[ci][off]);
                }
                remaining -= count;
            }
        }
    }

    // --------------------------------------------------------------
    // Element Access
    // --------------------------------------------------------------

    /**
     * @brief Access element by index with automatic growth.
     * 
     * @param index Element index.
     * @return Reference to the element.
     * 
     * @warning If index >= length(), the array will grow and the element
     *          will be default-constructed. Use with caution.
     * 
     * @note For read-only access without growth, use the const version.
     */
    T& operator[](sizeT index) {
        if (index >= _length) {
            if constexpr (::std::is_default_constructible_v<T>) {
                while (_length <= index) {
                    T* chunk = ensure(_length);
                    const sizeT off = _length % chunkSize;
                    new (chunk + off) T();
                    ++_length;
                }
            } else {
                ::es::raiseble::panic(
                    ::es::ErrorCode::RuntimeError,
                    "arr: cannot grow an array of non-default-constructible elements",
                    __FILE__, __LINE__
                );
            }
        }
        T* chunk = ensure(index);
        return chunk[index % chunkSize];
    }

    /**
     * @brief Access element by index (const version, no growth).
     * 
     * @param index Element index.
     * @return Const reference to the element.
     * 
     * @warning No bounds checking. Behavior is undefined if index >= length().
     */
    const T& operator[](sizeT index) const {
        if (index >= _length) {
            ::es::raiseble::panic(
                ::es::ErrorCode::RuntimeError,
                "arr: index out of bounds",
                __FILE__, __LINE__
            );
        }
        const sizeT ci = index / chunkSize;
        if (ci >= chunkCapacity || chunks[ci] == nullptr) {
            ::es::raiseble::panic(
                ::es::ErrorCode::RuntimeError,
                "arr: corrupted chunk table",
                __FILE__, __LINE__
            );
        }
        return chunks[ci][index % chunkSize];
    }

    /**
     * @brief Append operator. Equivalent to append(value).
     * @param value Value to append.
     */
    void operator+=(const T& value) {
        append(value);
    }

    // --------------------------------------------------------------
    // Memory Management
    // --------------------------------------------------------------

    /**
     * @brief Destroy all elements and free all allocated memory.
     * 
     * @details Calls destructors for all elements, frees all chunks,
     *          and resets the array to an empty state.
     * 
     * @post The array is empty (length() == 0) and all memory is freed.
     * 
     * @note This method is automatically called by the destructor.
     */
    void clean() {
        // 1. Call destructors for all elements
        for (sizeT i = 0; i < _length; ++i) {
            sizeT ci = i / chunkSize;
            sizeT off = i % chunkSize;
            if (chunks && chunks[ci]) {
                chunks[ci][off].~T();
            }
        }
        
        // 2. Free chunk memory and chunk pointer array
        if (chunks) {
            for (sizeT i = 0; i < chunkCapacity; ++i) {
                if (chunks[i] != nullptr) {
                    std::free(chunks[i]);
                }
            }
            std::free(chunks);
        }
        
        chunks = nullptr;
        chunkCapacity = 0;
        capacity = 0;
        _length = 0;
    }
};

template<typename T, sizeT chunkSize>
void arr<T, chunkSize>::gcTrace(const void* obj) {
    const auto* self = static_cast<const arr*>(obj);
    if (!self->chunks) return;
    for (sizeT i = 0; i < self->_length; ++i) {
        const sizeT ci = i / chunkSize;
        const sizeT off = i % chunkSize;
        if (ci >= self->chunkCapacity || !self->chunks[ci]) continue;
        ::es::GCCollectionElement<std::remove_cv_t<T>>::trace(self->chunks[ci][off]);
    }
}

template<typename T, sizeT chunkSize>
struct GCCollectionElement<arr<T, chunkSize>> {
    static void trace(const arr<T, chunkSize>& v) {
        arr<T, chunkSize>::gcTrace(&v);
    }
};

}