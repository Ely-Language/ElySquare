#include "threads/context.h"
#include "threads/special/stackpool.h"

namespace es {

void destroyThread(ThreadContext* t) {
    if (!t) return;

    // 1. Return the stack block to the pool.
    ::emstc::getStackPool().release(t->getStack());

    // 2. Destroy the context (dtor frees MetaArena / TLAB / ALAR).
    delete t;
}

}