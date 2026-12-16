// SPDX-License-Identifier: MIT
#pragma once

/**
 * @brief GC forward declarations — opaque types for the garbage collector.
 *
 * Provides forward declarations to avoid circular dependencies
 * between GC engine and runtime components.
 */

namespace ESLowcode {
    class GCEngine;
    class GCObject;
    class RootScanner;
}
