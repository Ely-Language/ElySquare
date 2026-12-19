// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <utility>
#include <tuple>

#include "typing/typing.hpp"
#include "errors/error_codes.h"
#include "errors/panic.h"

namespace es {

/**
 * @brief Fixed-size static array with mandatory bounds checking.
 *
 * A stack-allocated, compile-time-sized container that behaves like
 * `std::array` but replaces undefined behavior on out-of-range access
 * with a call to `es::raiseble::panic` (i.e. it always throws / aborts
 * via the project's panic handler, never silently corrupts memory).
 *
 * @tparam T Element type.
 * @tparam N Number of elements. `N == 0` is supported; the underlying
 *           storage is padded to one element to keep `data_` a legal
 *           array object in standard C++.
 *
 * @note All operations are `constexpr`-friendly, so the container can
 *       be used in constant evaluation. Any bounds violation performed
 *       during constant evaluation is diagnosed at compile time.
 *
 * @par Example
 * @code
 *   es::iterated<int, 4> a{1, 2, 3, 4};
 *   for (auto& x : a) x *= 2;          // range-based for
 *   auto [w, x, y, z] = a;             // structured bindings
 *   a[10];                             // -> panic, not UB
 * @endcode
 */
template<typename T, sizeT N>
class iterated {
private:
    /// Backing storage. Padded to 1 when N == 0 so the array type is valid.
    T data_[N ? N : 1];

    /**
     * @brief Report a bounds violation through the project's panic handler.
     * @param line Source line to report (the caller passes `__LINE__`).
     */
    [[noreturn]] static void out_of_bounds(int line) {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "Iterated index is out of bounds",
            __FILE__,
            line
        );
    }

public:
    // ------------------------------------------------------------------
    // Standard container typedefs
    // ------------------------------------------------------------------
    using value_type             = T;
    using size_type              = sizeT;
    using difference_type        = std::ptrdiff_t;
    using reference              = T&;
    using const_reference        = const T&;
    using pointer                = T*;
    using const_pointer          = const T*;
    using iterator               = T*;
    using const_iterator         = const T*;
    using reverse_iterator       = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    // ------------------------------------------------------------------
    // Construction / assignment
    // ------------------------------------------------------------------

    /// Default constructor. Elements of non-trivial types are default-initialized.
    constexpr iterated() = default;

    constexpr iterated(const iterated&) = default;
    constexpr iterated(iterated&&) = default;
    constexpr iterated& operator=(const iterated&) = default;
    constexpr iterated& operator=(iterated&&) = default;

    /**
     * @brief Fill-construct: every element is copy-initialized from @p value.
     * @code iterated<int, 3> a(7); // {7, 7, 7} @endcode
     */
    constexpr explicit iterated(const T& value) {
        for (size_type i = 0; i < N; ++i) data_[i] = value;
    }

    /**
     * @brief Construct from an initializer list.
     *
     * If the list is shorter than N, the remaining elements are
     * value-initialized (`T{}`). If the list is longer than N, the
     * constructor panics.
     *
     * @code
     *   iterated<int, 3> a{1, 2, 3};  // ok
     *   iterated<int, 3> b{5};        // {5, 0, 0}
     *   iterated<int, 3> c{1,2,3,4};  // panic
     * @endcode
     */
    constexpr iterated(std::initializer_list<T> init) {
        if (init.size() > N) [[unlikely]] out_of_bounds(__LINE__);
        size_type i = 0;
        for (const T& v : init) data_[i++] = v;
        for (; i < N; ++i) data_[i] = T{};
    }

    // ------------------------------------------------------------------
    // Element access
    // ------------------------------------------------------------------

    /// @brief Bounds-checked subscript. Panics if `i >= N`.
    constexpr reference operator[](size_type i) {
        if (i >= N) [[unlikely]] out_of_bounds(__LINE__);
        return data_[i];
    }

    /// @brief Bounds-checked subscript on a const object. Panics if `i >= N`.
    constexpr const_reference operator[](size_type i) const {
        if (i >= N) [[unlikely]] out_of_bounds(__LINE__);
        return data_[i];
    }

    /// @brief Same as `operator[]`; provided for API compatibility with std containers.
    constexpr reference at(size_type i)             { return (*this)[i]; }
    /// @copydoc at(size_type)
    constexpr const_reference at(size_type i) const { return (*this)[i]; }

