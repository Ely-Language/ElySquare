// SPDX-License-Identifier: MIT
#pragma once

#include <iostream>
#include <memory>
#include <source_location>

#include "errors/error_codes.h"
#include "errors/panic.h"
#include "threads/context.h"

/**
 * @brief Base structure for all runtime errors in the Ely runtime.
 * 
 * Designed to be zero-allocation. All error instances are inline constexpr global objects.
 * Errors are passed by pointer (const Error*) to avoid copying and heap allocation.
 */
typedef struct Error {
    const int id;          ///< Unique error code (categorized by hundreds).
    const char* message;   ///< Human-readable, null-terminated error description.
    
    constexpr Error(int ID, const char* msg) : id(ID), message(msg) {}
} Error;

/**
 * @brief Type alias for error pointers. 
 * Using a pointer ensures zero-copy semantics and allows comparison by address.
 */
using error = const Error*;

// ============================================================================
// 0 - Success
// ============================================================================

/** @brief Operation completed successfully. No error occurred. */
inline constexpr Error Success{0, "Success"};

// ============================================================================
// 1 - 9 - Fatal sys warnings & non-critical issues
// ============================================================================

/** @brief A generic warning that does not halt execution but indicates a potential issue. */
inline constexpr Error Warning{1, "Unnamed Warning"};

/** @brief Attempted to access or invoke a member marked as deprecated. */
inline constexpr Error DeprecatedMemberWarning{2, "Attempt to touch deprecated member"};

/** @brief Types do not match, but the runtime was able to recover or coerce them safely. */
inline constexpr Error TypeMismatchWarning{3, "Types mismatch"};

// ============================================================================
// 100 - 199 - Lookup Errors (Member/Entity not found)
// ============================================================================

/** @brief A requested property could not be found in the target object or class. */
inline constexpr Error PropertyNotFoundError{100, "Property not found"};

/** @brief A generic member (field, method, or property) was not found. */
inline constexpr Error MemberNotFoundError{101, "Member not found"};

/** @brief Attempted to invoke a method that does not exist on the target type. */
inline constexpr Error MethodNotFoundError{102, "Method not found"};

/** @brief Attempted to access a field that does not exist. */
inline constexpr Error FieldNotFoundError{103, "Field not found"};

/** @brief The backend constructor for a specific type signature was not found. */
inline constexpr Error ConstructorNotFoundError{104, "Backend constructor not found"};

/** @brief Attempted to connect to or emit a signal that is not defined. */
inline constexpr Error SignalNotFoundError{105, "Signal not found"};

/** @brief The target mailbox (Actor message queue) does not exist or is destroyed. */
inline constexpr Error MailboxNotFoundError{106, "Mailbox not found"};

/** @brief Attempted to interact with a Thread ID that is not registered or has terminated. */
inline constexpr Error ThreadNotFoundError{107, "Thread not found"};

/** @brief Array, list, or tuple index is out of valid bounds. */
inline constexpr Error IndexOutOfRangeError{108, "Index is out of range"};

/** @brief Attempted to load or access a module that is not registered or missing. */
inline constexpr Error ModuleNotFoundError{109, "Module not found"};

// ============================================================================
// 200 - 299 - Access Errors (Permission & Encapsulation)
// ============================================================================

/** @brief Generic access denied error. */
inline constexpr Error AccessDeniedError{200, "Access denied"};

/** @brief Attempted to access a private member from outside its defining scope. */
inline constexpr Error PrivateAccessDeniedError{201, "Access to the private member denied"};

/** @brief Attempted to access a protected member from an unauthorized subclass or scope. */
inline constexpr Error ProtectedAccessDeniedError{202, "Access to the protected member denied"};

/** @brief Attempted to read or write memory belonging to a different Ely Thread. */
inline constexpr Error ExtenalThreadMemoryAccessError{203, "Access to the memory of other Thread denied"};

/** @brief Attempted to write to a field or property marked as read-only. */
inline constexpr Error ReadOnlyAccessError{204, "Access to read-only member denied"};

/** @brief Attempted to read from a write-only property or stream. */
inline constexpr Error WriteOnlyAccessError{205, "Access to write-only member denied"};

/** @brief The current execution context lacks the required OS or runtime permissions. */
inline constexpr Error PermissionDeniedError{206, "Permission denied"};

/** @brief Attempted to mutate a compile-time constant or immutable field. */
inline constexpr Error ConstantFieldModificationError{207, "Constant field modification denied"};

// ============================================================================
// 300 - 399 - Invocation Errors (Call failures)
// ============================================================================

