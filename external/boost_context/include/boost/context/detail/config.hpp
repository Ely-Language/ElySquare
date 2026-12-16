//          Copyright Oliver Kowalke 2014.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// Modified for Ely, ElySquare and Elica (2026): dropped Boost.Config / Boost.Detail / auto_link.
// Targets g++ / clang++ (Linux, Windows MinGW), static build.
// Asm files untouched — all architectures preserved.

#ifndef BOOST_CONTEXT_DETAIL_CONFIG_H
#define BOOST_CONTEXT_DETAIL_CONFIG_H

#include <cstddef>
#include <utility>

// --- Visibility: static build ---
#ifdef BOOST_CONTEXT_DECL
# undef BOOST_CONTEXT_DECL
#endif
#define BOOST_CONTEXT_DECL

// --- Calling convention ---
#undef BOOST_CONTEXT_CALLDECL
#if (defined(_M_IX86) || defined(__i386__) || defined(__i386)) && defined(_WIN32)
# define BOOST_CONTEXT_CALLDECL __cdecl
#else
# define BOOST_CONTEXT_CALLDECL
#endif

// --- C++14 integer_sequence detection (SD-6) ---
#define BOOST_CONTEXT_NO_CXX14_INTEGER_SEQUENCE
#if defined(__cpp_lib_integer_sequence) && __cpp_lib_integer_sequence >= 201304
# undef BOOST_CONTEXT_NO_CXX14_INTEGER_SEQUENCE
#endif

// --- Execution context: 2 = fcontext (we do not use segmented stacks) ---
#if ! defined(BOOST_EXECUTION_CONTEXT)
# define BOOST_EXECUTION_CONTEXT 2
#endif

// --- Cache constants (C++11 constexpr is always available on g++/clang++) ---
static constexpr std::size_t cache_alignment{ 64 };
static constexpr std::size_t cacheline_length{ 64 };
static constexpr std::size_t prefetch_stride{ 4 * cacheline_length };

// --- libstdc++ / cxxabi.h detection ---
#if defined(__GLIBCPP__) || defined(__GLIBCXX__) || \
    (defined(__has_include) && __has_include(<cxxabi.h>))
# define BOOST_CONTEXT_HAS_CXXABI_H
#endif

#if defined(BOOST_CONTEXT_HAS_CXXABI_H)
# include <cxxabi.h>
#endif

#endif // BOOST_CONTEXT_DETAIL_CONFIG_H