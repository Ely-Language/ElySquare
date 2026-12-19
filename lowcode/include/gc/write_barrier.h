// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include "gc/gc.h"

namespace es {

/**
 * @brief Write barrier for assignments into GC-managed object fields.
 *
 * `dstObj` is the object owning the field, `srcObj` the newly stored value.
 * If the destination has already been marked, the source is marked too.
 * Use assignObjectField() when the assignment itself must also be stored.
 */
inline void assignObjectField(void** dstField, void* dstObj, void* srcObj) {
    if (dstField) *dstField = srcObj;
    gcWriteBarrierObj(dstObj, srcObj);
}

inline void gcWriteBarrierField(void** dstField, void* dstObj, void* srcObj) {
    assignObjectField(dstField, dstObj, srcObj);
}

}