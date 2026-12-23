// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include "threads/context.h"
#include "meta/shape_map.h"
#include "collections/array/array.h"
#include "strings/str.h"
#include "typing/typing.hpp"
#include <utility>
#include <unordered_map>
#include <map>

namespace es {

/**
 * @brief Shape-based dictionary with O(1) property access via hidden class transitions.
 * 
 * @details This dictionary uses a Shape DAG (Directed Acyclic Graph) to track property layouts.
 *          Each time a new property is added, the dictionary transitions to a new Shape,
 *          allowing subsequent property accesses to be resolved via precomputed offsets
 *          without hash table lookups.
 * 
 * @tparam T The type of values stored in the dictionary.
 */
template<typename T>
class dict {
public:
    /// GC hook: trace raw GC-pointer values stored by value in this dict.
    static void gcTrace(const void* obj);

private:
    /// First member by contract: GC reads this hook for TypeKind::Dict fields.
    inline static const ::es::GCCollectionHooks gcHooks_{&dict::gcTrace};
    const ::es::GCCollectionHooks* gcHook_ = &gcHooks_;
    ::ESLowcode::Shape* currentShape;
    arr<T> data;

public:
    /**
     * @brief Default constructor. Initializes with the root Shape.
     */
    dict() {
        currentShape = getThread()->getRootShape();
    }

    /**
     * @brief Appends a new property to the dictionary, triggering a shape transition.
     * @param key   The atom key of the property.
     * @param value The value to store.
     */
    void append(atom key, T value) {
        const uint16_t existing = ::ESLowcode::findPropertyOffset(currentShape, key);
        if (existing != ::invalidIndex) {
            data[existing - 1] = ::std::move(value);
            return;
        }
        sizeT index = data.length() + 1;
        currentShape = ::ESLowcode::transitionShape(currentShape, key, static_cast<uint16_t>(index));
        data.append(::std::move(value));
    }

    /**
     * @brief Appends a new property to the dictionary, triggering a shape transition.
     * @param key   The string key of the property.
     * @param value The value to store.
     */
    void append(str key, T value) {
        append(key.getAtom(), ::std::move(value));
    }

    /**
     * @brief Returns the number of properties in the dictionary.
     * @return The current property count.
     */
    sizeT length() const { 
        return data.length(); 
    }

    /// Element access by raw slot index (used by generated inline caches).
    T& dataAt(sizeT index) { return data[index]; }
    const T& dataAt(sizeT index) const { return data[index]; }

    // --------------------------------------------------------------
    // Element Access
    // --------------------------------------------------------------

    /**
     * @brief Access or create element by string key.
     * 
     * @details If the key exists, returns a reference to the stored value.
     *          If the key doesn't exist, creates a new entry with a default-constructed
     *          value (T{}) and returns a reference to it.
     * 
     * @param key The string key to look up or create.
     * @return Reference to the value associated with the key.
     */
    T& operator[](const str& key) {
        atom a = key.getAtom();
        uint16_t offset = ::ESLowcode::findPropertyOffset(currentShape, a);
        
        if (offset == ::invalidIndex) {
            append(key, T{});
            offset = ::ESLowcode::findPropertyOffset(currentShape, a);
        }
        
        return data[offset - 1];
        // TODO: Если T не имеет конструктора по умолчанию, здесь будет ошибка компиляции.
        // В таком случае потребуется emplace или другой механизм.
    }

    /**
     * @brief Access or create element by atom key.
     * @param key The atom key to look up or create.
     * @return Reference to the value associated with the key.
     */
    T& operator[](atom key) {
        uint16_t offset = ::ESLowcode::findPropertyOffset(currentShape, key);
        
        if (offset == ::invalidIndex) {
            append(key, T{});
            offset = ::ESLowcode::findPropertyOffset(currentShape, key);
        }
        
        return data[offset - 1];
    }

    /**
     * @brief Read-only access by string key.
     * @param key The string key to look up.
     * @return Const reference to the value.
     * @throws RuntimeError if the key doesn't exist.
     */
    const T& operator[](const str& key) const {
        atom a = key.getAtom();
        uint16_t offset = ::ESLowcode::findPropertyOffset(currentShape, a);
        
        if (offset == ::invalidIndex) [[unlikely]] {
            ::es::raiseble::panic(
                ::es::ErrorCode::RuntimeError,
                "Key not found in dict",
                __FILE__,
                __LINE__
            );
        }
        
        return data[offset - 1];
    }

    /**
     * @brief Read-only access by atom key.
     * @param key The atom key to look up.
     * @return Const reference to the value.
     * @throws RuntimeError if the key doesn't exist.
     */
    const T& operator[](atom key) const {
        uint16_t offset = ::ESLowcode::findPropertyOffset(currentShape, key);
        
        if (offset == ::invalidIndex) [[unlikely]] {
            ::es::raiseble::panic(
                ::es::ErrorCode::RuntimeError,
                "Key not found in dict",
                __FILE__,
                __LINE__
            );
        }
        
        return data[offset - 1];
    }

    // --------------------------------------------------------------
    // Iteration and Extraction
    // --------------------------------------------------------------

