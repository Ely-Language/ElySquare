// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>

namespace es {

class ThreadContext;

enum class MessageTag : uint32_t {
    Sentinel = 0,
    Int      = 1,
    Double   = 2,
    Str      = 3,
};

/// Inline capacity for Str payloads in v1.
static constexpr size_t MESSAGE_INLINE_STR = 32;

/**
 * @brief A value message passed between Ely Threads.
 *
 * v1 supports Sentinel, Int, Double, and short Str (inline <= 32 bytes).
 * Larger values / structs arrive with codegen + Shape-aware deepCopy.
 *
 * This is a POD-like struct; it is deep-copied at enqueue time by Mailbox
 * (Str content is copied into the inline buffer; no pointers escape).
 */
struct Message {
    MessageTag tag = MessageTag::Sentinel;

    union {
        int64_t i;
        double  d;
    };

    uint32_t strLen = 0;
    char     strData[MESSAGE_INLINE_STR] = {};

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
        if (len > MESSAGE_INLINE_STR) len = MESSAGE_INLINE_STR; // v1 clamp
        m.strLen = static_cast<uint32_t>(len);
        if (len > 0) {
            for (size_t k = 0; k < len; ++k) m.strData[k] = p[k];
        }
        m.strData[len] = '\0';
        return m;
    }
};

/**
 * @brief Reply carrier for synchronous call().
 *
 * Lives on the caller's stack; survives context switch because the
 * caller's stack is preserved.
 */
struct ReplySlot {
    Message        reply;
    ThreadContext* owner = nullptr;
    uint64_t       ready = 0;   // 0 = pending, 1 = reply written
};

} // namespace es