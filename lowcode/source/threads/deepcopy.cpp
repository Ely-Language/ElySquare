// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include <cstring>

#include "threads/messages/deepcopy.h"

namespace es {

namespace {

bool freezeWalk(const void* obj, DeepCopyContext& ctx);
void* cookWalk(const void* obj, DeepCopyContext& ctx);

bool freezeField(const void* fieldValue, const FieldDescriptor& fd, DeepCopyContext& ctx) {
    switch (fd.type) {
        case TypeKind::Primitive:
            return true;

        case TypeKind::Custom:
            doraise(NotSerializableError, false);

        case TypeKind::Array:
        case TypeKind::Dict:
            // Inline collections are values; the current frozen wire format
            // has no collection descriptor.  Reject instead of treating the
            // container's first word (GCCollectionHooks*) as an object.
            doraise(NotSerializableError, false);

        case TypeKind::GCObject:
            if (fieldValue) {
                return freezeWalk(fieldValue, ctx);
            }
            return true;

        default:
            doraise(InternalError, false);
    }
}

bool freezeWalk(const void* obj, DeepCopyContext& ctx) {
    if (!obj) return true;

    // Non-null marker: find() returns nullptr both for "absent" and for a
    // stored nullptr, so a real sentinel is required for cycle detection.
    static int visitedMarker;
    if (ctx.visited.find(obj) != nullptr) {
        return true;
    }

    if (ctx.depth >= DEEPCOPY_MAX_DEPTH) {
        doraise(SerializationDepthExceededError, false);
    }
    ctx.depth++;

    const TypeInfo* info = getTypeInfo(obj);
    if (!info) {
        doraise(MetadataCorruptedError, false);
    }

    ctx.visited.insert(obj, &visitedMarker);

    if (info->kind == TypeKind::Custom) {
        doraise(NotSerializableError, false);
    }

    for (sizeT i = 0; i < info->fieldCount; ++i) {
        const FieldDescriptor& fd = info->fields[i];
        if (fd.type == TypeKind::Primitive) continue;

        const void* fieldValue = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(obj) + fd.offset
        );

        if (!freezeField(fieldValue, fd, ctx)) {
            return false;
        }
    }

    ctx.depth--;
    return true;
}

void* cookWalk(const void* obj, DeepCopyContext& ctx) {
    if (!obj) return nullptr;

    void* existing = ctx.visited.find(obj);
    if (existing) return existing;

    if (ctx.depth >= DEEPCOPY_MAX_DEPTH) {
        doraise(SerializationDepthExceededError, nullptr);
    }
    ctx.depth++;

    const TypeInfo* info = getTypeInfo(obj);
    if (!info) {
        doraise(MetadataCorruptedError, nullptr);
    }

    if (info->kind == TypeKind::Custom) {
        doraise(NotSerializableError, nullptr);
    }

    void* newObj = allocObject(info, info->size);
    ctx.visited.insert(obj, newObj);

    for (sizeT i = 0; i < info->fieldCount; ++i) {
        const FieldDescriptor& fd = info->fields[i];
        void* dstField = static_cast<char*>(newObj) + fd.offset;
        const void* srcField = static_cast<const char*>(obj) + fd.offset;

        if (fd.type == TypeKind::Primitive) {
            std::memcpy(dstField, srcField, fd.fieldSize);
        } else if (fd.type == TypeKind::Array || fd.type == TypeKind::Dict) {
            doraise(NotSerializableError, nullptr);
        } else {
            const void* srcPtr = *reinterpret_cast<const void* const*>(srcField);
            void* cookedPtr = cookWalk(srcPtr, ctx);
            *reinterpret_cast<void**>(dstField) = cookedPtr;
        }
    }

    ctx.depth--;
    return newObj;
}

}

bool freeze(const void* obj, DeepCopyContext& ctx) {
    return freezeWalk(obj, ctx);
}

void* cook(const void* obj, DeepCopyContext& ctx) {
    return cookWalk(obj, ctx);
}

void* deepCopy(const void* obj) {
    if (!obj) return nullptr;

    // Validate the whole graph first so that a rejected object never
    // allocates half-copied garbage in the target TLAB.
    DeepCopyContext freezeCtx;
    freezeCtx.init(16);
    const bool ok = freeze(obj, freezeCtx);
    freezeCtx.release();
    if (!ok) return nullptr;

    DeepCopyContext ctx;
    ctx.init(16);
    void* result = cook(obj, ctx);
    ctx.release();
    return result;
}

} // namespace es