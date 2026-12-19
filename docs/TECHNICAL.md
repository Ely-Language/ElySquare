<!-- SPDX-License-Identifier: MIT -->
<!-- SPDX-FileCopyrightText: 2026 Chebishh -->

# ElySquare Technical Notes

This document describes the runtime architecture, invariants and build
requirements of the ElySquare framework after the code-review pass. It is
written for maintainers and embedders.

## Layout

```
elysquare.hpp                 user-facing umbrella header
backend/include/              language-level types and containers
backend/source/               string implementation
lowcode/include/              runtime primitives (kept implementation-oriented)
lowcode/source/               runtime implementations
external/boost_context/       vendored context-switching backend
tests/                        excluded from this review by request
```

Include roots used by the project are:

```
-I. -Ibackend/include -Ilowcode/include -Iexternal/boost_context/include
```

## Build Requirements

* C++26 (`-std=gnu++26` used during the review; C++20 is the effective
  minimum because of `std::bit_width`, `std::bit_cast` and
  `std::countr_zero`).
* Vendored Boost.Context sources:
  * `external/boost_context/src/fcontext.cpp`
  * the matching assembly entry points from `src/asm/` for the target.
    The Windows x86-64 GAS files contain preprocessor directives and must
    be assembled as assembler-with-preprocessor (`-x assembler-with-cpp`).
* Windows/MinGW additionally needs the synchronization API library used by
  `WaitOnAddress`/`WakeByAddressSingle` (`-lsynchronization`).
* Linux uses `futex` syscalls and needs no extra libraries.

## Runtime Model

* `es::ThreadContext` is one logical Ely thread. It owns a `MetaArena`
  (shapes), an `ALAR` (string interning), a `TLAB` (object allocation), a
  mailbox, and a stack obtained from the process-wide `StackPool`.
* `emstc::WorkerContext` is a native worker thread from `WorkerPool`. It
  owns a `RunQueue` and switches into `ThreadContext` objects with
  Boost.Context.
* Threads are cooperative. `yieldCurrentThread()` marks the current thread
  `Ready` and switches back to its worker; the worker re-queues it.
  The worker itself parks on a futex when its run queue is empty.
* A finished thread is marked `Finished` by its entry trampoline. The
  worker unregisters it from `Directory`, closes its mailbox, releases its
  stack and marks it `Terminated`. `join()` waits for `Terminated`, then
  deletes the context. This keeps `join()` free of use-after-free races.
* `getThread()` returns the current Ely thread inside a worker. Outside a
  worker (tests, tooling, the main thread) it lazily creates a per-OS-thread
  fallback context so allocation, strings and GC remain usable.
* Messages are bounded inline-copy values (`Message`). `call()` installs a
  stack `ReplySlot`, sends the request and cooperatively yields until the
  receiver invokes `reply()` (or the target terminates).

## Allocation

* `ESPageManager` reserves large virtual cages and commits/frees contiguous
  page runs. It is protected by a recursive mutex and is intentionally an
  immortal process singleton.
* `Arena` is a bump-pointer chunked allocator. `Arena::alloc` is noexcept
  and returns `nullptr` on exhaustion rather than throwing.
* `MetaArena` adds a 128-bucket free list for metadata sized up to 2032
  bytes. Requests that need more than 16-byte alignment bypass the free
  list so returned blocks satisfy the requested alignment.
* `BuddyAllocator` implements a power-of-two buddy allocator. The usable
  region is rounded down to a power of two; the highest order is capped at
  `MAX_ORDER`. Free blocks store their order and free flag in a header, so
  double frees and out-of-range pointers are rejected.
* `TLAB` manages a list of buddy regions. Regions grow up to 4 MiB.
* `BlockAllocator` is a fixed-size pool. It validates free-pointer range
  and rejects double frees.
