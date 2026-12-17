#include "threads/workers/worker_pool.h"
#include "threads/workers/worker_context.h"
#include "threads/context.h"
#include "threads/special/context_switch.h"
#include "platform/os_thread.h"

namespace emstc {

thread_local WorkerContext* gWorker = nullptr;

WorkerContext* getWorker() {
    return gWorker;
}

}

namespace es {

::es::ThreadContext* getThread() {
    ::emstc::WorkerContext* w = ::emstc::gWorker;
    return w ? w->getCurrent() : nullptr;
}

}

namespace emstc {

void workerLoop(WorkerContext* self) {
    gWorker = self;

    while (!self->isShutdown()) {
        ::es::ThreadContext* t = self->getRunQueue().pop();
        if (!t) { self->park(); continue; }

        self->setCurrent(t);
        self->resetBudget();
        t->setState(::es::ThreadState::Running);

        Transfer tr = switchContext(t->getStackCtx(), t);
        t->setStackCtx(tr.fctx);

        self->setCurrent(nullptr);

        switch (t->getState()) {
            case ::es::ThreadState::Ready:    self->getRunQueue().push(t); break;
            case ::es::ThreadState::Finished: ::es::destroyThread(t); break;
            case ::es::ThreadState::Waiting:
            case ::es::ThreadState::Parked:   break;
            default:                          break;
        }
    }

    gWorker = nullptr;
}

}