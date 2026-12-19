// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once



//                 ████
//                ██████
//               ████████
//                ██████
//              ██████████
// ██████████     ██████    ████      ████
// ██████████     ██████    ████      ████
// ██████         ██████     ████    ████
// ██████         ██████      ████  ████
// █████████      ██████       ████████
// █████████      ██████        ██████      ████
// ██████         ██████        ██████     ██████
// ██████         ██████       ██████      ██████
// ██████████     ██████      ██████        ████
// ██████████     ██████     ██████
//                           ██████
//                          ██████
//                         ██████
// ElySquare framework umbrella header.
// MIT License.
#ifdef ES_DEBUG
    #define ESL_DEBUG
#endif

// If you cannot launch your project because of memory, try adjusting
// this macro (kept for compatibility; unused by the current allocator).
#define ESLM_BASE_MEMORY_CHUNK (16ULL * 1024ULL * 1024ULL * 1024ULL)

// ---------------------------------------------------------------------------
// Platform / diagnostics
// ---------------------------------------------------------------------------
#include "lowcode/lowcode.hpp"
#include "errors/error_fwd.h"
#include "errors/error_codes.h"
#include "errors/panic.h"
#include "errors/errors.h"
#include "platform/atomics.h"
#include "platform/futex.h"
#include "platform/os_mem.h"
#include "platform/os_thread.h"

// ---------------------------------------------------------------------------
// Core types and containers
// ---------------------------------------------------------------------------
#include "typing/typing.hpp"
#include "meta/exbox_core.h"
#include "any/any.h"
#include "strings/str.h"
#include "collections/array/array_fwd.h"
#include "collections/array/array.h"
#include "collections/dictionary/dictionary.h"
#include "collections/iterated.h"
#include "collections/iterated_dyn.h"

// ---------------------------------------------------------------------------
// Allocators
// ---------------------------------------------------------------------------
#include "allocators/page_mgr.h"
#include "allocators/arena.h"
#include "allocators/block.h"
#include "allocators/buddy.h"
#include "allocators/tlab.h"

// ---------------------------------------------------------------------------
// Metadata
// ---------------------------------------------------------------------------
#include "meta/type_info.h"
#include "meta/type_info_registry.h"
#include "meta/starid.h"
#include "meta/meta_arena.h"
#include "meta/shape_map.h"
#include "meta/inline_cache_gc.h"
#include "meta/offset_map.h"

// ---------------------------------------------------------------------------
// Garbage collector and smart pointers
// ---------------------------------------------------------------------------
#include "gc/object_header.h"
#include "gc/ops.h"
#include "gc/ptr.h"
#include "gc/gc.h"
#include "gc/ledger.h"
#include "gc/root_set.h"
#include "gc/visited_map.h"
#include "gc/write_barrier.h"
#include "gc/foreign_object.h"
#include "gc/make.h"

// ---------------------------------------------------------------------------
// Threads, scheduling, messages and serialization
// ---------------------------------------------------------------------------
#include "threads/special/spinlock.h"
#include "threads/special/stack_handle.h"
#include "threads/special/context_switch.h"
#include "threads/special/stackpool.h"
#include "threads/messages/message.h"
#include "threads/messages/mailbox.h"
#include "threads/messages/deepcopy.h"
#include "threads/messages/frozen.h"
#include "threads/messages/serialization_guard.h"
#include "threads/special/frozen_builder.h"
#include "threads/special/frozen_reader.h"
#include "threads/workers/runqueue.h"
#include "threads/workers/worker_context.h"
#include "threads/workers/worker_pool.h"
#include "threads/directory.h"
#include "threads/context.h"
#include "threads/api.h"