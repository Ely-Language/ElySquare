// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include "gc/ptr.h"
#include "gc/foreign_object.h"
#include "gc/object_header.h"
#include "meta/type_info.h"
#include "errors/errors.h"

#include <new>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace es {

// ============================================================================
// TypeInfo traits
// ============================================================================

/**
 * @brief Default TypeInfo provider.
 *
 * Types with GC pointer fields must specialize TypeInfoOf<T> and provide a
 * proper field table. The default treats T as an opaque type (no tracing).
 */
template <typename T>
struct TypeInfoOf {
    static const TypeInfo* get() {
        static const TypeInfo info{
            typeid(T).name(),
            TypeKind::Custom,
            sizeof(T),
            alignof(T),
            nullptr,
            0
        };
        return &info;
    }
};

// ============================================================================
// es::make<T>() — creates Ptr<T> (shared, auto-registered root)
// ============================================================================

template <typename T, typename... Args>
inline Ptr<T> make(const TypeInfo* info, Args&&... args) {
    if (!info) {
        doraise(InternalError, Ptr<T>());
    }
    void* userData = allocObject(info, sizeof(T));
    if (!userData) {
        doraise(OutOfMemoryError, Ptr<T>());
    }
    T* obj = static_cast<T*>(userData);
#if defined(ESL_NO_EXCEPTIONS)
    new (obj) T(std::forward<Args>(args)...);
#else
    try {
        new (obj) T(std::forward<Args>(args)...);
    } catch (...) {
        GCHeader* h = getGCHeader(obj);
        h->finalizer = nullptr;
        ::es::getGC().untrackObject(obj);
        ::es::freeCurrentTLAB(h);
        throw;
    }
#endif
    if constexpr (!std::is_trivially_destructible_v<T>) {
        GCHeader* h = getGCHeader(obj);
        h->finalizer = [](void* p) { static_cast<T*>(p)->~T(); };
    }
    return Ptr<T>(obj);
}

template <typename T>
inline Ptr<T> make() {
    return make<T>(TypeInfoOf<T>::get());
}

template <typename T, typename First, typename... Rest,
          typename = ::std::enable_if_t<
              !(::std::is_pointer_v<::std::remove_cvref_t<First>> &&
                ::std::is_same_v<
                    ::std::remove_cv_t<::std::remove_pointer_t<::std::remove_cvref_t<First>>>,
                    TypeInfo>)>>
inline Ptr<T> make(First&& first, Rest&&... rest) {
    return make<T>(TypeInfoOf<T>::get(),
                   ::std::forward<First>(first), ::std::forward<Rest>(rest)...);
}

// ============================================================================
// es::make<ForeignObject>() — specialization for native pointers
// ============================================================================

template <>
struct TypeInfoOf<ForeignObject> {
    static const TypeInfo* get() { return &ForeignObjectTypeInfo; }
};

inline Ptr<ForeignObject> makeForeign(void* nativePtr, void (*dtor)(void*)) {
    return make<ForeignObject>(nativePtr, dtor);
}

}