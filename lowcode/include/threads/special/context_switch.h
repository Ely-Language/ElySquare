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

// Переключиться на target. Возвращает Transfer:
//   .fctx — сохранённый контекст вызывающего (куда вернуться)
//   .data — данные, переданные при обратном переключении
//
// При первом переключении в новый контекст управление уходит в entry(Transfer),
// где .fctx = сохранённый контекст вызывающего, .data = data.
// При последующих — продолжается после предыдущего switchContext в этом контексте,
// и возвращаемый Transfer содержит .fctx = контекст того, кто переключился обратно.
inline Transfer switchContext(Context target, void* data = nullptr) noexcept {
    return ::boost::context::detail::jump_fcontext(target, data);
}

// Тонкая обёртка с автосохранением текущего контекста в self.
// Возвращает data, переданные при обратном переключении.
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