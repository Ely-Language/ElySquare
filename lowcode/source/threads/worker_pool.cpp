// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/workers/worker_pool.h"

#include <cstddef>
#include <new>

#include "allocators/page_mgr.h"
#include "errors/panic.h"
#include "errors/error_codes.h"
#include "threads/workers/worker_context.h"

namespace emstc {

namespace {

inline size_t alignUp(size_t v, size_t a) {
    return (v + a - 1) & ~(a - 1);
}

void workerEntryThunk(void* arg) {
    workerLoop(static_cast<WorkerContext*>(arg));
}

}

WorkerPool& WorkerPool::instance() {
    static WorkerPool pool;
    return pool;
}

WorkerPool::~WorkerPool() {
    shutdown();
}

void WorkerPool::init(size_t workerCount) {
    if (count_ != 0) return;
    if (workerCount == 0) workerCount = ::ESLowcode::osHardwareConcurrency();

    const size_t slotsBytes   = alignUp(workerCount * sizeof(WorkerSlot), alignof(WorkerContext));
    const size_t workersBytes = alignUp(workerCount * sizeof(WorkerContext), alignof(WorkerContext));
    const size_t totalBytes   = slotsBytes + workersBytes;
    slotPages_ = (totalBytes + ESL_PAGE_SIZE - 1) / ESL_PAGE_SIZE;

    void* mem = ::es::ESPageManager.requestPageChunk(slotPages_);
    if (!mem) {
        ::es::raiseble::panic(::es::ErrorCode::OutOfMemory,
            "WorkerPool::init: PageManager OOM", __FILE__, __LINE__);
    }

    uint8_t* p = static_cast<uint8_t*>(mem);
    slots_ = reinterpret_cast<WorkerSlot*>(p);
    p += slotsBytes;
    auto* workersMem = reinterpret_cast<WorkerContext*>(p);

    for (size_t i = 0; i < workerCount; ++i) {
        WorkerContext* w = new (&workersMem[i]) WorkerContext();
        w->setId(static_cast<uint32_t>(i));

        slots_[i].worker    = w;
        slots_[i].start.fn  = &workerEntryThunk;
        slots_[i].start.arg = w;
        slots_[i].handle    = osCreateThread(&slots_[i].start);
        if (!::ESLowcode::osThreadIsValid(slots_[i].handle)) {
            // Join/clean up the workers that did start, then report failure.
            count_ = i;
            shutdown();
            ::es::raiseble::panic(
                ::es::ErrorCode::RuntimeError,
                "WorkerPool::init: failed to create OS worker thread",
                __FILE__, __LINE__
            );
        }
    }

    count_  = workerCount;
    nextRR_ = 0;
}

void WorkerPool::shutdown() {
    if (count_ == 0) return;

    for (size_t i = 0; i < count_; ++i) {
        slots_[i].worker->requestShutdown();
        slots_[i].worker->wake();
    }
    for (size_t i = 0; i < count_; ++i) {
        ::ESLowcode::osJoinThread(slots_[i].handle);
        slots_[i].worker->~WorkerContext();
    }

    ::es::ESPageManager.releasePageChunk(slots_, slotPages_);
    slots_     = nullptr;
    slotPages_ = 0;
    count_     = 0;
    nextRR_    = 0;
}

WorkerContext* WorkerPool::get(uint32_t id) {
    if (id >= count_) return nullptr;
    return slots_[id].worker;
}

WorkerContext* WorkerPool::pickRoundRobin() {
    if (count_ == 0) return nullptr;
    uint32_t id = nextRR_++ % static_cast<uint32_t>(count_);
    return slots_[id].worker;
}

}