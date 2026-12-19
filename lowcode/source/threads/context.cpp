// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/context.h"

#include "allocators/tlab.h"
#include "meta/meta_arena.h"
#include "meta/shape_map.h"
#include "meta/starid.h"
#include "threads/messages/mailbox.h"
#include "threads/special/stackpool.h"
#include "threads/workers/worker_context.h"
#include "gc/gc.h"

#include <thread>

namespace es {

void setLastError(error e) {
    ThreadContext* t = getThread();
    if (t) t->setLastError(e);
}

void yieldCurrentThread() {
    ThreadContext* t = getThread();
    if (t && t->getWorker()) {
        t->setState(ThreadState::Ready);
        ::emstc::Transfer tr = ::emstc::switchContext(t->getWorkerCtx(), nullptr);
        t->setWorkerCtx(tr.fctx);
    } else {
        std::this_thread::yield();
    }
}

// Entry point invoked on the first switch into a thread context.
static void threadEntry(::emstc::Transfer tr) {
    auto* t = static_cast<::es::ThreadContext*>(tr.data);
    if (!t) return;

    // Remember the worker context we must return to.
    t->setWorkerCtx(tr.fctx);
    t->setState(::es::ThreadState::Running);

    ThreadFn fn = t->getEntry();
    if (fn) {
        fn(t->getUserData());
    }

    t->setState(::es::ThreadState::Finished);

    // Return to the worker loop. We never resume after this point.
    ::emstc::switchContext(t->getWorkerCtx(), nullptr);
}

ThreadContext::ThreadContext() {
    lastError = &::Success;
    state_ = static_cast<uint64_t>(::es::ThreadState::Ready);

    metaArena = new ::ESLowcode::MetaArena();
    alar = new ::ESLowcode::ALAR(metaArena);
    tlab = new ::es::TLAB();
    rootShape = ::ESLowcode::createRootShape(metaArena);
    gc_ = new ::es::GC();

    mailbox = new ::es::Mailbox();
    mailbox->setOwner(this);

    stack = ::emstc::getStackPool().acquire();
    if (!stack.base || stack.size == 0) {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "ThreadContext: failed to acquire stack",
            __FILE__, __LINE__
        );
    }

    void* stackTop = static_cast<char*>(stack.base) + stack.size;
    stackCtx = ::emstc::makeContext(stackTop, stack.size, threadEntry);

    worker = nullptr;
    entry = nullptr;
    userData = nullptr;
}

ThreadContext::~ThreadContext() {
    // Release the stack before destroying the logical context.
    if (stack.base) {
        ::emstc::getStackPool().release(stack);
        stack = { nullptr, 0 };
    }
    delete mailbox;
    mailbox = nullptr;
    delete alar;
    alar = nullptr;
    delete tlab;
    tlab = nullptr;
    delete metaArena;
    metaArena = nullptr;
    delete gc_;
    gc_ = nullptr;
}

::es::GC& ThreadContext::getGC() {
    return *gc_;
}

void ThreadContext::safePoint() {
    if (gc_) gc_->safePoint();
}

void ThreadContext::setMailBox(Mailbox* m) {
    mailbox = m;
    if (m) m->setOwner(this);
}

void destroyThread(ThreadContext* t) {
    if (!t) return;
    delete t;
}

}

// Retrieves and clears the current thread's last error.
::error except() {
    ::es::ThreadContext* t = ::es::getThread();
    if (!t) return &::Success;
    ::error e = t->getLastError();
    t->setLastError(&::Success);
    return e;
}