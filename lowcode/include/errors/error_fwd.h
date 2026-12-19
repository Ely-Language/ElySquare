// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

/// Forward declaration of the runtime error descriptor.
struct Error;

/// Error pointer alias used throughout the public API.
using error = const Error*;