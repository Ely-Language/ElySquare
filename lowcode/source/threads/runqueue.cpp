// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/workers/runqueue.h"
#include "threads/context.h"

namespace emstc {

void RunQueue::push(::es::ThreadContext* t) {
    ::es::SpinGuard g(_mu);

    t->runqueueNext = nullptr;
    if (_tail) {
        _tail->runqueueNext = t;
    } else {
        _head = t;
    }

    _tail = t;
    _count++;
}

::es::ThreadContext* RunQueue::pop() {
    ::es::SpinGuard g(_mu);
    if (!_head) return nullptr;

    ::es::ThreadContext* t = _head;
    _head = t->runqueueNext;
    t->runqueueNext = nullptr;

    if (!_head) _tail = nullptr;

    _count--;
    return t;
}

bool RunQueue::empty() const {
    ::es::SpinGuard g(_mu);
    return _head == nullptr;
}

size_t RunQueue::size() const {
    ::es::SpinGuard g(_mu);
    return _count;
}

}