* `StackPool` allocates stack regions with a guard page at the beginning of
  each block. Region descriptors are fully initialized before use. It is
  also an immortal process singleton to avoid destruction-order problems
  with thread-local fallback contexts. Region release reads bookkeeping
  before returning pages to the OS, and duplicate stack releases are
  rejected.

## Strings and Atoms

`str` stores a single 32-bit interned atom. All create/assign operations
intern bytes in the owning thread's `ALAR`:

* FNV-1a hashes are cached alongside string lengths.
* The table grows by doubling when full (up to a safety cap), so long-lived
  threads are not limited to the initial 256 entries.
* `str` owns no buffer. `cStr()` is valid while the thread's ALAR lives.
* Equality is atom equality for `str`-to-`str`; C-string comparisons use
  explicit length and `memcmp`.
* Substring/search/replace/split operations use explicit lengths, so
  embedded NUL bytes are preserved.
* `Atom` values are thread-local. `Directory` copies identity bytes rather
  than passing atoms between threads; `spawn()` re-interns the identity
  content in the target thread's ALAR.

## Shapes and Dictionaries

`es::dict<T>` is a shape-based ordered map. Property additions create
`Shape` transitions in DAG form; property offsets are stored in
`PropertyDescriptor` entries. Re-adding an existing key updates the value
instead of appending a duplicate property. `Shape::transitionTable`
growth and recycling are bounds-checked. Epoch bits are cleared and replaced
without disturbing the low flag bits. `sweepOrphanedShapes` only removes
non-root shapes and unlinks children before their parents.

## `any` — Responsible Tagged Value

`any` remains an 8-byte tagged word (`static_assert(sizeof(any) == 8)`), but
it is no longer trivially copyable: when the payload is a GC pointer it owns
one reference count.

* Constructing/copying an `any` containing a GCPtr calls `gcRetain()`;
  destroying, resetting or overwriting it calls `gcRelease()`.
* `any(const Ptr<T>&)` / `any(Ptr<T>&&)` share ownership with the pointer.
  `any::asPtr<T>()` and `any::tryAsPtr<T>()` return an owning `Ptr<T>` (which
  adds another reference); `asGCPtr<T>()` is the non-owning raw view.
* The GC marks every ledger object whose `refCount > 0` as a root, so an
  object kept alive only by `any` is not collected. `Ptr<T>` also registers
  a RootSet entry for compatibility.
* Type inspection: `tag()`, `isNull()`, `isUndefined()`, `isBool()`,
  `isInt()`, `isFloat()`, `isNumber()`, `isAtom()`, `isStr()`, `isError()`,
  `isGCPtr()`, `isForeign()`, `isPointer()`, `isImmediate()`.
* Checked getters panic on type mismatch: `asBool()`, `asInt()`, `asUInt()`,
  `asDouble()`, `asAtom()`, `asStr()`, `asError()`, `asGCPtrRaw()`,
  `asForeignRaw()`, `asPtr<T>()`.
* Non-throwing getters return `std::optional`: `tryAsBool()`, `tryAsInt()`,
  `tryAsUInt()`, `tryAsDouble()`, `tryAsAtom()`, `tryAsPtr<T>()`; string
  extraction uses `tryAsStr(str&)`.
* Conversion helpers: `toInt64()`, `toUInt64()`, `toDouble()`, `toFloat()`,
  `truthy()`, `toBool()`, `toString()`, `typeString()`, `typeName()`,
  `repr()`.
* Comparison/hash: strict `equals()` / `operator==`, `sameBits()`,
  `numericEquals()` and `hash()`.
* Stream I/O: `operator<<` prints the value (`null`, `undefined`, `true`,
  numbers, raw string bytes, error text, pointer forms); `operator>>` parses
  `null`/`undefined`/booleans/integers/floats and falls back to a string
  token. `str` has matching `operator<<`/`operator>>` in `str.cpp`.

`any` still does not copy an object across threads: its atom/string payload
is bound to the owning thread's ALAR, and a GCPtr is bound to the owning
thread's GC/TLAB. Use the message/deep-copy layer for cross-thread data.

