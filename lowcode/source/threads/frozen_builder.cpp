// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include <cstring>
#include <new>
#include <vector>

#include "threads/special/frozen_builder.h"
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

inline void appendU32(std::vector<char>& out, uint32_t v) {
    const size_t pos = out.size();
    out.resize(pos + sizeof(v));
    std::memcpy(out.data() + pos, &v, sizeof(v));
}
}

Frozen FrozenBuilder::build(const void* obj) {
    if (!obj) {
        doraise(InternalError, Frozen());
    }
    const TypeInfo* info = getTypeInfo(obj);
    if (!info) {
        doraise(MetadataCorruptedError, Frozen());
    }
    if (info->kind == TypeKind::Custom) {
        doraise(NotSerializableError, Frozen());
    }

    std::vector<char> out;
    out.reserve(256);
    VisitedMap visited;
    visited.init(64);
    encodeObject(obj, out, visited, 0);
    visited.release();

    if (out.size() > UINT32_MAX) {
        doraise(SerializationError, Frozen());
    }

    char* payload = new (std::nothrow) char[out.size()];
    if (!payload) {
        doraise(OutOfMemoryError, Frozen());
    }
    std::memcpy(payload, out.data(), out.size());

    Frozen f;
    f.typeHash = TypeInfoRegistry::hashName(info->name);
    f.payloadSize = static_cast<uint32_t>(out.size());
    f.payload = payload;
    return f;
}

void FrozenBuilder::encodeObject(const void* obj, std::vector<char>& out,
                                 VisitedMap& visited, sizeT depth) {
    if (!obj) {
        out.push_back(static_cast<char>(kMarkerNull));
        return;
    }

    if (depth >= kMaxDepth) {
        doraise(SerializationDepthExceededError, );
    }

    if (void* existing = visited.find(obj)) {
        out.push_back(static_cast<char>(kMarkerCycle));
        appendU32(out, static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(existing)));
        return;
    }

    const TypeInfo* info = getTypeInfo(obj);
    if (!info) {
        doraise(MetadataCorruptedError, );
    }
    if (info->kind == TypeKind::Custom) {
        doraise(NotSerializableError, );
    }

    out.push_back(static_cast<char>(kMarkerObject));
    // Make the type discoverable by the reader without requiring callers
    // to pre-register every TypeInfo manually.
    TypeInfoRegistry::instance().registerType(info);
    appendU32(out, TypeInfoRegistry::hashName(info->name));
    const size_t sizePos = out.size();
    appendU32(out, 0); // placeholder
    const size_t fieldsStart = out.size();
    const uint32_t objectOffset = static_cast<uint32_t>(fieldsStart);
    visited.insert(obj, reinterpret_cast<void*>(
        static_cast<uintptr_t>(objectOffset)));

    for (sizeT i = 0; i < info->fieldCount; ++i) {
        const FieldDescriptor& fd = info->fields[i];
        if (fd.offset + fd.fieldSize > info->size) {
            doraise(SerializationError, );
        }
        const void* fieldValue = static_cast<const char*>(obj) + fd.offset;
        encodeField(fieldValue, fd, out, visited, depth + 1);
    }

    const uint32_t payloadSize =
        static_cast<uint32_t>(out.size() - fieldsStart);
    std::memcpy(out.data() + sizePos, &payloadSize, sizeof(payloadSize));
}

void FrozenBuilder::encodeField(const void* fieldValue, const FieldDescriptor& fd,
                                std::vector<char>& out, VisitedMap& visited, sizeT depth) {
    switch (fd.type) {
        case TypeKind::Primitive: {
            const size_t pos = out.size();
            out.resize(pos + fd.fieldSize);
            if (fd.fieldSize) std::memcpy(out.data() + pos, fieldValue, fd.fieldSize);
            break;
        }
        case TypeKind::GCObject: {
            const void* ptr = *reinterpret_cast<const void* const*>(fieldValue);
            encodeObject(ptr, out, visited, depth);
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