/** @brief Generic method or function invocation failure. */
inline constexpr Error InvocationError{300, "Invocation failed"};

/** @brief The target object of the invocation was invalid, null, or in a bad state. */
inline constexpr Error TargetError{301, "Error in invocation target"};

/** @brief Attempted to invoke a method bound to an external thread from the current thread. */
inline constexpr Error ExternalThreadInstanceInvocationError{302, "Error invocation of method from external thread"};

/** @brief Attempted to access Ely thread-local memory during a native (C/C++) function invocation. */
inline constexpr Error InterThreadMemoryAccessInvocationError{303, "Attempt to get access to Ely thread memory during the native invocation"};

// ============================================================================
// 400 - 499 - Type Errors
// ============================================================================

/** @brief Generic type system error. */
inline constexpr Error TypeError{400, "Type Error"};

/** @brief Attempted to cast an object to an incompatible type. */
inline constexpr Error InvalidTypeCastError{401, "Invalid type cast"};

/** @brief The runtime failed to resolve a generic or forward-declared type. */
inline constexpr Error TypeResolutionError{402, "Type resolution failed"};

/** @brief Error related to generic type parameters, bounds, or instantiation. */
inline constexpr Error GenericTypeError{403, "Generic type error"};

// ============================================================================
// 500 - 599 - Memory & Resource Errors
// ============================================================================

/** @brief Generic resource acquisition or management error. */
inline constexpr Error ResourceError{500, "Resource error"};

/** @brief The runtime failed to allocate memory from the OS or arena. */
inline constexpr Error OutOfMemoryError{501, "Out of memory"};

/** @brief Call stack exceeded its maximum allowed depth. */
inline constexpr Error StackOverflowError{502, "Stack overflow"};

/** @brief The metadata reflection arena cache has reached its capacity limit. */
inline constexpr Error MetaArenaCacheFullError{503, "Meta arena cache is full"};

/** @brief A system handle (file, socket, mutex) was not properly released. */
inline constexpr Error HandleLeakError{504, "Handle leak"};

/** @brief Detected memory that was allocated but never freed. */
inline constexpr Error MemoryLeakError{505, "Memory leak"}; // Fixed typo from MemoryLealError

/** @brief The process has exceeded the OS limit for open file descriptors. */
inline constexpr Error TooManyOpenFilesError{506, "Too many opened files"};

/** @brief Low-level memory allocation request failed. */
inline constexpr Error AllocationFailedError{507, "Allocation failed"};

/** @brief Attempted to spawn a thread when the global thread pool is at maximum capacity. */
inline constexpr Error ThreadPoolExceededError{508, "Thread pool exceeded"};

// ============================================================================
// 600 - 699 - Dynamic Typing Errors (Hybrid Type System)
// ============================================================================

/** @brief Generic error related to dynamic typing, `any`, or variant operations. */
inline constexpr Error DynamicTypingError{600, "Dynamic typing error"};

/** @brief Attempted an unsafe or nonsensical cast from an `any` type. */
inline constexpr Error TrashAnyCastError{601, "Cast of any is trash"};

/** @brief The internal representation of an `any` type is corrupted or invalid. */
inline constexpr Error InvalidAnyInterpretationError{602, "Any interpretation is invalid"};

/** @brief The type tag associated with an `any` value does not match any known type. */
inline constexpr Error InvalidAnyTypeError{603, "Invalid any tag"};

/** @brief Attempted to send an `any` type as a raw pointer across thread boundaries. */
inline constexpr Error AnyPtrThreadExchangeError{604, "Attempt to send any as ptr"};

// ============================================================================
// 700 - 799 - Serialization Errors
// ============================================================================

/** @brief Generic serialization failure. */
inline constexpr Error SerializationError{700, "Failed to serialize"};

/** @brief Generic deserialization failure (e.g., malformed input). */
inline constexpr Error DeserializationError{701, "Failed to deserialize"};

/** @brief Detected a circular reference during object graph traversal. */
inline constexpr Error CircularReferenceError{702, "Circular reference"};

/** @brief The nesting depth of the object graph exceeded the serializer's limit. */
inline constexpr Error SerializationDepthExceededError{703, "Serialization depth exceeded"};

/** @brief The data being processed violates the expected data contract or schema. */
inline constexpr Error DataContractViolationError{704, "Data contract violation"};

/** @brief Attempted to serialize a type that is explicitly marked as non-serializable. */
inline constexpr Error NotSerializableError{705, "Type or Class is unserializable"}; // Fixed typo

/** @brief The version of the serialized data does not match the runtime's expected version. */
inline constexpr Error VersionMismatchError{706, "Version mismatch"};

