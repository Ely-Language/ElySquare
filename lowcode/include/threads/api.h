// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include "meta/type_info.h"
#include "gc/foreign_object.h"
#include "threads/context.h"
#include "threads/messages/message.h"
#include "strings/str.h"

namespace es {

// ============================================================================
// Machine initialization
// ============================================================================
void initMachine();

// ============================================================================
// Thread lifecycle
// ============================================================================

/**
 * @brief Spawn a new Ely thread.
 * 
 * @param identity Human-readable thread identity (for Directory lookup).
 * @param entry Entry point function.
 * @param userData Optional user data passed to entry (via thread-local).
 * @return Pointer to the new ThreadContext.
 * 
 * The thread is registered in Directory and placed in a worker's runqueue.
 */
ThreadContext* spawn(str identity, ThreadFn entry, void* userData = nullptr);

/**
 * @brief Wait for a thread to finish.
 * 
 * @param target Thread to join.
 * 
 * Blocks until target->getState() == Finished.
 */
void join(ThreadContext* target);

// ============================================================================
// Message passing
// ============================================================================

/**
 * @brief Send a message to a thread (async).
 * 
 * @param target Target thread.
 * @param msg Message to send.
 * 
 * If target is Parked, it will be woken up.
 */
void send(ThreadContext* target, Message msg);

/**
 * @brief Call a thread and wait for reply (sync).
 * 
 * @param target Target thread.
 * @param msg Message to send.
 * @return Reply message.
 * 
 * Creates a ReplySlot on the caller's stack, sends message with replyTo,
 * then parks until reply arrives.
 */
Message call(ThreadContext* target, Message msg);

/**
 * @brief Send the response for a received call() message.
 *
 * @param request  The message received from the caller.
 * @param response Response value delivered to the caller.
 */
void reply(Message& request, Message response);

/**
 * @brief Receive a message from the current thread's mailbox (blocking).
 * 
 * @return Received message, or Sentinel if mailbox is closed.
 */
Message receive();

/**
 * @brief Receive with timeout.
 * 
 * @param ns Timeout in nanoseconds.
 * @return Received message, or Sentinel on timeout.
 */
Message receiveTimeout(uint64_t ns);

} // namespace es