// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

#include <cstddef>
#include <cstdint>

#include "allocators/tlab.h"
#include "meta/meta_arena.h"
#include "meta/shape_map.h"
#include "meta/starid.h"
#include "strings/str.h"
#include "threads/special/stackpool.h"
#include "threads/workers/runqueue.h"
#include "gc/gc.h"
#include "threads/special/context_switch.h"
#include "threads/special/stack_handle.h"
#include "errors/errors.h"
#include "platform/atomics.h"

namespace ESLowcode {
class MetaArena;
struct Shape;
class ALAR;
}

namespace es {
class TLAB;
class Mailbox;
class GC;
}

namespace emstc {
class WorkerContext;
class RunQueue;
class StackPool;
}

namespace es {

/**
 * @brief Scheduler state of an Ely Thread.
 */
enum class ThreadState : ubyte {
    Ready,
    Running,
    Waiting,
    Parked,
    Finished,
    /// Set by the worker after it finished destroying the thread's stack;
    /// join() may then safely delete the ThreadContext.
    Terminated
};

/// User-level entry point of an Ely Thread.
using ThreadFn = void(*)(void*);

/**
 * @brief Context of an Ely Thread (the EMSTC isolation unit).
 *
 * Owns the per-thread metadata arena, TLAB, ALAR, mailbox and stack.
 * It does not own the WorkerContext it runs on.
 */
class ThreadContext {
private:
    ::str _identity{::str::rawAtomTag{}, 0};

    ::ESLowcode::MetaArena* metaArena = nullptr;
    ::es::TLAB* tlab = nullptr;
    ::ESLowcode::Shape* rootShape = nullptr;
    ::ESLowcode::ALAR* alar = nullptr;

    Mailbox* mailbox = nullptr;

    mutable uint64_t state_ = 0;
    ::emstc::WorkerContext* worker = nullptr;

    ::emstc::StackHandle stack{ nullptr, 0 };
    ::emstc::Context stackCtx = nullptr;
    ::emstc::Context workerCtx = nullptr;

    ThreadFn entry = nullptr;
    void* userData = nullptr;

    ThreadContext* runqueueNext = nullptr;
    friend class ::emstc::RunQueue;

    ::error lastError = nullptr;

    ::es::GC* gc_ = nullptr;

public:
    ThreadContext();
    ~ThreadContext();

    ThreadContext(const ThreadContext&) = delete;
    ThreadContext& operator=(const ThreadContext&) = delete;

    ::ESLowcode::MetaArena* getMetaArena() { return metaArena; }
    ::es::TLAB* getTLAB() { return tlab; }
    ::ESLowcode::Shape* getRootShape() { return rootShape; }
    ::ESLowcode::ALAR* getALAR() { return alar; }
    ::es::GC& getGC();

    ::str identity() const { return _identity; }
    void setIdentity(::str id) { _identity = id; }

    Mailbox* getMailBox() const { return mailbox; }
    void setMailBox(Mailbox* m);

    ThreadState getState() const {
        return static_cast<ThreadState>(::ESLowcode::atomicLoad(&state_));
    }
    void setState(ThreadState s) {
        ::ESLowcode::atomicStore(&state_, static_cast<uint64_t>(s));
    }

    ::emstc::WorkerContext* getWorker() const { return worker; }
    void setWorker(::emstc::WorkerContext* w) { worker = w; }

    ::emstc::StackHandle getStack() const { return stack; }
    void setStack(::emstc::StackHandle h) { stack = h; }

    ::emstc::Context getStackCtx() const { return stackCtx; }
    void setStackCtx(::emstc::Context c) { stackCtx = c; }

    ::emstc::Context getWorkerCtx() const { return workerCtx; }
    void setWorkerCtx(::emstc::Context c) { workerCtx = c; }

    ThreadFn getEntry() const { return entry; }
    void setEntry(ThreadFn fn) { entry = fn; }

    void* getUserData() const { return userData; }
    void setUserData(void* data) { userData = data; }

    error getLastError() const { return lastError ? lastError : &::Success; }
    void setLastError(error e) { lastError = e; }

    void safePoint();
};

/**
 * @brief Get the ThreadContext for the current execution.
 *
 * Inside a worker this returns the currently running Ely thread. Outside
 * a worker (for example in tests or tooling on the main thread) a
 * thread-local fallback context is created lazily.
 */
ThreadContext* getThread();

/// Cooperatively yield the current Ely thread to its worker.
void yieldCurrentThread();

void destroyThread(ThreadContext* t);

}