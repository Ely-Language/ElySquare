// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include <cstring>

#include "threads/special/frozen_reader.h"
#include "gc/object_header.h"
#include "meta/type_info_registry.h"
#include "errors/errors.h"
#include "threads/context.h"

namespace es {

namespace {
constexpr uint8_t kMarkerNull = 0;
constexpr uint8_t kMarkerObject = 1;
constexpr uint8_t kMarkerCycle = 2;
constexpr sizeT kMaxDepth = 256;

inline bool readU32(const char*& in, const char* end, uint32_t& out) {
    if (static_cast<sizeT>(end - in) < sizeof(uint32_t)) return false;
    std::memcpy(&out, in, sizeof(uint32_t));
    in += sizeof(uint32_t);
    return true;
}
}

void* FrozenReader::read(const Frozen& frozen) {
    if (!frozen.payload || frozen.payloadSize == 0) {
        doraise(DeserializationError, nullptr);
    }
    const char* in = frozen.payload;
    const char* start = frozen.payload;
    const char* end = frozen.payload + frozen.payloadSize;

    VisitedMap visited;
    visited.init(64);
    void* result = decodeObject(in, start, end, visited, 0);
    visited.release();
    return result;
}

void* FrozenReader::decodeObject(const char*& in, const char* start,
                                 const char* end, VisitedMap& visited, sizeT depth) {
    if (in >= end) {
        doraise(DeserializationError, nullptr);
    }
    const uint8_t marker = static_cast<uint8_t>(*in++);
    if (marker == kMarkerNull) return nullptr;

    if (marker == kMarkerCycle) {
        uint32_t offset = 0;
        if (!readU32(in, end, offset)) {
            doraise(DeserializationError, nullptr);
        }
        void* found = visited.find(reinterpret_cast<void*>(
            static_cast<uintptr_t>(offset)));
        if (!found) {
            doraise(DeserializationError, nullptr);
        }
        return found;
    }

    if (marker != kMarkerObject) {
        doraise(DeserializationError, nullptr);
    }
    if (depth >= kMaxDepth) {
        doraise(SerializationDepthExceededError, nullptr);
    }

    uint32_t typeHash = 0;
    uint32_t payloadSize = 0;
    if (!readU32(in, end, typeHash) || !readU32(in, end, payloadSize)) {
        doraise(DeserializationError, nullptr);
    }

    const TypeInfo* info = TypeInfoRegistry::instance().lookup(typeHash);
    if (!info) {
        doraise(DeserializationError, nullptr);
    }
    if (info->kind == TypeKind::Custom) {
        doraise(NotSerializableError, nullptr);
    }
    if (payloadSize > static_cast<sizeT>(end - in)) {
        doraise(DeserializationError, nullptr);
    }

    void* newObj = allocObject(info, info->size);
    if (!newObj) {
        doraise(OutOfMemoryError, nullptr);
    }

    const uint32_t objOffset = static_cast<uint32_t>(in - start);
    visited.insert(reinterpret_cast<void*>(
        static_cast<uintptr_t>(objOffset)), newObj);

    for (sizeT i = 0; i < info->fieldCount; ++i) {
        const FieldDescriptor& fd = info->fields[i];
        if (fd.offset + fd.fieldSize > info->size) {
            doraise(DeserializationError, nullptr);
        }
        void* dstField = static_cast<char*>(newObj) + fd.offset;
        decodeField(dstField, fd, in, start, end, visited, depth + 1);
    }
    return newObj;
}

void FrozenReader::decodeField(void* dstField, const FieldDescriptor& fd,
                               const char*& in, const char* start,
                               const char* end, VisitedMap& visited, sizeT depth) {
    switch (fd.type) {
        case TypeKind::Primitive:
            if (static_cast<sizeT>(end - in) < fd.fieldSize) {
                doraise(DeserializationError, );
            }
            if (fd.fieldSize) std::memcpy(dstField, in, fd.fieldSize);
            in += fd.fieldSize;
            break;

        case TypeKind::GCObject: {
            void* ptr = decodeObject(in, start, end, visited, depth);
            *reinterpret_cast<void**>(dstField) = ptr;
            break;
        }
        case TypeKind::Array:
        case TypeKind::Dict:
            doraise(NotSerializableError, );
        case TypeKind::Custom:
            doraise(NotSerializableError, );
    }
}

}