    /// @brief Reference to the first element. Panics on an empty array.
    constexpr reference front() {
        if (N == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[0];
    }
    /// @copydoc front()
    constexpr const_reference front() const {
        if (N == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[0];
    }

    /// @brief Reference to the last element. Panics on an empty array.
    constexpr reference back() {
        if (N == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[N - 1];
    }
    /// @copydoc back()
    constexpr const_reference back() const {
        if (N == 0) [[unlikely]] out_of_bounds(__LINE__);
        return data_[N - 1];
    }

    /// @brief Pointer to the underlying storage (never null).
    constexpr pointer       data()       noexcept { return data_; }
    /// @copydoc data()
    constexpr const_pointer data() const noexcept { return data_; }

    // ------------------------------------------------------------------
    // Iterators
    // ------------------------------------------------------------------

    constexpr iterator       begin()  noexcept       { return data_; }
    constexpr const_iterator begin()  const noexcept  { return data_; }
    constexpr const_iterator cbegin() const noexcept  { return data_; }

    constexpr iterator       end()    noexcept       { return data_ + N; }
    constexpr const_iterator end()    const noexcept  { return data_ + N; }
    constexpr const_iterator cend()   const noexcept  { return data_ + N; }

    constexpr reverse_iterator       rbegin()  noexcept
        { return reverse_iterator(end()); }
    constexpr const_reverse_iterator rbegin()  const noexcept
        { return const_reverse_iterator(end()); }
    constexpr const_reverse_iterator crbegin() const noexcept
        { return const_reverse_iterator(cend()); }

    constexpr reverse_iterator       rend()    noexcept
        { return reverse_iterator(begin()); }
    constexpr const_reverse_iterator rend()    const noexcept
        { return const_reverse_iterator(begin()); }
    constexpr const_reverse_iterator crend()   const noexcept
        { return const_reverse_iterator(cbegin()); }

    // ------------------------------------------------------------------
    // Capacity
    // ------------------------------------------------------------------

    /// @brief Number of elements (compile-time constant, == N).
    [[nodiscard]] constexpr size_type size()     const noexcept { return N; }

    /// @brief `true` iff `N == 0`.
    [[nodiscard]] constexpr bool      empty()    const noexcept { return N == 0; }

    /// @brief Maximum number of elements (compile-time constant, == N).
    [[nodiscard]] constexpr size_type max_size() const noexcept { return N; }

    // ------------------------------------------------------------------
    // Operations
    // ------------------------------------------------------------------

    /**
     * @brief Assign @p value to every element.
     * @note For zero-sized arrays this is a no-op.
     */
    constexpr void fill(const T& value) {
        for (size_type i = 0; i < N; ++i) data_[i] = value;
    }

    /**
     * @brief Element-wise swap with @p other.
     * @throws Never. Propagates the exception specification of `swap(T&, T&)`.
     */
    constexpr void swap(iterated& other)
        noexcept(std::is_nothrow_swappable_v<T>)
    {
        using std::swap;
        for (size_type i = 0; i < N; ++i) swap(data_[i], other.data_[i]);
    }
};

// ----------------------------------------------------------------------
// Deduction guide
// ----------------------------------------------------------------------

/**
 * @brief Allow `es::iterated{1, 2, 3}` to deduce `es::iterated<int, 3>`.
 *
 * The element type is `std::decay_t` of the first argument; the size is
 * `1 + sizeof...(U)`. Mixing element types (e.g. `{1, 2.0}`) fails to
 * compile because all arguments are forced to the decayed first type.
 */
template<typename T, typename... U>
iterated(T, U...) -> iterated<std::decay_t<T>, 1 + sizeof...(U)>;

/**
 * @brief ADL-friendly free `swap`.
 */
template<typename T, sizeT N>
constexpr void swap(iterated<T, N>& a, iterated<T, N>& b)
    noexcept(noexcept(a.swap(b)))
{
    a.swap(b);
}

// ----------------------------------------------------------------------
// Tuple protocol (enables structured bindings)
// ----------------------------------------------------------------------

/// @brief `get<I>` accessor used by structured bindings.
template<std::size_t I, typename T, sizeT N>
constexpr T& get(iterated<T, N>& a) noexcept {
    static_assert(I < N, "iterated get<> index out of bounds");
    return a[I];
}

/// @copydoc get(std::size_t, iterated<T,N>&)
template<std::size_t I, typename T, sizeT N>
constexpr const T& get(const iterated<T, N>& a) noexcept {
    static_assert(I < N, "iterated get<> index out of bounds");
    return a[I];
}

/// @copydoc get(std::size_t, iterated<T,N>&)
template<std::size_t I, typename T, sizeT N>
constexpr T&& get(iterated<T, N>&& a) noexcept {
    static_assert(I < N, "iterated get<> index out of bounds");
    return std::move(a[I]);
}

// ----------------------------------------------------------------------
// Lexicographical comparisons
// ----------------------------------------------------------------------

/// @brief Element-wise equality.
template<typename T, sizeT N>
constexpr bool operator==(const iterated<T, N>& a, const iterated<T, N>& b) {
    for (sizeT i = 0; i < N; ++i) if (!(a[i] == b[i])) return false;
    return true;
}

/// @brief Element-wise inequality.
template<typename T, sizeT N>
constexpr bool operator!=(const iterated<T, N>& a, const iterated<T, N>& b) {
    return !(a == b);
}

/// @brief Lexicographical less-than.
template<typename T, sizeT N>
constexpr bool operator<(const iterated<T, N>& a, const iterated<T, N>& b) {
    for (sizeT i = 0; i < N; ++i) {
        if (a[i] < b[i]) return true;
        if (b[i] < a[i]) return false;
    }
    return false;
}

/// @brief Lexicographical greater-than.
template<typename T, sizeT N>
constexpr bool operator>(const iterated<T, N>& a, const iterated<T, N>& b)  { return  b < a; }

/// @brief Lexicographical less-or-equal.
template<typename T, sizeT N>
constexpr bool operator<=(const iterated<T, N>& a, const iterated<T, N>& b) { return !(b < a); }

/// @brief Lexicographical greater-or-equal.
template<typename T, sizeT N>
constexpr bool operator>=(const iterated<T, N>& a, const iterated<T, N>& b) { return !(a < b); }

} // namespace es

// ----------------------------------------------------------------------
// std::tuple specializations (required for structured bindings)
// ----------------------------------------------------------------------

namespace std {

/// @brief Reports the element count for structured bindings.
template<typename T, sizeT N>
struct tuple_size<es::iterated<T, N>>
    : std::integral_constant<std::size_t, N> {};

/// @brief Reports the element type at index I for structured bindings.
template<std::size_t I, typename T, sizeT N>
struct tuple_element<I, es::iterated<T, N>> {
    static_assert(I < N, "iterated tuple_element index out of bounds");
    using type = T;
};

}