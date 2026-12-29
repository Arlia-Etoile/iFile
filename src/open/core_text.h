// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Text encoding detection, newline style preservation, line lookup, JSON/XML pretty-printing.
#pragma once
#include "core_base.h"

enum {
  FO_ENC_BIN = 0,
  FO_ENC_UTF8 = 1,
  FO_ENC_UTF16LE = 2,
  FO_ENC_UTF16BE = 3,
  FO_ENC_GB18030 = 4
};

enum {
  FO_NL_LF = 0,
  FO_NL_CRLF = 1,
  FO_NL_CR = 2
};

// Detects encoding (FO_ENC_*) and sets *bom_len (0, 2, or 3). With partial set, a character cut off at the end is accepted.
int fo_text_encoding(const uint8_t *p, size_t n, int partial, int *bom_len);

// For n bytes read at off, where a character may be cut: sets *lead to the first usable byte (after a line break if one is near).
// Returns enc, or the detected encoding when enc is 0. more: the file goes on after these bytes.
int fo_text_chunk(const uint8_t *p, size_t n, int64_t off, int enc, int more, size_t *lead);

// Decimal numbers, whole string only. fo_parse_int returns 1 with *v set, 2 if only *u can hold it, else 0.
int fo_parse_int(const char *s, int64_t *v, uint64_t *u);
int fo_parse_real(const char *s, double *v);

// 1 if text from a one-line field is what the field was filled with. Such a field may drop line breaks or show them as spaces.
int fo_field_same(const char *typed, const char *filled);

// Detects dominant newline style in UTF-8 text.
int fo_text_newline(const char *s, size_t n);

// Rewrites newlines in UTF-8 text to match target style (FO_NL_*).
int fo_text_apply_newline(const char *s, size_t n, int style, fo_buf *out);

// Finds byte offset of 1-based line number (handles CRLF, LF, CR). Returns (size_t)-1 if past EOF.
size_t fo_line_offset(const char *s, size_t n, size_t line_1based);

// Pure-C bounded JSON pretty-printer (returns 1 on valid JSON, 0 on syntax error / overflow).
int fo_json_pretty(const char *in, size_t n, fo_buf *out);

// Pure-C bounded XML pretty-printer (returns 1 on success, 0 on invalid XML / overflow).
int fo_xml_pretty(const char *in, size_t n, fo_buf *out);

// Safe tail start offset for large logs.
int64_t fo_tail_offset(int64_t file_size, int64_t window);

int fo_text_preserve_breaks(const char *, size_t, const char *, size_t, int, fo_buf *);