## Garbage Collection

Objects allocated by `allocObject()` carry:

```
GCHeader | (padding) | const TypeInfo* | user data
```

`GCHeader` holds an atomic reference count, weak-reference count, mark bit,
ledger links, generation link and an optional finalizer. `TypeInfo`
describes `GCObject`/`Array`/`Dict` fields precisely; `Primitive` fields are
copied but never traced. `Custom` objects are opaque and only receive their
finalizer callback.

* `Ledger` and `RootSet` take snapshots under their spin lock and invoke
  callbacks after unlocking, so callbacks may mutate the runtime.
* Young and old generations use a dedicated `genNext` link, not the ledger
  link.
* Marking is iterative over the field graph. Sweeping keeps objects that
  still have weak references and runs finalizers for dead objects.
* `gcWriteBarrierObj()` marks a newly stored child when the destination is
  already marked. `write_barrier.h` exposes an assignment helper that both
  stores the field and applies the barrier.
* `es::Ptr<T>` increments the object reference count and registers a root.
  When the last reference is released and no weak references exist, it runs
  the finalizer/destructor, removes the object from the ledger/generations
  and returns the block to the thread's TLAB. `Ptr<T>` installs a finalizer
  for non-trivial `T` if the object does not already have one.
* `es::any` GCPtr payloads use the same `gcRetain()/gcRelease()` pair; the GC
  treats `refCount > 0` objects as roots. This is what makes an `any` the
  responsible owner of a GC pointer.
* `es::make<T>(info, args...)` constructs a GC object and installs a
  finalizer for non-trivial destructors. `TypeInfoOf<T>` can be specialized;
  the default treats `T` as an opaque (non-traced) type.

The default `getGC()` resolves to the current `ThreadContext`'s GC object,
with a thread-local fallback for contexts outside the worker pool.

## Serialization and Deep Copy

* `es::deepCopy()` first validates the graph with `freeze()` and only then
  allocates copies. Cycle detection uses a real non-null visited marker.
* `FrozenBuilder` writes a tagged binary format:
  `0 = null`, `1 = object`, `2 = back-reference`. A back-reference stores
  the byte offset of the already encoded object. The builder grows its
  buffer dynamically (no fixed stack buffer), auto-registers encountered
  `TypeInfo` objects, rejects `Custom` types and limits nesting depth.
* `FrozenReader` performs bounds checks on every read, validates field
  ranges against the `TypeInfo`, resolves back-references through the same
  offset map and limits nesting depth to 256 to bound stack usage.
* `VisitedMap` is an automatically growing open-addressing map. It no
  longer silently loses entries when a graph exceeds the initial capacity.

## Error Handling

There are two complementary layers:

* `es::ErrorCode` + `triggerPanic`/`raiseWarning` for low-level fatal and
  diagnostic paths (`panic.h`).
* `Error` descriptors and the per-thread last-error slot in `errors.h`.
  `doraise(code, value)` sets the current thread's error through
  `es::setLastError()` and returns `value`; `except()` retrieves and clears
  it. `setLastError()` works outside a worker through the fallback context.

## Concurrency and Platform Notes

* `SpinLock` is a FIFO ticket lock. It is not reentrant; callbacks are
  invoked outside GC container locks specifically to avoid recursion.
* `atomics.h` wraps GCC/Clang builtins and MSVC interlocked intrinsics.
* `os_thread.h` wraps CreateThread/pthread_create and validates handles.
* Windows headers define a global `byte` typedef that conflicts with Ely's
  signed `byte` type. Platform headers rename it while including Windows
  headers; `typing.hpp` detects the case where Windows headers were included
  by user code first.
* `futex.h` provides Windows `WaitOnAddress` or Linux futex waits.

## Compile-Time Notes

The frontend/runtime headers are split so that a translation unit only
pays for what it actually uses:

