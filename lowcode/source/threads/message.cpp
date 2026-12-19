// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/messages/message.h"
#include "threads/messages/deepcopy.h"

namespace es {

Message Message::makeObject(void* obj) {
    if (!obj) {
        return Message();
    }
    void* copied = ::es::deepCopy(obj);
    if (!copied) {
        return Message::makeSentinel();
    }
    Message m;
    m.tag = MessageTag::Object;
    m.obj = copied;
    return m;
}

} // namespace es