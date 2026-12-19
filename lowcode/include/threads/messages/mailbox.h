// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <condition_variable>
#include "threads/messages/message.h"
#include "threads/special/spinlock.h"
#include "typing/typing.hpp"

namespace es {

class ThreadContext;

/**
 * @brief Per-thread message queue for asynchronous message passing.
 * 
 * Features:
 * - MPSC queue (many producers, single consumer)
 * - Blocking receive (waits until message arrives)
 * - Non-blocking tryReceive
 * - Timeout variant
 * - Thread-safe send from any thread
 * - Deep-copies Message payload (inline str in v1)
 * 
 * Usage:
 *   Mailbox* mb = thread->getMailBox();
 *   mb->send(Message::makeInt(42));
 *   Message m = mb->receive();  // blocks until message arrives
 */
class Mailbox {
private:
    /**
     * @brief Intrusive linked list node for mailbox queue.
     * Allocated via new (heap) in v1; migrate to arena in v2.
     */
    struct Node {
        Message msg;
        Node* next;
    };
    
    Node* head = nullptr;           ///< Head of the queue (pop from here).
    Node* tail = nullptr;           ///< Tail of the queue (push here).
    std::mutex mu;                  ///< Protects head/tail/count/closed.
    std::condition_variable cv;     ///< Wakes up blocked receivers.
    sizeT count = 0;                ///< Number of messages in queue.
    bool closed = false;            ///< If true, receive() returns Sentinel.
    ThreadContext* owner = nullptr; ///< Owning Ely thread (for wakeups).

public:
    Mailbox() = default;
    ~Mailbox();

    void setOwner(ThreadContext* t) { owner = t; }
    
    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;
    
    /**
     * @brief Enqueue a message (thread-safe, non-blocking).
     * 
     * Deep-copies the Message payload (inline str in v1).
     * Wakes up a blocked receiver if any.
     * 
     * @param m Message to send (copied).
     * 
     * @note Can be called from any thread.
     */
    void send(Message m);
    
    /**
     * @brief Non-blocking receive.
     * 
     * @param out Output parameter for the received message.
     * @return true if a message was received, false if queue is empty.
     */
    bool tryReceive(Message& out);
    
    /**
     * @brief Blocking receive.
     * 
     * Waits until a message arrives or the mailbox is closed.
     * If closed, returns Message::makeSentinel().
     * 
     * @return The received message, or Sentinel if closed.
     */
    Message receive();
    
    /**
     * @brief Blocking receive with timeout.
     * 
     * @param ns Timeout in nanoseconds.
     * @return The received message, or Sentinel if timeout/closed.
     */
    Message receiveTimeout(uint64_t ns);
    
    /**
     * @brief Close the mailbox.
     * 
     * Wakes up all blocked receivers. Subsequent send() calls are ignored.
     * Subsequent receive() calls return Sentinel.
     */
    void close();
    bool isClosed() const;
    
    /**
     * @brief Number of pending messages (approximate, racy).
     */
    sizeT pending() const;
};

} // namespace es