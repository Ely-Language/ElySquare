// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/messages/mailbox.h"
#include "threads/context.h"
#include "threads/workers/worker_context.h"
#include <chrono>

namespace es {

Mailbox::~Mailbox() {
    std::lock_guard<std::mutex> lock(mu);
    Node* current = head;
    while (current) {
        Node* next = current->next;
        delete current;
        current = next;
    }
    head = tail = nullptr;
    count = 0;
}

void Mailbox::send(Message m) {
    Node* node = new Node{m, nullptr};
    
    {
        std::lock_guard<std::mutex> lock(mu);
        if (closed) {
            delete node;
            return;
        }
        
        if (tail) {
            tail->next = node;
        } else {
            head = node;
        }
        tail = node;
        count++;
    }
    
    // Wake up blocked receiver
    cv.notify_one();
}

bool Mailbox::tryReceive(Message& out) {
    std::lock_guard<std::mutex> lock(mu);
    if (!head) return false;
    
    Node* node = head;
    head = node->next;
    if (!head) tail = nullptr;
    count--;
    
    out = node->msg;
    delete node;
    return true;
}

Message Mailbox::receive() {
    for (;;) {
        Message m;
        if (tryReceive(m)) return m;
        if (isClosed()) return Message::makeSentinel();
        ::es::yieldCurrentThread();
    }
}

Message Mailbox::receiveTimeout(uint64_t ns) {
    const auto deadline = std::chrono::steady_clock::now() +
        std::chrono::nanoseconds(ns);
    for (;;) {
        Message m;
        if (tryReceive(m)) return m;
        if (isClosed()) return Message::makeSentinel();
        if (std::chrono::steady_clock::now() >= deadline) {
            return Message::makeSentinel();
        }
        ::es::yieldCurrentThread();
    }
}

bool Mailbox::isClosed() const {
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(mu));
    return closed;
}

void Mailbox::close() {
    {
        std::lock_guard<std::mutex> lock(mu);
        closed = true;
    }
    cv.notify_all();
}

sizeT Mailbox::pending() const {
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(mu));
    return count;
}

} // namespace es