// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstdint>
#include "typing/typing.hpp"

namespace es {

struct TypeInfo;

enum class TypeKind : uint8_t {
    Primitive,   // int, flt, bool - no alloc
    Custom,      // ForeignObject - no trace
    GCObject,    // GC obj with fields
    Array,       // es::arr<T>
    Dict         // es::dict<T>
};

/**
 * @brief Describes a single field in a GC-managed object.
 * Used by GC to trace pointers and scan object memory.
 */
struct FieldDescriptor {
    sizeT offset;              // field offset
    sizeT fieldSize;
    TypeKind type;             // field type (Primitive, GCObject, etc.)
    const TypeInfo* pointee;   // if type == GCObject - target typeinfo (nullptr for Primitive)
};

/**
 * @brief Runtime type information for GC scanning and reflection.
 */
struct TypeInfo {
    const char* name;
    TypeKind kind;
    sizeT size;                           // Obj size in bytes
    sizeT align;                          // alignment
    const FieldDescriptor* fields;        // field decorators (nullptr для Custom/Primitive)
    sizeT fieldCount;                     // field count (0 для Custom/Primitive)
    
    // Custom types (ForeignObject):
    // - kind = Custom
    // - fields = nullptr, fieldCount = 0
    // - no GC trace, size/align for alloc
    
    // GC objs:
    // - kind = GCObject
    // - fields = массив FieldDescriptor
    // - GC scans fields with type != Primitive & trace pointee
};

extern const TypeInfo ForeignObjectTypeInfo;

} // namespace es