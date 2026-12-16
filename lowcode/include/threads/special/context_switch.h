// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief Context switching — low-level thread context save/restore.
 *
 * Wraps platform-specific context APIs (ucontext_t on POSIX,
 * CONTEXT on Windows) to save and restore thread execution state.
 *
 */

#include <cstddef>
#include <cstdint>

#include <boost/context/detail/fcontext.hpp>

#include "typing/typing.hpp"

namespace emstc {

// Opaque context handle (void*). Does not own the stack memory.
using Context = ::boost::context::detail::fcontext_t;

// Switch result:
//   fctx — saved context of whoever called switchContext (where to return)
//   data — data passed during the reverse switch
using Transfer = ::boost::context::detail::transfer_t;

// Thread entry point. Called on the first switchContext to this context.
using ContextEntryFn = void(*)(Transfer);

// Create a context on the stack [stackTop - size, stackTop).
// stackTop is the highest address, 16-aligned.
// entry is called on the first switchContext to this context;
// receives Transfer{fctx = caller's context, data = passed to switchContext}.
inline Context makeContext(void* stackTop, sizeT size, ContextEntryFn entry) noexcept {
    return ::boost::context::detail::make_fcontext(stackTop, size, entry);
}

// Switch to target. Returns Transfer:
//   .fctx — saved caller context (where to return)
//   .data — data passed during the reverse switch
//
// On the first switch to a new context, control goes to entry(Transfer),
// where .fctx = saved caller context, .data = data.
// On subsequent switches — execution resumes after the previous switchContext in this context,
// and the returned Transfer contains .fctx = context of whoever switched back.
inline Transfer switchContext(Context target, void* data = nullptr) noexcept {
    return ::boost::context::detail::jump_fcontext(target, data);
}

// Thin wrapper with auto-saving current context into self.
// Returns data passed during the reverse switch.
inline void* switchContextSave(Context& self, Context target, void* data = nullptr) noexcept {
    Transfer tr = ::emstc::switchContext(target, data);
    self = tr.fctx;
    return tr.data;
}

// ontop: выполнить fn на стеке target, затем вернуться. В EMSTC не используется,
// оставлен для полноты (например, для будущих оптимизаций).
inline Transfer ontopContext(Context target, void* data, Transfer (*fn)(Transfer)) noexcept {
    return ::boost::context::detail::ontop_fcontext(target, data, fn);
}

}