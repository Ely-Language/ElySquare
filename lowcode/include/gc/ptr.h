// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include <cstddef>
#include <atomic>
#include <type_traits>
#include <utility>
#include "gc/object_header.h"
#include "gc/gc.h"
#include "gc/ops.h"
#include "typing/typing.hpp"

namespace es {

/**
 * @brief Reference-counted smart pointer with automatic root registration.
 *
 * Each live Ptr owns one reference count on the GC object and registers one
 * root in the current thread's RootSet. When the last reference is released
 * (and no weak reference keeps the header alive), the finalizer/destructor is
 * invoked and the storage is returned to the TLAB.
 *
 * The GC also treats any object with refCount > 0 as live, so the object is
 * safe even if only an `any` value owns a reference.
 */
template <typename T>
class Ptr {
private:
    T* data_ = nullptr;
    sizeT rootHandle_ = SIZE_MAX;  // handle in RootSet

    static void finalizerFor(void* p) {
        static_cast<T*>(p)->~T();
    }

    void ensureFinalizer() {
        if constexpr (!std::is_trivially_destructible_v<T>) {
            if (!data_) return;
            GCHeader* h = getGCHeader(data_);
            if (!h->finalizer) h->finalizer = &finalizerFor;
        }
    }

    void registerRoot() {
        if (data_ && rootHandle_ == SIZE_MAX) {
            rootHandle_ = ::es::getGC().getRootSet().addRoot(data_);
        }
    }

    void unregisterRoot() {
        if (rootHandle_ != SIZE_MAX) {
            ::es::getGC().getRootSet().removeRoot(rootHandle_);
            rootHandle_ = SIZE_MAX;
        }
    }

    void release() {
        if (data_) {
            unregisterRoot();
            T* old = data_;
            data_ = nullptr;
            ::es::gcRelease(old);
        }
    }

public:
    template <typename U> friend class Ptr;
    Ptr() = default;

    explicit Ptr(T* data) : data_(data) {
        if (data_) {
            gcRetain(data_);
            ensureFinalizer();
            registerRoot();
        }
    }

    Ptr(const Ptr& other) : data_(other.data_) {
        if (data_) {
            gcRetain(data_);
            ensureFinalizer();
            registerRoot();
        }
    }

    Ptr(Ptr&& other) noexcept
        : data_(other.data_), rootHandle_(other.rootHandle_) {
        other.data_ = nullptr;
        other.rootHandle_ = SIZE_MAX;
    }

    ~Ptr() { release(); }

    Ptr& operator=(const Ptr& other) {
        if (this != &other) {
            release();
            data_ = other.data_;
            if (data_) {
                gcRetain(data_);
                ensureFinalizer();
                registerRoot();
            }
        }
        return *this;
    }

    Ptr& operator=(Ptr&& other) noexcept {
        if (this != &other) {
            release();
            data_ = other.data_;
            rootHandle_ = other.rootHandle_;
            other.data_ = nullptr;
            other.rootHandle_ = SIZE_MAX;
        }
        return *this;
    }

    T* operator->() const { return data_; }
    T& operator*() const { return *data_; }
    T* get() const { return data_; }
    explicit operator bool() const { return data_ != nullptr; }

    sizeT use_count() const {
        return data_
            ? getGCHeader(data_)->refCount.load(std::memory_order_relaxed)
            : 0;
    }

    void reset() { release(); }

    /**
     * @brief Assign to a field of a GC object with automatic write barrier.
     */
    template <typename U>
    void assignFrom(const Ptr<U>& src) {
        T* incoming = src.data_;
        if (incoming) gcRetain(incoming);
        release();
        data_ = incoming;
        if (data_) {
            ensureFinalizer();
            registerRoot();
        }
    }

    template <typename U>
    Ptr<T>& operator=(const Ptr<U>& src) {
        assignFrom(src);
        return *this;
    }
};

}