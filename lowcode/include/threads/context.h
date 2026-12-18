// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>

#include "allocators/tlab.h"
#include "meta/meta_arena.h"
#include "meta/shape_map.h"
#include "meta/starid.h"

#include "backend/include/strings/str.h"

#include "threads/special/stackpool.h"
#include "threads/special/context_switch.h"
#include "threads/workers/runqueue.h"

#include "errors/errors.h"

namespace es {

class Mailbox;
class WorkerContext;

/**
 * @brief Scheduler state of an Ely Thread.
 *
 *  Ready    — queued in a worker's runqueue, waiting to run.
 *  Running  — currently executing on a worker.
 *  Waiting  — suspended inside call(), waiting for a reply; stack preserved.
 *  Parked   — waiting for messages in its mailbox; stack preserved.
 *  Finished — terminated; the worker will destroy it.
 */
enum class ThreadState : ubyte {
    Ready,
    Running,
    Waiting,
    Parked,
    Finished
};

/// User-level entry point of an Ely Thread.
using ThreadFn = void(*)(void*);


/**
 * @brief Context of an Ely Thread (the EMSTC isolation unit).
 *
 * One ThreadContext == one Ely Thread == one "server" in Godot terms.
 * NOT to be confused with WorkerContext (an OS thread from the pool
 * that hosts several ThreadContexts).
 *
 * Owns:
 *  - MetaArena  (Shape metadata)
 *  - TLAB       (user-object allocator)
 *  - rootShape  (base Shape)
 *  - ALAR       (string interning, local to this thread)
 *  - Mailbox    (message queue) — pointer, allocated by the runtime
 *  - StackHandle (block from StackPool: guard + stack)
 *  - fcontext handles (stackCtx / workerCtx)
 *
 * Does NOT own the WorkerContext — only references it (pinned in v1).
 */
class ThreadContext {
private:
    // base

    ::str identity;                        ///< Human-readable thread identity.
    sizeT maxStarIdCount;                  ///< Maximum StarIDs in this thread's ALAR.

    // memory containers etc

    ::ESLowcode::MetaArena* metaArena;     ///< Per-thread metadata arena.
    ::es::TLAB* tlab;                      ///< Thread-local allocation buffer.
    ::ESLowcode::Shape* rootShape;         ///< Root shape for this thread's objects.
    ::ESLowcode::ALAR* alar;               ///< Arena-Local Atom Registry.

    // communication

    Mailbox* mailbox = nullptr;            ///< Mailbox (owned by the runtime).

    // scheduling

    uint64_t state = 0;///< Scheduler state.
    WorkerContext* worker = nullptr;       ///< Worker this thread is pinned to.

    ::emstc::StackPool::StackHandle stack{ nullptr, 0 }; ///< Block from StackPool.
    ::emstc::Context stackCtx = nullptr;   ///< Saved context of THIS thread.
    ::emstc::Context workerCtx = nullptr;  ///< Saved worker context (yield target).

    ThreadFn entry = nullptr;
    void* userData = nullptr;

    ThreadContext* runqueueNext = nullptr;
    friend class ::emstc::RunQueue;

    ::error lastError;

public:
    /**
     * @brief Construct a new ThreadContext.
     *
     * Initializes all internal arenas and registries to default sizes.
     */
    ThreadContext();

    /**
     * @brief Destroy the ThreadContext and free all owned resources.
     */
    ~ThreadContext();

    /**
     * @brief Return the thread's MetaArena pointer.
     * @return Pointer to the MetaArena, or nullptr if not initialized.
     */
    ::ESLowcode::MetaArena* getMetaArena();

    /**
     * @brief Return the thread-local allocation buffer.
     * @return Pointer to the TLAB, or nullptr if not initialized.
     */
    ::es::TLAB* getTLAB();

    /**
     * @brief Return the root Shape for this thread.
     * @return Pointer to the root Shape, or nullptr if not initialized.
     */
    ::ESLowcode::Shape* getRootShape();

    /**
     * @brief Return the Arena-Local Atom Registry.
     * @return Pointer to the ALAR, or nullptr if not initialized.
     */
    ::ESLowcode::ALAR* getALAR();

    // identity

    ::str identity() const;
    void setIdentity(::str id);

    // communication

    Mailbox* getMailBox() const;
    void setMailBox(Mailbox* m);

    // scheduling 

    ThreadState getState() const {
        return static_cast<ThreadState>(::ESLowcode::atomicLoad((volatile uint64_t*)state));
    }
    void setState(ThreadState s) {
        ::ESLowcode::atomicStore(&state, static_cast<uint64_t>(s));
    }
    WorkerContext* getWorker() const;
    void setWorker(WorkerContext* w);

    // stack and fcontext

    ::emstc::StackPool::StackHandle getStack() const;
    void setStack(::emstc::StackPool::StackHandle h);
    ::emstc::Context getStackCtx() const;
    void setStackCtx(::emstc::Context c);
    ::emstc::Context getWorkerCtx() const;
    void setWorkerCtx(::emstc::Context c);

    // entry 

    ThreadFn getEntry() const;
    void setEntry(ThreadFn fn);
    void* getUserData() const;
    void setUserData(void* data);

    error getLastError() const {
        return lastError;
    }
    void setLastError(error e) {
        lastError = e;
    }

};

/**
 * @brief Get the ThreadContext for the current thread.
 * @return Pointer to the current thread's ThreadContext.
 * @note Returns nullptr if called outside of an Ely thread.
 */
ThreadContext* getThread();

/**
 * @brief Destroy a finished Ely Thread: release its stack, free its storage.
 *
 * Must be called by the worker after the thread yields with ThreadState::Finished.
 */
void destroyThread(ThreadContext* t);

}
