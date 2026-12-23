// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

#include "meta/exbox_core.h"
#include "meta/starid.h"
#include "errors/errors.h"
#include "errors/panic.h"
#include "gc/ptr.h"
#include "gc/ops.h"
#include "typing/typing.hpp"

class alignas(8) str;

/**
 * @brief Responsible tagged value.
 *
 * Layout is still a single 64-bit tagged word (8 bytes), but `any` owns a
 * reference count when it contains a GC pointer. Copying retains, destroying
 * or resetting releases, and a GCPtr can be converted back to `::es::Ptr<T>` which
 * owns its own reference.
 *
 * The type is no longer trivially copyable; it is move-friendly and intended
 * to be passed by value.
 */
class alignas(8) any 
{
private:
    ::ESLowcode::taggedValue rawValue;

    bool hasGCPtrTag() const {
        return ::ESLowcode::extractTag(rawValue) == ::ESLowcode::TypeTag::gcPtr;
    }

    void* rawGCPtr() const {
        return static_cast<void*>(::ESLowcode::extractGCPointer(rawValue));
    }

    bool hasAtomTag() const {
        return ::ESLowcode::extractTag(rawValue) == ::ESLowcode::TypeTag::symbol;
    }

    void retainRaw() {
        if (hasGCPtrTag()) {
            void* p = rawGCPtr();
            if (p) ::es::gcRetain(p);
        } else if (hasAtomTag()) {
            atom a = ::ESLowcode::unboxAtom(rawValue);
            if (a) ::ESLowcode::retainCurrentAtom(a);
        }
    }

    void releaseRaw() {
        if (hasGCPtrTag()) {
            void* p = rawGCPtr();
            if (p) ::es::gcRelease(p);
        } else if (hasAtomTag()) {
            atom a = ::ESLowcode::unboxAtom(rawValue);
            if (a) ::ESLowcode::releaseCurrentAtom(a);
        }
    }

    void setNull() {
        rawValue = ::ESLowcode::makeSentinel(SentinelState::null);
    }

    void adoptGCPtr(void* p) {
        if (!p) {
            setNull();
            return;
        }
        rawValue = ::ESLowcode::boxGCPointer(static_cast<::ESLowcode::GCObjectHeader*>(p));
        ::es::gcRetain(p);
    }

public:
    // ------------------------------------------------------------------
    // Construction / destruction
    // ------------------------------------------------------------------

    any() { setNull(); }
    ~any() { releaseRaw(); }

    any(const any& other) : rawValue(other.rawValue) { retainRaw(); }
    any(any&& other) noexcept : rawValue(other.rawValue) {
        other.setNull();
    }

    any& operator=(const any& other) {
        if (this != &other) {
            any tmp(other);
            swap(tmp);
        }
        return *this;
    }

    any& operator=(any&& other) noexcept {
        if (this != &other) {
            releaseRaw();
            rawValue = other.rawValue;
            other.setNull();
        }
        return *this;
    }

