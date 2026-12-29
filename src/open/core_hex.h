// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Hex parsing, byte/text searching, and fixed-width hex dump formatting.
#pragma once
#include "core_base.h"

int fo_parse_offset(const char *s, size_t n, uint64_t *value);

// Parses hex string (ignoring ASCII whitespace) into out[0..cap-1]. Returns byte count or -1 on error.
int fo_unhex(const char *s, size_t n, uint8_t *out, size_t cap);

// Boyer-Moore-Horspool exact byte search. Returns offset or -1.
int64_t fo_find_bytes(const uint8_t *hay, size_t n, const uint8_t *needle, size_t m);

// Case-insensitive ASCII text search over arbitrary bytes. Returns offset or -1.
int64_t fo_find_text_ci(const uint8_t *hay, size_t n, const char *needle, size_t m);

// Formats a hex+ASCII dump starting at base_off (cols = 8 or 16).
int fo_hex_format(const uint8_t *data, size_t len, uint64_t base_off, int cols, fo_buf *out);
