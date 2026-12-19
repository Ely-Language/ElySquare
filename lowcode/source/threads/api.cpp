// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "meta/starid.h"
#include "threads/api.h"
#include "threads/workers/worker_pool.h"
#include "threads/workers/worker_context.h"
#include "threads/messages/mailbox.h"
#include "threads/directory.h"
#include "meta/type_info_registry.h"
#include "gc/gc.h"

#include <string>

namespace es {

// ============================================================================
// Machine initialization
// ============================================================================
void initMachine() {
    registerTypeInfo(&ForeignObjectTypeInfo);
    ::emstc::Directory::instance().init();
    ::emstc::WorkerPool::instance().init(0);
}

// ============================================================================
// Thread lifecycle
// ============================================================================
ThreadContext* spawn(str identity, ThreadFn entry, void* userData) {
    if (::emstc::WorkerPool::instance().size() == 0) {
        initMachine();
    }

    ThreadContext* t = new ThreadContext();

    // Atoms are thread-local. Copy the identity bytes into the new thread's
    // own ALAR before storing them on its context.
    const std::string idBytes(identity.cStr(), identity.length());
    char* mutableId = const_cast<char*>(idBytes.data());
    atom idAtom = t->getALAR()->staridize(mutableId, idBytes.size());
    t->setIdentity(str(str::rawAtomTag{}, idAtom));
    t->setEntry(entry);
    t->setUserData(userData);

    ::emstc::WorkerContext* w = ::emstc::WorkerPool::instance().pickRoundRobin();
    if (!w) {
        delete t;
        doraise(ThreadPoolExceededError, nullptr);
    }
    t->setWorker(w);

    ::emstc::Directory::instance().registerThread(identity, t);

    w->getRunQueue().push(t);
    w->wake();
    return t;
}

void join(ThreadContext* target) {
    if (!target) {
        doraise(ThreadNotFoundError, );
    }
    ThreadContext* self = getThread();
    if (target == self) return;

    while (target->getState() != ThreadState::Terminated) {
        yieldCurrentThread();
    }
    // join() consumes the thread handle.
    delete target;
}

// ============================================================================
// Message passing
// ============================================================================
void send(ThreadContext* target, Message msg) {
    if (!target || !target->getMailBox()) {
        doraise(ThreadNotFoundError, );
    }
    target->getMailBox()->send(msg);
}

Message call(ThreadContext* target, Message msg) {
    if (!target || !target->getMailBox()) {
        doraise(ThreadNotFoundError, Message::makeSentinel());
    }

    ReplySlot slot;
    slot.owner = getThread();
    slot.ready.store(0, std::memory_order_relaxed);
    msg.replyTo = &slot;

    if (target->getState() == ThreadState::Terminated ||
        target->getState() == ThreadState::Finished) {
        return Message::makeSentinel();
    }
    target->getMailBox()->send(msg);

    while (!slot.ready.load(std::memory_order_acquire)) {
        const ThreadState st = target->getState();
        if (st == ThreadState::Terminated || st == ThreadState::Finished) {
            // Target died without replying.
            if (slot.ready.load(std::memory_order_acquire)) break;
            return Message::makeSentinel();
        }
        yieldCurrentThread();
    }
    return slot.reply;
}

void reply(Message& request, Message response) {
    ReplySlot* slot = request.replyTo;
    if (!slot) return;
    // Clear the pointer so a forwarded message can never reply twice.
    request.replyTo = nullptr;
    slot->reply = response;
    slot->ready.store(1, std::memory_order_release);

    ThreadContext* owner = slot->owner;
    if (owner) {
        const ThreadState st = owner->getState();
        if (st == ThreadState::Waiting || st == ThreadState::Parked) {
            owner->setState(ThreadState::Ready);
            ::emstc::WorkerContext* w = owner->getWorker();
            if (w) {
                w->getRunQueue().push(owner);
                w->wake();
            }
        }
    }
}

Message receive() {
    ThreadContext* t = getThread();
    if (!t || !t->getMailBox()) {
        doraise(ThreadNotFoundError, Message::makeSentinel());
    }
    return t->getMailBox()->receive();
}

Message receiveTimeout(uint64_t ns) {
    ThreadContext* t = getThread();
    if (!t || !t->getMailBox()) {
        doraise(ThreadNotFoundError, Message::makeSentinel());
    }
    return t->getMailBox()->receiveTimeout(ns);
}

}