    // Integral constructors (fixnums).
    any(char num)   { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(static_cast<signed char>(num))); }
    any(byte num)   { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(ubyte num)  { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(short num)  { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(ushort num) { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(int num)    { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(uint num)   { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(long num)   { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(unsigned long num) { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(more num)   { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }
    any(umore num)  { rawValue = ::ESLowcode::boxFixnum(static_cast<int64_t>(num)); }

    // Floating point (flt is double; no duplicate double overload).
    any(flt num) { rawValue = ::ESLowcode::boxFloat(num); }
    any(float num) { rawValue = ::ESLowcode::boxFloat(static_cast<flt>(num)); }

    // Booleans and null.
    any(bool b) { rawValue = ::ESLowcode::boxBool(b); }
    any(::std::nullptr_t) { setNull(); }

    // Strings. Definitions are in str.cpp because str is incomplete here.
    any(const str& s);
    any(str&& s);
    any(const char* s);
    any(char* s);
    any(const char* s, sizeT len);
    any(const ::std::string& s);

    // Owning GCPtr from ::es::Ptr<T>.
    template <typename T>
    any(const ::es::Ptr<T>& p) { rawValue = ::ESLowcode::makeSentinel(SentinelState::null); adoptGCPtr(static_cast<void*>(p.get())); }

    template <typename T>
    any(::es::Ptr<T>&& p) { rawValue = ::ESLowcode::makeSentinel(SentinelState::null); adoptGCPtr(static_cast<void*>(p.get())); }

    template <typename T>
    any& operator=(const ::es::Ptr<T>& p) {
        any tmp(p);
        swap(tmp);
        return *this;
    }

    any(error e) : rawValue(
        e ? ::ESLowcode::boxError(static_cast<uint64_t>(e->id))
          : ::ESLowcode::makeSentinel(SentinelState::null)
    ) {}

    // ------------------------------------------------------------------
    // Factories / raw
    // ------------------------------------------------------------------

    static any makeNull() { return any(); }
    static any makeUndefined() {
        any a;
        a.rawValue = ::ESLowcode::makeSentinel(SentinelState::undefined);
        return a;
    }

    /// Make an owning any from raw tagged bits (retains GCPtr).
    static any fromRaw(::ESLowcode::taggedValue v) {
        any a;
        if (v == 0) {
            a.setNull();
            return a;
        }
        a.rawValue = v;
        a.retainRaw();
        return a;
    }

    static any fromAtom(atom a) {
        any r;
        r.rawValue = ::ESLowcode::boxAtom(a);
        if (a) ::ESLowcode::retainCurrentAtom(a);
        return r;
    }

    static any fromError(error e) {
        if (!e) return any();
        any r;
        r.rawValue = ::ESLowcode::boxError(static_cast<uint64_t>(e->id));
        return r;
    }

    static any fromGCPtr(void* p) {
        any r;
        r.adoptGCPtr(p);
        return r;
    }

    static any fromForeign(void* p) {
        if (!p) return any();
        any r;
        r.rawValue = ::ESLowcode::boxForeign(p);
        return r;
    }

    // ------------------------------------------------------------------
    // Basic state
    // ------------------------------------------------------------------

    ::ESLowcode::taggedValue raw() const { return rawValue; }
    /// Backwards-compatible name for raw().
    ::ESLowcode::taggedValue getRaw() const { return rawValue; }
    ::ESLowcode::TypeTag tag() const { return ::ESLowcode::extractTag(rawValue); }

    bool isNull() const { return ::ESLowcode::isNull(rawValue); }
    bool isUndefined() const { return ::ESLowcode::isUndefined(rawValue); }
    bool isNothing() const { return isNull() || isUndefined(); }
    bool isBool() const { return ::ESLowcode::isBool(rawValue); }
    bool isInt() const { return ::ESLowcode::isFixnum(rawValue); }
    bool isFloat() const { return ::ESLowcode::isFloat(rawValue); }
    bool isFlt() const { return isFloat(); }
    bool isNumber() const { return isInt() || isFloat(); }
    bool isAtom() const { return ::ESLowcode::isAtom(rawValue); }
    bool isStr() const { return isAtom(); }
    bool isSymbol() const { return isAtom(); }
    bool isError() const { return ::ESLowcode::isError(rawValue); }
    bool isGCPtr() const { return hasGCPtrTag(); }
    bool isHeap() const { return isGCPtr(); }
    bool isForeign() const { return ::ESLowcode::isForeign(rawValue); }
    bool isRaw() const { return isForeign(); }
    bool isRawData() const { return isForeign(); }
    bool isPointer() const { return isGCPtr() || isForeign(); }
    bool isImmediate() const { return !isPointer(); }

    void reset() {
        releaseRaw();
        setNull();
    }

    void swap(any& other) noexcept {
        ::std::swap(rawValue, other.rawValue);
    }

    // ------------------------------------------------------------------
    // Checked accessors (panic on type mismatch)
    // ------------------------------------------------------------------

    bool asBool() const {
        if (!isBool()) doraise(InvalidAnyInterpretationError, false);
        return ::ESLowcode::unboxBool(rawValue);
    }
    int64_t asInt() const {
        if (!isInt()) doraise(InvalidAnyInterpretationError, 0);
        return ::ESLowcode::unboxFixnum(rawValue);
    }
    uint64_t asUInt() const {
        if (!isInt()) doraise(InvalidAnyInterpretationError, 0);
        return static_cast<uint64_t>(::ESLowcode::unboxFixnum(rawValue));
    }
    double asDouble() const {
        if (!isFloat()) doraise(InvalidAnyInterpretationError, 0.0);
        return ::ESLowcode::unboxFlt(rawValue);
    }
    double asFloat() const { return asDouble(); }
    double asFlt() const { return asDouble(); }
    atom asAtom() const {
        if (!isAtom()) doraise(InvalidAnyInterpretationError, brokenAtom);
        return ::ESLowcode::unboxAtom(rawValue);
    }
    error asError() const {
        if (!isError()) doraise(InvalidAnyInterpretationError, &Success);
        return ::getErrorById(static_cast<int>(::ESLowcode::unboxError(rawValue)));
    }
    void* asGCPtrRaw() const {
        if (!isGCPtr()) doraise(InvalidAnyInterpretationError, nullptr);
        return rawGCPtr();
    }
    template <typename T>
    T* asGCPtr() const {
        return static_cast<T*>(asGCPtrRaw());
    }
    void* asForeignRaw() const {
        if (!isForeign()) doraise(InvalidAnyInterpretationError, nullptr);
        return ::ESLowcode::unboxForeign(rawValue);
    }
    template <typename T>
    T* asForeign() const {
        return static_cast<T*>(asForeignRaw());
    }

    /// Convert a GCPtr to an owning ::es::Ptr<T> (adds another reference).
    template <typename T>
    ::es::Ptr<T> asPtr() const {
        void* p = asGCPtrRaw();
        if (!p) return ::es::Ptr<T>();
        return ::es::Ptr<T>(static_cast<T*>(p));
    }

    // Strings are completed in str.cpp.
    str asStr() const;
    bool tryAsStr(str& out) const;

    // ------------------------------------------------------------------
    // Optional / non-throwing accessors
    // ------------------------------------------------------------------

    ::std::optional<bool> tryAsBool() const {
        if (!isBool()) return ::std::nullopt;
        return ::ESLowcode::unboxBool(rawValue);
    }
    ::std::optional<int64_t> tryAsInt() const {
        if (!isInt()) return ::std::nullopt;
        return ::ESLowcode::unboxFixnum(rawValue);
    }
    ::std::optional<uint64_t> tryAsUInt() const {
        if (!isInt()) return ::std::nullopt;
        return static_cast<uint64_t>(::ESLowcode::unboxFixnum(rawValue));
    }
    ::std::optional<double> tryAsDouble() const {
        if (!isFloat()) return ::std::nullopt;
        return ::ESLowcode::unboxFlt(rawValue);
    }
    ::std::optional<double> tryAsFloat() const { return tryAsDouble(); }
    ::std::optional<double> tryAsFlt() const { return tryAsDouble(); }
    ::std::optional<atom> tryAsAtom() const {
        if (!isAtom()) return ::std::nullopt;
        return ::ESLowcode::unboxAtom(rawValue);
    }
    template <typename T>
    ::std::optional<::es::Ptr<T>> tryAsPtr() const {
        if (!isGCPtr()) return ::std::nullopt;
        void* p = rawGCPtr();
        if (!p) return ::es::Ptr<T>();
        return ::es::Ptr<T>(static_cast<T*>(p));
    }

    // ------------------------------------------------------------------
    // Conversions
    // ------------------------------------------------------------------

    int64_t toInt64() const {
        switch (tag()) {
            case ::ESLowcode::TypeTag::fixNum: return ::ESLowcode::unboxFixnum(rawValue);
            case ::ESLowcode::TypeTag::fltNum: return static_cast<int64_t>(::ESLowcode::unboxFlt(rawValue));
            case ::ESLowcode::TypeTag::boolOrScalar: return ::ESLowcode::unboxBool(rawValue) ? 1 : 0;
            case ::ESLowcode::TypeTag::nothing: return 0;
            default: doraise(InvalidAnyInterpretationError, 0);
        }
    }
    uint64_t toUInt64() const {
        switch (tag()) {
            case ::ESLowcode::TypeTag::fixNum: return static_cast<uint64_t>(::ESLowcode::unboxFixnum(rawValue));
            case ::ESLowcode::TypeTag::fltNum: return static_cast<uint64_t>(::ESLowcode::unboxFlt(rawValue));
            case ::ESLowcode::TypeTag::boolOrScalar: return ::ESLowcode::unboxBool(rawValue) ? 1u : 0u;
            case ::ESLowcode::TypeTag::nothing: return 0;
            default: doraise(InvalidAnyInterpretationError, 0);
        }
    }
    double toDouble() const {
        switch (tag()) {
            case ::ESLowcode::TypeTag::fixNum: return static_cast<double>(::ESLowcode::unboxFixnum(rawValue));
            case ::ESLowcode::TypeTag::fltNum: return ::ESLowcode::unboxFlt(rawValue);
            case ::ESLowcode::TypeTag::boolOrScalar: return ::ESLowcode::unboxBool(rawValue) ? 1.0 : 0.0;
            case ::ESLowcode::TypeTag::nothing: return 0.0;
            default: doraise(InvalidAnyInterpretationError, 0.0);
        }
    }
    double toFloat() const { return toDouble(); }

    // truthy()/toBool() handle string and pointer cases in str.cpp.
    bool truthy() const;
    bool toBool() const { return truthy(); }

    // Human-readable forms, implemented with str in str.cpp.
    str toString() const;
    str typeString() const;
    str typeName() const;
    str repr() const;

    // ------------------------------------------------------------------
    // Comparison / hashing
    // ------------------------------------------------------------------

    bool equals(const any& other) const { return rawValue == other.rawValue; }
    bool operator==(const any& other) const { return equals(other); }
    bool operator!=(const any& other) const { return !equals(other); }
    bool sameBits(const any& other) const { return rawValue == other.rawValue; }

    /// Numeric comparison across int/float; falls back to strict equality.
    bool numericEquals(const any& other) const {
        if (equals(other)) return true;
        if (!isNumber() || !other.isNumber()) return false;
        if (isInt() && other.isInt()) return asInt() == other.asInt();
        return toDouble() == other.toDouble();
    }

    sizeT hash() const noexcept {
        uint64_t x = rawValue;
        x ^= x >> 33;
        x *= 0xff51afd7ed558ccdULL;
        x ^= x >> 33;
        x *= 0xc4ceb9fe1a85ec53ULL;
        x ^= x >> 33;
        return static_cast<sizeT>(x);
    }
};

static_assert(sizeof(any) == 8, "any must stay a single tagged word");

std::ostream& operator<<(std::ostream& os, const any& value);
std::istream& operator>>(std::istream& is, any& value);