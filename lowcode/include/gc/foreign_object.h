// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include "gc/ptr.h"
#include "typing/typing.hpp"

namespace es {

/**
 * @brief Opaque wrapper for native resources (FILE*, sockets, C++ objects).
 * GC does NOT trace this type. Ownership is managed purely by Ptr<T> RC.
 * 
 * @note TypeInfo для этого типа регистрируется с kind = Custom, fields = nullptr.
 */
struct ForeignObject {
    void* ptr = nullptr;
    void (*dtor)(void*) = nullptr;

    ForeignObject() = default;
    
    ForeignObject(void* p, void (*d)(void*)) 
        : ptr(p), dtor(d) {}

    ~ForeignObject() {
        if (ptr && dtor) {
            dtor(ptr);
            ptr = nullptr;
            dtor = nullptr;
        }
    }

    ForeignObject(const ForeignObject&) = delete;
    ForeignObject& operator=(const ForeignObject&) = delete;
};

/**
 * @brief Factory function to wrap a native pointer into a tracked ForeignObject.
 * 
 * @param ptr Native pointer (e.g., FILE*, socket fd)
 * @param dtor Cleanup function to call when ref_count reaches 0
 * @return Ptr<ForeignObject> or empty Ptr if ptr is nullptr
 */
inline Ptr<ForeignObject> wrapForeign(void* ptr, void (*dtor)(void*)) {
    if (!ptr) {
        return Ptr<ForeignObject>();
    }
    void* userData = allocObject(&ForeignObjectTypeInfo, sizeof(ForeignObject));
    if (!userData) return Ptr<ForeignObject>();
    ForeignObject* obj = static_cast<ForeignObject*>(userData);
    new (obj) ForeignObject(ptr, dtor);
    getGCHeader(obj)->finalizer = [](void* p) {
        static_cast<ForeignObject*>(p)->~ForeignObject();
    };
    return Ptr<ForeignObject>(obj);
}

} // namespace es