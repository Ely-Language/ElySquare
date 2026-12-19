// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#include "threads/messages/frozen.h"

#include <utility>

namespace es {

Frozen::~Frozen() {
    delete[] payload;
    payload = nullptr;
    payloadSize = 0;
}

Frozen::Frozen(Frozen&& other) noexcept
    : typeHash(other.typeHash),
      payloadSize(other.payloadSize),
      payload(other.payload) {
    other.payload = nullptr;
    other.payloadSize = 0;
    other.typeHash = 0;
}

Frozen& Frozen::operator=(Frozen&& other) noexcept {
    if (this != &other) {
        delete[] payload;
        typeHash = other.typeHash;
        payloadSize = other.payloadSize;
        payload = other.payload;
        other.payload = nullptr;
        other.payloadSize = 0;
        other.typeHash = 0;
    }
    return *this;
}

}