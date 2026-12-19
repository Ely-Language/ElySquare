// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "errors/errors.h"
#include "typing/typing.hpp"

namespace es {

class ThreadContext;
struct ReplySlot;

enum class MessageTag : uint32_t {
    Sentinel = 0,
    Int      = 1,
    Double   = 2,
    Str      = 3,
    Error    = 4,
    Object   = 5,
};

static constexpr sizeT MESSAGE_INLINE_STR = 32;

struct Message {
    MessageTag tag = MessageTag::Sentinel;

    union {
        int64_t     i;
        double      d;
        const Error* err;
        void*       obj;
    };

    uint32_t strLen = 0;
    char     strData[MESSAGE_INLINE_STR + 1] = {};   // +1 for '\0'
    struct ReplySlot* replyTo = nullptr;

    Message() : tag(MessageTag::Sentinel), i(0) {}

    static Message makeInt(int64_t v) {
        Message m; m.tag = MessageTag::Int; m.i = v; return m;
    }
    static Message makeDouble(double v) {
        Message m; m.tag = MessageTag::Double; m.d = v; return m;
    }
    static Message makeSentinel() {
        return Message();
    }
    static Message makeStr(const char* p, size_t len) {
        Message m;
        m.tag = MessageTag::Str;
        if (len > MESSAGE_INLINE_STR) len = MESSAGE_INLINE_STR;
        m.strLen = static_cast<uint32_t>(len);
        if (len > 0 && p) {
            for (sizeT k = 0; k < len; ++k) m.strData[k] = p[k];
        }
        m.strData[len] = '\0';
        return m;
    }
    static Message makeError(const Error* e) {
        Message m;
        m.tag = MessageTag::Error;
        m.err = e ? e : &UnknownError;
        return m;
    }
    /**
     * Create an Object message. The object is deep-copied immediately.
     * @param obj Pointer to user data of a GC object (with header).
     * @return Message with tag=Object and obj pointing to the copied object.
     */
    static Message makeObject(void* obj);
};

struct ReplySlot {
    Message         reply;
    ThreadContext*  owner = nullptr;
    std::atomic<uint64_t> ready{0};
};

} // namespace es