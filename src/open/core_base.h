// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Shared freestanding helpers and bounded buffers for iDroidFileOpen pure-C cores.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

typedef uint8_t fo_u8;
typedef uint32_t fo_u32;
typedef uint64_t fo_u64;

#define FO_MB (1024UL * 1024UL)

#ifndef FO_HOST_LIBC
int memcmp(const void *, const void *, size_t);
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
void *malloc(size_t);
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
void free(void *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
char *strchr(const char *, int);
char *strrchr(const char *, int);
char *strstr(const char *, const char *);
char *strpbrk(const char *, const char *);
size_t strlen(const char *);
double strtod(const char *, char **);
int snprintf(char *, size_t, const char *, ...);
int vsnprintf(char *, size_t, const char *, va_list);
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

static inline uint64_t fo_be(const uint8_t *p, int w) {
  uint64_t x = 0;
  while (w-- > 0) x = (x << 8) | *p++;
  return x;
}
static inline uint64_t fo_le(const uint8_t *p, int w) {
  uint64_t x = 0;
  while (w > 0) x = (x << 8) | p[--w];
  return x;
}
static inline uint16_t fo_be16(const uint8_t *p) { return (uint16_t)fo_be(p, 2); }
static inline uint32_t fo_be32(const uint8_t *p) { return (uint32_t)fo_be(p, 4); }
static inline uint64_t fo_be64(const uint8_t *p) { return fo_be(p, 8); }
static inline uint16_t fo_le16(const uint8_t *p) { return (uint16_t)fo_le(p, 2); }
static inline uint32_t fo_le32(const uint8_t *p) { return (uint32_t)fo_le(p, 4); }
static inline uint64_t fo_le64(const uint8_t *p) { return fo_le(p, 8); }

static inline int fo_add_ov(size_t a, size_t b, size_t *out) {
  if (a > (size_t)-1 - b) return 1;
  *out = a + b;
  return 0;
}
static inline int fo_mul_ov(size_t a, size_t b, size_t *out) {
  if (a && b > (size_t)-1 / a) return 1;
  *out = a * b;
  return 0;
}

static inline unsigned char fo_lower(unsigned char c) {
  return (c >= 'A' && c <= 'Z') ? (unsigned char)(c + 32) : c;
}
static inline int fo_ieq(const char *a, const char *b) {
  if (!a || !b) return 0;
  for (; *a && *b; ++a, ++b)
    if (fo_lower((unsigned char)*a) != fo_lower((unsigned char)*b)) return 0;
  return !*a && !*b;
}
static inline int fo_istarts(const char *s, const char *pfx) {
  if (!s || !pfx) return 0;
  for (; *pfx; ++s, ++pfx)
    if (fo_lower((unsigned char)*s) != fo_lower((unsigned char)*pfx)) return 0;
  return 1;
}

typedef struct {
  char *data;
  size_t len, cap, limit;
  int oom, truncated;
} fo_buf;

static inline void fo_buf_init(fo_buf *b, size_t limit) {
  b->data = 0; b->len = 0; b->cap = 0;
  b->limit = limit ? limit : 4 * FO_MB;
  b->oom = 0; b->truncated = 0;
}
static inline void fo_buf_free(fo_buf *b) {
  free(b->data);
  b->data = 0; b->len = 0; b->cap = 0;
}
static inline int fo_buf_grow(fo_buf *b, size_t extra) {
  if (b->oom || b->truncated) return 0;
  size_t need;
  if (fo_add_ov(b->len, extra, &need) || fo_add_ov(need, 1, &need)) { b->truncated = 1; return 0; }
  if (need > b->limit + 1) { b->truncated = 1; return 0; }
  if (need <= b->cap) return 1;
  size_t nc = b->cap ? b->cap : 256;
  while (nc < need) {
    if (nc > (b->limit + 1) / 2) { nc = b->limit + 1; break; }
    nc *= 2;
  }
  char *p = (char *)realloc(b->data, nc);
  if (!p) { b->oom = 1; return 0; }
  b->data = p; b->cap = nc;
  return 1;
}
static inline int fo_buf_put(fo_buf *b, const void *src, size_t n) {
  if (!n) { if (!b->data && fo_buf_grow(b, 0)) b->data[0] = 0; return !b->oom && !b->truncated; }
  if (!fo_buf_grow(b, n)) return 0;
  memcpy(b->data + b->len, src, n);
  b->len += n;
  b->data[b->len] = 0;
  return 1;
}
static inline int fo_buf_putc(fo_buf *b, char c) { return fo_buf_put(b, &c, 1); }
static inline int fo_buf_puts(fo_buf *b, const char *s) { return s ? fo_buf_put(b, s, strlen(s)) : 1; }
static inline int fo_buf_printf(fo_buf *b, const char *fmt, ...) {
  if (b->oom || b->truncated) return 0;
  char stack[512];
  va_list ap, ap2;
  va_start(ap, fmt);
  va_copy(ap2, ap);
  int n = vsnprintf(stack, sizeof stack, fmt, ap);
  va_end(ap);
  if (n < 0) { va_end(ap2); return 0; }
  if ((size_t)n < sizeof stack) { va_end(ap2); return fo_buf_put(b, stack, (size_t)n); }
  if (!fo_buf_grow(b, (size_t)n)) { va_end(ap2); return 0; }
  vsnprintf(b->data + b->len, (size_t)n + 1, fmt, ap2);
  va_end(ap2);
  b->len += (size_t)n;
  return 1;
}