    /**
     * @brief Applies a function to each key-value pair in the dictionary.
     * 
     * @details Iterates in the order of property insertion. 
     *          The provided function receives the property atom and a reference to the value.
     * 
     * @tparam Func Callable type accepting (atom, T&).
     * @param func  The function to apply.
     * 
     * @code
     * d.foreach([](atom key, int& val) {
     *     val *= 2;
     * });
     * @endcode
     */
    template<typename Func>
    void foreach(Func&& func) {
        if (!currentShape || currentShape->propertyCount == 0) return;
        for (uint16_t i = 0; i < currentShape->propertyCount; ++i) {
            func(currentShape->propArray[i].nameAtom, data[i]);
        }
    }

    template<typename Func>
    void foreach(Func&& func) const {
        if (!currentShape || currentShape->propertyCount == 0) return;
        for (uint16_t i = 0; i < currentShape->propertyCount; ++i) {
            func(currentShape->propArray[i].nameAtom, data[i]);
        }
    }

    /**
     * @brief Extracts all property keys into a chunked array.
     * @return An arr<atom> containing all keys in insertion order.
     */
    arr<atom> keys() const {
        arr<atom> result;
        if (currentShape) {
            for (uint16_t i = 0; i < currentShape->propertyCount; ++i) {
                result.append(currentShape->propArray[i].nameAtom);
            }
        }
        return result;
    }

    /**
     * @brief Extracts all property values into a chunked array.
     * @return An arr<T> containing all values in insertion order.
     */
    arr<T> values() const {
        return data; // Uses arr's efficient copy constructor
    }

    ::ESLowcode::Shape* getShape() {
        return currentShape;
    }
    const ::ESLowcode::Shape* getShape() const {
        return currentShape;
    }

    // --------------------------------------------------------------
    // Factory Methods
    // --------------------------------------------------------------

    /**
     * @brief Creates a "finished" (baked) dictionary from an initializer list.
     * 
     * @details This is the recommended way to create a dictionary with known properties,
     *          as it mimics object literal creation. Properties are added in the exact
     *          order they appear in the list, ensuring deterministic Shape creation.
     * 
     * @param init Initializer list of key-value pairs.
     * @return A fully constructed dict.
     * 
     * @code
     * auto d = dict<int>::finished({
     *     {"x", 10},
     *     {"y", 20}
     * });
     * @endcode
     */
    static dict finished(::std::initializer_list<::std::pair<str, T>> init) {
        dict result;
        for (const auto& pair : init) {
            result.append(pair.first, pair.second);
        }
        return result;
    }

    /**
     * @brief Constructs a dictionary from a std::map.
     * 
     * @details Because std::map iterates in sorted key order, this constructor
     *          guarantees deterministic Shape creation. Dictionaries created from
     *          the same set of keys will share the same Shape.
     * 
     * @tparam MapKey   Key type (must be convertible to str).
     * @tparam MapValue Value type (must be convertible to T).
     * @param map       The source std::map.
     */
    template<typename MapKey, typename MapValue, typename Compare, typename Alloc>
    explicit dict(const ::std::map<MapKey, MapValue, Compare, Alloc>& map) {
        for (const auto& pair : map) {
            append(str(pair.first), static_cast<T>(pair.second));
        }
    }

    /**
     * @brief Constructs a dictionary from a std::unordered_map.
     * 
     * @warning SHAPE NON-DETERMINISM: std::unordered_map has non-deterministic 
     *          iteration order. Creating a dict from it will result in a Shape 
     *          that depends on hash bucket ordering, defeating the purpose of 
     *          Shape sharing. Use only when Shape identity does not matter, 
     *          or prefer std::map / std::initializer_list.
     * 
     * @tparam MapKey   Key type (must be convertible to str).
     * @tparam MapValue Value type (must be convertible to T).
     * @param map       The source std::unordered_map.
     */
    template<typename MapKey, typename MapValue, typename Hash, typename KeyEqual, typename Alloc>
    explicit dict(const ::std::unordered_map<MapKey, MapValue, Hash, KeyEqual, Alloc>& map) {
        for (const auto& pair : map) {
            append(str(pair.first), static_cast<T>(pair.second));
        }
    }

    /**
     * @brief checks if `dict` has property with the key of `name`
     * 
     * @param name name of the parameter you want to check
     * 
     * @return bool value: true if there is field with same key, or false
     */
    bool has(str name) const {
        return ::ESLowcode::hasProperty(currentShape, name.getAtom());
    }
    /**
     * @brief checks if `dict` has property with the key of `name`
     * 
     * @param name atom of the property
     * 
     * @return bool value: true if there is field with same key, or false
     */
    bool has(atom name) const {
        return ::ESLowcode::hasProperty(currentShape, name);
    }
};

template<typename T>
void dict<T>::gcTrace(const void* obj) {
    const auto* self = static_cast<const dict*>(obj);
    arr<T>::gcTrace(&self->data);
}

template<typename T>
struct GCCollectionElement<dict<T>> {
    static void trace(const dict<T>& v) {
        dict<T>::gcTrace(&v);
    }
};

}