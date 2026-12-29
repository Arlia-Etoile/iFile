// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Pure-C read-only Mach-O (thin & fat) parser: archs, dylibs, UUID, build version, codesig, entitlements, strings.
#pragma once
#include "core_base.h"

// Parses Mach-O headers, load commands, code signature & embedded entitlements into readable text.
// Returns 1 if valid Mach-O (thin or fat), 0 otherwise.
int fo_macho_summary(const uint8_t *buf, size_t len, fo_buf *out, fo_buf *entitlements_out);

// Extracts bounded printable ASCII strings (min_len >= 4, capped at max_strings).
int fo_macho_strings(const uint8_t *buf, size_t len, size_t min_len, size_t max_strings, fo_buf *out);
