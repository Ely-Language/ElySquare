// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/special/stackpool.h"
#include "threads/workers/worker_pool.h"
#include "threads/workers/worker_context.h"
#include "threads/context.h"
#include "threads/special/context_switch.h"
#include "threads/directory.h"
#include "threads/messages/mailbox.h"
#include "platform/os_thread.h"

#include <memory>

namespace emstc {

thread_local WorkerContext* g_worker = nullptr;

}

namespace es {

ThreadContext* getThread() {
    if (auto* w = ::emstc::g_worker) {
        if (auto* t = w->getCurrent()) return t;
    }
    // Outside a worker (tests, tooling, the main thread) provide a lazily
    // created per-OS-thread context so allocation/string APIs remain usable.
    thread_local std::unique_ptr<ThreadContext> fallback;
    if (!fallback) {
        fallback.reset(new ThreadContext());
    }
    return fallback.get();
}

}

namespace emstc {

void workerLoop(WorkerContext* self) {
    g_worker = self;

    while (!self->isShutdown()) {
        ::es::ThreadContext* t = self->getRunQueue().pop();
        if (!t) {
            self->park();
            continue;
        }

        self->setCurrent(t);
        self->resetBudget();
        t->setState(::es::ThreadState::Running);

        // First entry populates the thread's worker context through the
        // Transfer passed to threadEntry().
        ::emstc::Transfer tr = ::emstc::switchContext(t->getStackCtx(), t);
        t->setStackCtx(tr.fctx);

        const ::es::ThreadState state = t->getState();
        if (state == ::es::ThreadState::Finished) {
            // Unregister while the context is still current so `str`
            // lookups use the dying thread's ALAR.
            const ::str id = t->identity();
            Directory::instance().unregisterThread(id);
            if (t->getMailBox()) t->getMailBox()->close();
            self->setCurrent(nullptr);

            // The stack is no longer needed. Keep the ThreadContext alive
            // until join() consumes it, to keep join() race-free.
            const auto stack = t->getStack();
            if (stack.base) {
                getStackPool().release(stack);
                t->setStack({ nullptr, 0 });
            }
            t->setState(::es::ThreadState::Terminated);
        } else {
            self->setCurrent(nullptr);
            if (state == ::es::ThreadState::Ready) {
                // Self-yielded thread: requeue it.
                self->getRunQueue().push(t);
            }
        }
    }

    g_worker = nullptr;
}

}