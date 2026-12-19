// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh
#pragma once

/**
 * @brief Offset map — mapping from property offsets to type information.
 *
 * Used by the GC and shape system to track which offsets in an object
 * contain GC-managed pointers.
 *
 * TODO: Implement offset-to-type mapping for GC scanning.
 */