/** @brief The input data failed validation against the defined schema. */
inline constexpr Error SchemaValidationError{707, "Schema validation failed"};

// ============================================================================
// 800 - 899 - EMSTC (Ely Multi-Threaded System Core) Errors
// ============================================================================

/** @brief Generic threading or concurrency error. */
inline constexpr Error ThreadingError{800, "Threading error"};

/** @brief The thread was forcefully aborted or terminated unexpectedly. */
inline constexpr Error ThreadAbortError{801, "Thread abort"};

/** @brief Failed to acquire a mutex, spinlock, or other synchronization primitive. */
inline constexpr Error LockAcquisitionError{802, "Lock acquisition failed"};

/** @brief A lock acquisition attempt exceeded the specified timeout duration. */
inline constexpr Error LockTimeoutError{803, "Lock timeout"};

/** @brief Failed to initialize thread-local storage or thread context. */
inline constexpr Error ThreadInitializationError{804, "Thread initialization failed"};

/** @brief Attempted to perform an illegal inter-thread memory access operation. */
inline constexpr Error InterthreadAccessAttemptError{805, "Attempt to get interthread access"};

/** @brief A lock-free or atomic operation failed (e.g., CAS retry limit exceeded). */
inline constexpr Error AtomicOperationError{806, "Atomic operation failed"};

/** @brief Failed to send a message to a target mailbox (e.g., queue full or closed). */
inline constexpr Error MailboxSendingError{807, "Mailbox send operation failed"};

/** @brief Failed to copy or clone a mailbox message payload. */
inline constexpr Error MailboxCopyingError{808, "Mailbox copy operation failed"};

// ============================================================================
// 900 - 999 - Fatal Errors (Unrecoverable)
// ============================================================================

/** @brief Generic fatal error indicating the runtime cannot continue. */
inline constexpr Error FatalError{900, "Fatal error"};

/** @brief Core runtime structures or memory have been corrupted. */
inline constexpr Error RuntimeCorruptedError{901, "Runtime corrupted"};

/** @brief Reflection or type metadata structures are corrupted. */
inline constexpr Error MetadataCorruptedError{902, "Metadata corrupted"};

/** @brief The internal type system registry is in an inconsistent state. */
inline constexpr Error TypeSystemCorruptedError{903, "Type system corrupted"};

/** @brief The system has entered a state from which it cannot safely recover. */
inline constexpr Error UnrecoverableState{904, "Unrecoverable state"};

/** @brief A critical subsystem has failed catastrophically. */
inline constexpr Error CriticalFailureError{905, "CriticalFailure"};

/** @brief An internal invariant or assumption in the runtime was violated. */
inline constexpr Error InternalError{906, "Internal error"};

/** @brief A runtime assertion check has failed. */
inline constexpr Error AssertionError{907, "Assertion error"};

/** @brief The call stack memory has been corrupted (e.g., buffer overflow). */
inline constexpr Error StackCorruptedError{908, "Stack corrupted"};

/** @brief The heap memory management structures have been corrupted. */
inline constexpr Error HeapCorruptedError{909, "Heap corrupted"};

/** @brief Attempted to use a subsystem or object before it was properly initialized. */
inline constexpr Error UninitializedStateError{910, "Uninitialized state"};

/** @brief The system is in a state that is logically invalid for the requested operation. */
inline constexpr Error InvalidStateError{911, "Invalid state"};

/** @brief An error occurred that does not map to any known error code. */
inline constexpr Error UnknownError{912, "Unknown error"};

// ============================================================================
// 1000+ - Edge Cases
// ============================================================================

/** @brief A highly unexpected error. (Yes, it's as uncommon as it sounds). */
inline constexpr Error UnexpectedError{1000, "Unexpected error, wow, it's most uncommon error!"};


// ============================================================================
// Macros & Helper Functions
// ============================================================================

/**
 * @brief Sets the last error for the current thread and returns from the current function.
 * 
 * @param err The inline constexpr Error object to raise (e.g., PropertyNotFoundError).
 * @param value The value to return from the function (e.g., nullptr, 0, or default struct).
 * 
 * @note This macro ensures zero-allocation error handling and immediate function exit.
 */
#define doraise(err, value) \
    do { \
        ::es::getThread()->setLastError(&err); \
        return value; \
    } while(0)

/**
 * @brief Retrieves and clears the last error for the current thread.
 * 
 * @return error Pointer to the Error object. Returns &Success if no error occurred.
 * 
 * @note Calling this function resets the thread's error state to Success.
 *       It should be called immediately after a function that might fail.
 */