* `elysquare.hpp` is language-level only (strings/containers). It does not
  pull in the allocator, GC, thread or platform headers.
* `elysquare.hpp` is the full umbrella header: it includes the backend,
  allocators, metadata, GC, threads, messages and serialization APIs. It is
  the convenient one-include entry point.
* For a compile-time-sensitive frontend translation unit, include only the
  specific headers it needs (`strings/str.h`, `any/any.h`,
  `collections/array/array.h`, ...). The per-header split below keeps those
  smaller than the full umbrella.
* Operating-system headers (`windows.h`, `pthread.h`, `sys/mman.h`,
  `execinfo.h`) are confined to platform headers/implementation files.
  `panic.h` contains declarations and platform macros only.
* `page_mgr.h`, `arena.h`, `buddy.h`, `tlab.h` and `stackpool.h` no longer
  include `platform/os_mem.h`; only their `.cpp` files do. A translation
  unit that includes the allocator/thread headers therefore does not parse
  `windows.h`.
* `threads/context.h` keeps the runtime types that its public accessors
  return for source compatibility, but those types no longer drag in
  platform headers.
* `gc/ptr.h` and `gc/make.h` do not include `threads/context.h`; they use
  the small `freeCurrentTLAB()` hook instead.
* `strings/str.h` forward-declares `arr<T>` through `array_fwd.h` and does
  not include the array template implementation. `starid.h` only
  forward-declares `MetaArena`.
* `meta_arena.h` no longer includes `allocators/arena.h`; `shape_map.h`
  includes only the lightweight arena interface it needs.
* GC-ledger/root-set iteration and visited maps use `std::vector` snapshots
  and automatic rehashing, keeping template instantiation limited to the
  two headers that use them.

Practical tips for fast frontend builds:

* The full umbrella is convenient but heavier (it also includes the OS,
  Boost.Context and threading headers). If compile time is critical, use the
  targeted headers instead or put the umbrella in a precompiled header.
* Put `#include "elysquare.hpp"` in a precompiled header if the frontend
  includes the same API in many translation units.
* Include only `strings/str.h`, `collections/array/array.h` or
  `collections/dictionary/dictionary.h` where those types are needed
  instead of the runtime headers.
* Keep template-heavy containers out of public interfaces where a plain
  `void*`/`sizeT` boundary is possible.
* Compile the runtime `.cpp` files once as a small static library; frontend
  translation units should not recompile them.
* Avoid `-fno-rtti` unless every `TypeInfoOf<T>` user is specialized: the
  default `TypeInfoOf<T>` uses `typeid` only when instantiated.

## Licensing

* ElySquare first-party code is licensed under the MIT License; see
  [`LICENSE`](../LICENSE).
* Vendored Boost.Context is licensed under the Boost Software License 1.0;
  see [`external/boost_context/LICENSE_1_0.txt`](../external/boost_context/LICENSE_1_0.txt)
  and [`NOTICE`](../NOTICE).
* First-party source/header files carry SPDX license and copyright
  identifiers (`MIT`, `2026 Chebishh`). Vendored Boost.Context files retain
  their original notices, with SPDX `BSL-1.0` added where the upstream file
  had no standalone header.
* When redistributing ElySquare, keep `LICENSE`, `NOTICE` and the vendored
  `external/boost_context/LICENSE_1_0.txt` together with the sources/binaries.

## Known Limits / Intentional Choices

* Atoms and `str` objects are thread-local. Passing a `str` across threads
  without copying its bytes is a contract violation.
* `Message::Object` carries a deep-copied pointer allocated in the sender's
  TLAB; cross-thread object hand-off is not a fully managed boundary yet.
* `GC` statistics and the per-thread GC remain single-owner; cross-thread
  mutation of a GC object is outside the supported model.
* The default `TypeInfoOf<T>` is intentionally non-tracing. Types with GC
  pointer fields must provide a precise `TypeInfo`.
* `Frozen` payload format is internal and has no compatibility/version tag.
