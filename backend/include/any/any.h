// SPDX-License-Identifier: MIT
#pragma once

#include "meta/exbox_core.h"
#include "strings/str.h"

#include "typing/typing.hpp"

typedef class alignas(8) str;

/**
 * @brief Generic value type — wraps a taggedValue for type-safe access.
 *
 * any is a thin wrapper around ESLowcode::taggedValue.
 * It provides a single accessor (getRaw()) and is used
 * as the universal value type throughout the Ely runtime.
 */
typedef class alignas(8) any {
private:
    ::ESLowcode::taggedValue rawValue; ///< The underlying tagged value.

public:
    // empty value
    any() {
        rawValue = 0ULL | TAG_NOTHING;
    }

    // int values
    any(byte num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(ubyte num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(short num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(ushort num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(int num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(uint num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(more num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }
    any(umore num) {
        rawValue = ::ESLowcode::boxFixnum((int64_t)num);
    }

    // flt values
    any(flt num) {
        rawValue = ::ESLowcode::boxFloat((flt)num);
    }
    any(double num) {
        rawValue = ::ESLowcode::boxFloat((flt)num);
    }
    // any(noised num) {
    //     rawValue = ::ESLowcode::boxFloat((flt)num);
    // }

    // str&atom
    any(atom a) {
        rawValue = ::ESLowcode::boxAtom(a);
    }
    any(str s) {
        rawValue = ::ESLowcode::boxAtom(s.localAtom);
    }
    
    // boolean
    any(bool b) {
        rawValue = ::ESLowcode::boxBool(b);
    }

    // TODO ERRORS




    /**
     * @brief Get the raw tagged value.
     * @return The underlying taggedValue.
     */
    ::ESLowcode::taggedValue getRaw() {
        return this->rawValue;
    }

    str typeString() const {
        ::ESLowcode::TypeTag rt = ::ESLowcode::getTypeTag(rawValue);

        switch (rt) {
            case ::ESLowcode::TypeTag::boolOrScalar: return "bool";
            case ::ESLowcode::TypeTag::error: return "error";
            case ::ESLowcode::TypeTag::fixNum: return "int";
            case ::ESLowcode::TypeTag::fltNum: return "flt";
            case ::ESLowcode::TypeTag::gcPtr: return "ptr";
            case ::ESLowcode::TypeTag::nothing: return "null";
            case ::ESLowcode::TypeTag::rawOrFFI: return "rawObject"; // freeze() result as example
            case ::ESLowcode::TypeTag::symbol: return "str";
        }
    }

    
    
    // IS
    
    bool isInt() {
        return ::ESLowcode::isFixnum(rawValue);
    }
    bool isFlt() {
        return ::ESLowcode::isFloat(rawValue);
    }
    bool isBool() {
        return ::ESLowcode::isBool(rawValue);
    }
    bool isStr() {
        return ::ESLowcode::isAtom(rawValue);
    }
    bool isError() {
        return ::ESLowcode::isError(rawValue);
    }
    bool isHeap() {
        return ::ESLowcode::isGCPointer(rawValue);
    }
    bool isRawData() {
        return ::ESLowcode::isForeign(rawValue);
    }
    bool isNull() {
        return ::ESLowcode::isNull(rawValue);
    }

    


};