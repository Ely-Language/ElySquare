// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Inline cache with speculative guard (PIC/SIC) and GC integration.
// Provides macro-based fast paths for field access, method dispatch,
// global resolution, and string interning — falling back to slow paths
// when shape version or cached pointer becomes stale.

#pragma once

#include "meta/meta_arena.h"
#include "meta/shape_map.h"
#include "meta/starid.h"

#include "threads/context.h"

namespace ESLowcode {


}

// ---------------------------------------------------------------------------
// MACRO-BASED INLINE CACHES
// ---------------------------------------------------------------------------

/**
 * @brief Field access with Profiled Inline Cache (PIC) for es::dict.
 *
 * Caches the shape pointer, shape epoch (version), and field offset.
 * On hit: direct offset-based access — O(1) with no lookup.
 * On miss: looks up the field via findPropertyOffset, updates the cache.
 *
 * Shape epoch invalidation ensures stale caches are detected when
 * a shape's layout changes (new property added).
 *
 * @note The `fieldAtom` parameter MUST be an `atom` (not a `str`) for 
 *       maximum performance, avoiding string-to-atom conversion on every access.
 *
 * @code
 *   // Equivalent to: myDict["x"]
 *   auto& v = __ELY_DICT_GET_FIELD(myDict, atom("x"));
 * @endcode
 *
 * @param obj       Pointer to the dict object (must have getShape() and data members).
 * @param fieldAtom The atom of the field to access.
 * @return          Reference to the value at the cached offset.
 */
#define __ELY_DICT_GET_FIELD(obj, fieldAtom) ([&]() -> auto& { \
    static struct FieldPIC { \
        const ::ESLowcode::Shape* cachedShape = nullptr; \
        uint16_t expectedVersion = 0; \
        uint16_t offset = 0; \
    } pic; \
    \
    auto* currentShape = (obj)->getShape(); \
    uint16_t currentVersion = ::ESLowcode::getShapeEpoche(currentShape); \
    \
    if (currentShape == pic.cachedShape && currentVersion == pic.expectedVersion) { \
        return (obj)->dataAt(pic.offset - 1); \
    } \
    \
    /* Cache miss: update PIC and perform lookup */ \
    pic.cachedShape = currentShape; \
    pic.expectedVersion = currentVersion; \
    pic.offset = ::ESLowcode::findPropertyOffset(currentShape, fieldAtom); \
    \
    if (pic.offset == ::invalidIndex) [[unlikely]] { \
        ::es::raiseble::panic( \
            ::es::ErrorCode::RuntimeError, \
            "Field not found in dict during PIC lookup", \
            __FILE__, \
            __LINE__ \
        ); \
    } \
    \
    return (obj)->dataAt(pic.offset - 1); \
}())

#ifndef __ELY_METHODPTR
/**
 * @brief Opaque type for method function pointers.
 * @note For strict standard compliance, consider defining this as a proper 
 *       function pointer type, e.g., typedef Value* (*MethodFnPtr)(void*, ...);
 */
typedef void* MethodFnPtr;
#endif

/**
 * @brief Method dispatch with Speculative Inline Cache (SIC).
 *
 * Caches the shape pointer, shape epoch, and resolved method pointer.
 * On hit: direct function call — no vtable or hash lookup.
 * On miss: resolves the method via getMethodPointerOf(), updates the cache.
 *
 * @code
 *   // Equivalent to: obj->getMethodPointerOf(atom("foo"))(obj, a)
 *   __ELY_CALL_METHOD(myObj, atom("foo"), a);
 * @endcode
 *
 * @param obj        Pointer to the object (must have getShape() and getMethodPointerOf).
 * @param methodAtom The atom of the method to call.
 * @param ...        Additional arguments forwarded to the method.
 */
#define __ELY_CALL_METHOD(obj, methodAtom, ...) ([&]() { \
    static struct MethodPIC { \
        const ::ESLowcode::Shape* cachedShape = nullptr; \
        uint16_t expectedVersion = 0; \
        MethodFnPtr fnPtr = nullptr; \
    } pic; \
    \
    auto* currentShape = (obj)->getShape(); \
    uint16_t currentVersion = ::ESLowcode::getShapeEpoche(currentShape); \
    \
    if (currentShape != pic.cachedShape || currentVersion != pic.expectedVersion) { \
        pic.cachedShape = currentShape; \
        pic.expectedVersion = currentVersion; \
        pic.fnPtr = (obj)->getMethodPointerOf(methodAtom); \
    } \
    \
    return pic.fnPtr((obj), ##__VA_ARGS__); \
}())

/**
 * @brief Global variable access with caching.
 *
 * Caches the resolved address across calls. On first access, resolves
 * the global variable's address via resolveGlobalAddress().
 *
 * @code
 *   Value& v = __ELY_GET_GLOBAL("myGlobal");
 * @endcode
 *
 * @param globalName Name of the global variable.
 * @return Reference to the global Value.
 */
#define __ELY_GET_GLOBAL(globalName) ([&]() -> Value& { \
    static Value* cachedGlobalAddr = nullptr; \
    if (!cachedGlobalAddr) { \
        cachedGlobalAddr = ::ESLowcode::resolveGlobalAddress(globalName); \
    } \
    return *cachedGlobalAddr; \
}())

/**
 * @brief Fast string interning (stardizing) with pointer-based caching.
 *
 * Caches the last pointer and its corresponding atom. If the same pointer
 * is passed again, returns the cached atom without re-hashing.
 *
 * Intended for compiler-generated strings where the pointer is stable
 * across compilations.
 *
 * @code
 *   atom id = ELY_FAST_STARIDIZE(codePtr, codeLen);
 * @endcode
 *
 * @param text_ptr Pointer to the string data.
 * @param text_len Length of the string.
 * @return Interned atom for the string.
 */
#define ELY_FAST_STARIDIZE(text_ptr, text_len) ([&]() -> atom { \
    static const char* last_ptr = nullptr; \
    static atom cached_atom = brokenAtom; \
    \
    const char* current_ptr = (text_ptr); \
    if (current_ptr == last_ptr && cached_atom != brokenAtom) { \
        return cached_atom; \
    } \
    \
    last_ptr = current_ptr; \
    return cached_atom = ::es::getThread()->getALAR()->staridize( \
        const_cast<char*>(current_ptr), text_len); \
}())