// SPDX-License-Identifier: MIT
// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>

#include "allocators/tlab.h"
#include "meta/meta_arena.h"
#include "meta/shape_map.h"
#include "meta/starid.h"

#include "backend/include/strings/str.h"

namespace es {

/**
 * @brief Per-thread execution context.
 *
 * Each Ely thread owns a ThreadContext that tracks:
 *  - A MetaArena for metadata (Shape) allocation.
 *  - A TLAB for fast object allocation without locks.
 *  - A root Shape representing the base type layout.
 *  - An ALAR (Arena-Local Atom Registry) for string interning.
 *  - A human-readable identity string for debugging.
 *
 * ThreadContext is created per-thread and accessed via getThread().
 */
class ThreadContext {
private:
    ::str identity;                        ///< Human-readable thread identity.
    sizeT maxStarIdCount;                  ///< Maximum StarIDs in this thread's ALAR.

    ::ESLowcode::MetaArena* metaArena;     ///< Per-thread metadata arena.
    ::es::TLAB* tlab;                      ///< Thread-local allocation buffer.
    ::ESLowcode::Shape* rootShape;         ///< Root shape for this thread's objects.
    ::ESLowcode::ALAR* alar;               ///< Arena-Local Atom Registry.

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
};

/**
 * @brief Get the ThreadContext for the current thread.
 * @return Pointer to the current thread's ThreadContext.
 * @note Returns nullptr if called outside of an Ely thread.
 */
ThreadContext* getThread();

}