inline error except() {
    auto t = ::es::getThread();
    error e = t->getLastError();
    t->setLastError(&Success);
    return e;
}

/**
 * @brief Retrieves an error object by its numeric ID.
 * 
 * @param code The numeric error code (e.g., 100, 201, 900).
 * @return error Pointer to the corresponding inline constexpr Error object.
 *               Returns &UnknownError if the code is not recognized.
 * 
 * @note This function is optimized by the compiler into a jump table (O(1)),
 *       ensuring zero allocations and maximum performance.
 */
inline error getErrorById(int code) {
    switch (code) {
        // 0 - Success
        case 0: return &Success;
        
        // 1 - 9 - Warnings
        case 1: return &Warning;
        case 2: return &DeprecatedMemberWarning;
        case 3: return &TypeMismatchWarning;
        
        // 100 - 199 - Lookup errors
        case 100: return &PropertyNotFoundError;
        case 101: return &MemberNotFoundError;
        case 102: return &MethodNotFoundError;
        case 103: return &FieldNotFoundError;
        case 104: return &ConstructorNotFoundError;
        case 105: return &SignalNotFoundError;
        case 106: return &MailboxNotFoundError;
        case 107: return &ThreadNotFoundError;
        case 108: return &IndexOutOfRangeError;
        case 109: return &ModuleNotFoundError;
        
        // 200 - 299 - Access errors
        case 200: return &AccessDeniedError;
        case 201: return &PrivateAccessDeniedError;
        case 202: return &ProtectedAccessDeniedError;
        case 203: return &ExtenalThreadMemoryAccessError;
        case 204: return &ReadOnlyAccessError;
        case 205: return &WriteOnlyAccessError;
        case 206: return &PermissionDeniedError;
        case 207: return &ConstantFieldModificationError;
        
        // 300 - 399 - Invocation errors
        case 300: return &InvocationError;
        case 301: return &TargetError;
        case 302: return &ExternalThreadInstanceInvocationError;
        case 303: return &InterThreadMemoryAccessInvocationError;
        
        // 400 - 499 - Type errors
        case 400: return &TypeError;
        case 401: return &InvalidTypeCastError;
        case 402: return &TypeResolutionError;
        case 403: return &GenericTypeError;
        
        // 500 - 599 - Memory & resources errors
        case 500: return &ResourceError;
        case 501: return &OutOfMemoryError;
        case 502: return &StackOverflowError;
        case 503: return &MetaArenaCacheFullError;
        case 504: return &HandleLeakError;
        case 505: return &MemoryLeakError;
        case 506: return &TooManyOpenFilesError;
        case 507: return &AllocationFailedError;
        case 508: return &ThreadPoolExceededError;
        
        // 600 - 699 - Dynamic typing errors
        case 600: return &DynamicTypingError;
        case 601: return &TrashAnyCastError;
        case 602: return &InvalidAnyInterpretationError;
        case 603: return &InvalidAnyTypeError;
        case 604: return &AnyPtrThreadExchangeError;
        
        // 700 - 799 - Serialization errors
        case 700: return &SerializationError;
        case 701: return &DeserializationError;
        case 702: return &CircularReferenceError;
        case 703: return &SerializationDepthExceededError;
        case 704: return &DataContractViolationError;
        case 705: return &NotSerializableError;
        case 706: return &VersionMismatchError;
        case 707: return &SchemaValidationError;
        
        // 800 - 899 - EMSTC errors
        case 800: return &ThreadingError;
        case 801: return &ThreadAbortError;
        case 802: return &LockAcquisitionError;
        case 803: return &LockTimeoutError;
        case 804: return &ThreadInitializationError;
        case 805: return &InterthreadAccessAttemptError;
        case 806: return &AtomicOperationError;
        case 807: return &MailboxSendingError;
        case 808: return &MailboxCopyingError;
        
        // 900 - 999 - Fatal errors
        case 900: return &FatalError;
        case 901: return &RuntimeCorruptedError;
        case 902: return &MetadataCorruptedError;
        case 903: return &TypeSystemCorruptedError;
        case 904: return &UnrecoverableState;
        case 905: return &CriticalFailureError;
        case 906: return &InternalError;
        case 907: return &AssertionError;
        case 908: return &StackCorruptedError;
        case 909: return &HeapCorruptedError;
        case 910: return &UninitializedStateError;
        case 911: return &InvalidStateError;
        case 912: return &UnknownError;
        
        // 1000+
        case 1000: return &UnexpectedError;
        
        // Fallback for unmapped codes
        default: return &UnknownError;
    }
}