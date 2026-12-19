// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <type_traits>
#include <utility>

#include "collections/iterated.h"

namespace es {

template<typename T>
class dynIter {
private:
    ::std::unique_ptr<T[]> data_;
    sizeT length_ = 0;

    [[noreturn]] static void out_of_bounds(int line) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "Iterated index is out of bounds",
            __FILE__,
            line
        );
    }

public:
    using value_type             = T;
    using size_type              = sizeT;
    using difference_type        = ::std::ptrdiff_t;
    using reference              = T&;
    using const_reference        = const T&;
    using pointer                = T*;
    using const_pointer          = const T*;
    using iterator               = T*;
    using const_iterator         = const T*;
    using reverse_iterator       = ::std::reverse_iterator<iterator>;
    using const_reverse_iterator = ::std::reverse_iterator<const_iterator>;

    // --------------------------------------------------------------
    // Construction
    // --------------------------------------------------------------

    /// @brief Empty array (`size() == 0`).
    dynIter() noexcept = default;

    /**
     * @brief Construct with @p n value-initialized elements (`T{}`).
     * @param n Number of elements.
     */
    explicit dynIter(size_type n)
        : data_(n ? ::std::make_unique<T[]>(n) : nullptr), length_(n) {}

    /**
     * @brief Construct with @p n copies of @p value.
     */
    dynIter(size_type n, const T& value)
        : dynIter(n) { fill(value); }

    /**
     * @brief Construct from an initializer list.
     * @note `dynIter<int> a{5};` constructs **five** zero elements,
     *       not one element equal to 5. For a single-element list, use
     *       `dynIter<int> a = {5};` or `dynIter<int>(1, 5)`.
     */
    dynIter(::std::initializer_list<T> init)
        : dynIter(init.size()) {
        if (!init.size()) return;
        ::std::copy(init.begin(), init.end(), data_.get());
    }

    /**
     * @brief Construct from an iterator range `[first, last)`.
     * @tparam It Input iterator whose `value_type` is convertible to `T`.
     */
    template<typename It,
             typename = ::std::enable_if_t<!::std::is_integral_v<It>>>
    dynIter(It first, It last)
        : dynIter(static_cast<size_type>(::std::distance(first, last))) {
        if (length_ == 0) return;
        ::std::copy(first, last, data_.get());
    }

    dynIter(const dynIter& other)
        : dynIter(other.length_) {
        if (length_ == 0) return;
        ::std::copy(other.data_.get(), other.data_.get() + other.length_, data_.get());
    }

    dynIter(dynIter&& other) noexcept
        : data_(::std::move(other.data_)), length_(other.length_) {
        other.length_ = 0;
    }

    dynIter& operator=(const dynIter& other) {
        if (this != &other) { dynIter tmp(other); swap(tmp); }
        return *this;
    }

    dynIter& operator=(dynIter&& other) noexcept {
        if (this == &other) return *this;
        data_    = ::std::move(other.data_);
        length_  = other.length_;
        other.length_ = 0;
        return *this;
    }

    // --------------------------------------------------------------
    // Element access (always bounds-checked)
    // --------------------------------------------------------------

    /// @brief Bounds-checked subscript. Panics if `i >= size()`.
    reference operator[](size_type i) {
        if (i >= length_) [[unlikely]] out_of_bounds(__LINE__);
        return data_[i];
    }
    /// @copydoc operator[](size_type)
    const_reference operator[](size_type i) const {
        if (i >= length_) [[unlikely]] out_of_bounds(__LINE__);
        return data_[i];
    }

    /// @brief Alias for `operator[]` (::std-container API compatibility).
    reference at(size_type i)             { return (*this)[i]; }
    /// @copydoc at(size_type)
    const_reference at(size_type i) const { return (*this)[i]; }

    /// @brief First element. Panics if empty.
    reference front() {
        if (length_ == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[0];
    }
    /// @copydoc front()
    const_reference front() const {
        if (length_ == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[0];
    }

    /// @brief Last element. Panics if empty.
    reference back() {
        if (length_ == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[length_ - 1];
    }
    /// @copydoc back()
    const_reference back() const {
        if (length_ == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[length_ - 1];
    }

    /// @brief Pointer to the underlying storage (nullptr if empty).
    pointer       data()       noexcept { return data_.get(); }
    /// @copydoc data()
    const_pointer data() const noexcept { return data_.get(); }

    // --------------------------------------------------------------
    // Iterators
    // --------------------------------------------------------------

    iterator       begin()  noexcept       { return data_.get(); }
    const_iterator begin()  const noexcept { return data_.get(); }
    const_iterator cbegin() const noexcept { return data_.get(); }

    iterator       end()    noexcept       { return data_ ? data_.get() + length_ : nullptr; }
    const_iterator end()    const noexcept { return data_ ? data_.get() + length_ : nullptr; }
    const_iterator cend()   const noexcept { return data_ ? data_.get() + length_ : nullptr; }

    reverse_iterator       rbegin()  noexcept
        { return reverse_iterator(end()); }
    const_reverse_iterator rbegin()  const noexcept
        { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept
        { return const_reverse_iterator(cend()); }

    reverse_iterator       rend()    noexcept
        { return reverse_iterator(begin()); }
    const_reverse_iterator rend()    const noexcept
        { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend()   const noexcept
        { return const_reverse_iterator(cbegin()); }

    // --------------------------------------------------------------
    // Capacity
    // --------------------------------------------------------------

    /// @brief Number of elements currently stored.
    [[nodiscard]] size_type size()  const noexcept { return length_; }
    /// @brief `true` iff `size() == 0`.
    [[nodiscard]] bool      empty() const noexcept { return length_ == 0; }

    // --------------------------------------------------------------
    // Operations
    // --------------------------------------------------------------

    /// @brief Assign @p value to every element.
    void fill(const T& value) {
        for (size_type i = 0; i < length_; ++i) data_[i] = value;
    }

    /// @brief Swap storage and length with @p other. Never throws.
    void swap(dynIter& other) noexcept {
        ::std::swap(data_, other.data_);
        ::std::swap(length_, other.length_);
    }
};

/// @brief Allow `es::dynIter{1, 2, 3}` -> `es::dynIter<int>`.
template<typename T>
dynIter(::std::initializer_list<T>) -> dynIter<T>;

/// @brief ADL-friendly free `swap`.
template<typename T>
void swap(dynIter<T>& a, dynIter<T>& b) noexcept { a.swap(b); }

// ------------------------------------------------------------------
// Comparisons (runtime size must match, otherwise panic)
// ------------------------------------------------------------------

namespace detail {
template<typename T>
void require_same_size(const dynIter<T>& a,
                       const dynIter<T>& b, int line) {
    if (a.size() != b.size()) [[unlikely]] {
        ::es::raiseble::panic(::es::ErrorCode::RuntimeError,
            "Iterated comparison of arrays with different sizes",
            __FILE__, line);
    }
}
} // namespace detail

template<typename T>
bool operator==(const dynIter<T>& a, const dynIter<T>& b) {
    detail::require_same_size(a, b, __LINE__);
    for (sizeT i = 0; i < a.size(); ++i) if (!(a[i] == b[i])) return false;
    return true;
}
template<typename T>
bool operator!=(const dynIter<T>& a, const dynIter<T>& b) {
    return !(a == b);
}

/**
 * @brief Build an `dynIter<T>` from an existing C array, deducing
 *        both `T` and the runtime length.
 *
 * @code
 *   float samples[] = {0.1f, 0.2f, 0.3f};
 *   auto s = es::make_dynIter(samples);   // dynIter<float>
 * @endcode
 */
template<typename T, ::std::size_t N>
dynIter<T> make_dynIter(const T (&arr)[N]) {
    return dynIter<T>(arr, arr + N);
}

/**
 * @brief Build an `dynIter<T>` from a pointer + runtime length.
 *        Only use this when the length genuinely isn't known at compile
 *        time — otherwise prefer `make_iterated` (static variant).
 */
template<typename T>
dynIter<T> make_dynIter(const T* ptr, sizeT len) {
    if (!ptr || len == 0) return dynIter<T>();
    return dynIter<T>(ptr, ptr + len);
}

}