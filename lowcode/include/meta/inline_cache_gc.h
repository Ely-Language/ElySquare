// SPDX-License-Identifier: MIT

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
 * @brief Field access with Profiled Inline Cache (PIC).
 *
 * Caches the shape pointer, shape epoch (version), and field offset.
 * On hit: direct offset-based access — O(1) with no lookup.
 * On miss: looks up the field, updates the cache.
 *
 * Shape epoch invalidation ensures stale caches are detected when
 * a shape's layout changes (new property added).
 *
 * @code
 *   // Equivalent to: obj->data[obj->getOffsetOf("a")]
 *   Value& v = __ELY_DICT_GET_FIELD(myDict, "a", __ELY_CACHED_SYMBOL_A);
 * @endcode
 *
 * @param obj Pointer to the object (must have @p shape and @p data members).
 * @param fieldName String name of the field.
 * @param fieldSymbolId Symbol ID (unused in the macro; reserved for future use).
 * @return Reference to the Value at the cached offset.
 */
#define __ELY_DICT_GET_FIELD(obj, fieldName, fieldSymbolId) ([&]() -> Value& { \
    static struct FieldPIC { \
        const ::ESLowcode::Shape* cachedShape = nullptr; \
        uint16_t expectedVersion = 0; \
        uint32_t offset = 0; \
    } pic; \
    uint16_t currentVersion = ::ESLowcode::getShapeEpoche((obj)->shape); \
    if ((obj)->shape == pic.cachedShape && currentVersion == pic.expectedVersion) { \
        return (obj)->data[pic.offset]; \
    } \
    pic.cachedShape = (obj)->shape; \
    pic.expectedVersion = currentVersion; \
    pic.offset = (obj)->getOffsetOf(fieldName); \
    return (obj)->data[pic.offset]; \
}())

#ifndef __ELY_METHODPTR
/**
 * @brief Opaque type for method function pointers.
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
 *   // Equivalent to: obj->getMethodPointerOf("foo")(obj, a)
 *   __ELY_CALL_METHOD(myDict, "foo", a);
 * @endcode
 *
 * @param obj Pointer to the object (must have @p shape and @p getMethodPointerOf).
 * @param methodName String name of the method.
 * @param ... Additional arguments forwarded to the method.
 */
#define __ELY_CALL_METHOD(obj, methodName, ...) ([&]() { \
    static struct MethodPIC { \
        const ::ESLowcode::Shape* cachedShape = nullptr; \
        uint16_t expectedVersion = 0; \
        MethodFnPtr fnPtr = nullptr; \
    } pic; \
    \
    uint16_t currentVersion = ::ESLowcode::getShapeEpoche((obj)->shape); \
    if ((obj)->shape != pic.cachedShape || currentVersion != pic.expectedVersion) { \
        pic.cachedShape = (obj)->shape; \
        pic.expectedVersion = currentVersion; \
        pic.fnPtr = (obj)->getMethodPointerOf(methodName); \
    } \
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
    return cached_atom = getThread().getALAR().staridize(const_cast<char*>(current_ptr), text_len); \
}())
