// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

/**
 * @file context_switch.hpp
 * @brief Low-level thread context save/restore and switching primitives.
 *
 * Provides thin wrappers around the Boost.Context detail API
 * (`boost::context::detail::fcontext_t`) to create, switch between,
 * and execute code on alternate thread contexts. Does not own any
 * stack memory; the caller is responsible for providing and managing
 * stack storage.
 */

#include <cstddef>
#include <cstdint>

#include <boost/context/detail/fcontext.hpp>

#include "typing/typing.hpp"

namespace emstc {

/**
 * @brief Opaque handle to a saved execution context.
 *
 * A thin alias for `boost::context::detail::fcontext_t`.
 * Does not own or manage the associated stack memory — lifetime
 * and backing storage must be handled by the caller.
 */
using Context = ::boost::context::detail::fcontext_t;

/**
 * @brief Result of a context switch.
 *
 * Returned by switchContext() / ontopContext(). Contains:
 * - `fctx` — the context that performed the switch (i.e. where to
 *   return when switching back);
 * - `data` — arbitrary user data passed during the reverse switch.
 */
using Transfer = ::boost::context::detail::transfer_t;

/**
 * @brief Thread entry point signature.
 *
 * Invoked on the very first switchContext() into a newly created
 * context. Receives a Transfer whose `fctx` field holds the caller's
 * saved context and whose `data` field holds the pointer passed to
 * switchContext().
 */
using ContextEntryFn = void(*)(Transfer);

/**
 * @brief Create a new context on the given stack.
 *
 * Initializes a fresh execution context that will start running at
 * `entry` on the first switchContext() into it.
 *
 * @param stackTop Highest address of the stack region. Must be 16-byte aligned.
 * @param size     Size of the stack region in bytes. The usable stack
 *                 occupies [stackTop - size, stackTop).
 * @param entry    Entry point invoked on the first switch into this context.
 * @return         A Context handle referring to the newly created context.
 *
 * @note The stack memory is not owned; it must outlive the context and
 *       remain valid for the entire lifetime of all switches into it.
 */
inline Context makeContext(void* stackTop, sizeT size, ContextEntryFn entry) noexcept {
    return ::boost::context::detail::make_fcontext(stackTop, size, entry);
}

/**
 * @brief Switch execution to another context.
 *
 * Suspends the current context and transfers control to `target`.
 *
 * @param target  The context to switch to.
 * @param data    Arbitrary user data passed to the target context.
 * @return        A Transfer object containing:
 *                - `fctx` — the saved context of the caller (for returning
 *                  via a later switchContext() back to this point);
 *                - `data` — data passed during the reverse switch.
 *
 * @par First switch into a new context
 * Control jumps to the entry function registered with makeContext(),
 * which receives a Transfer with `fctx` = caller's saved context and
 * `data` = the pointer passed here.
 *
 * @par Subsequent switches
 * Execution resumes right after the previous switchContext() call in
 * that context, with the returned Transfer containing `fctx` = the
 * context that switched back and `data` = the data passed by it.
 */
inline Transfer switchContext(Context target, void* data = nullptr) noexcept {
    return ::boost::context::detail::jump_fcontext(target, data);
}

/**
 * @brief Switch context and automatically store the previous context.
 *
 * Convenience wrapper around switchContext() that saves the current
 * context into `self` before transferring control to `target`.
 *
 * @param self    Output: receives the saved context of the caller,
 *                allowing it to be resumed later.
 * @param target  The context to switch to.
 * @param data    Arbitrary user data passed to the target context.
 * @return        Data passed during the reverse switch back to this context.
 */
inline void* switchContextSave(Context& self, Context target, void* data = nullptr) noexcept {
    Transfer tr = ::emstc::switchContext(target, data);
    self = tr.fctx;
    return tr.data;
}

/**
 * @brief Execute `fn` on the stack of `target`, then return.
 *
 * Runs `fn` using the stack belonging to `target` without permanently
 * switching to it, then returns to the caller. Currently unused in
 * EMSTC; retained for completeness (e.g. future optimizations).
 *
 * @param target  Context whose stack should be used for execution.
 * @param data    User data forwarded to `fn`.
 * @param fn      Function to execute on the target stack.
 * @return        The Transfer returned by `fn`.
 */
inline Transfer ontopContext(Context target, void* data, Transfer (*fn)(Transfer)) noexcept {
    return ::boost::context::detail::ontop_fcontext(target, data, fn);
}

} // namespace emstc