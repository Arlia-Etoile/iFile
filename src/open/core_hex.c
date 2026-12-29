// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "core_hex.h"

int fo_parse_offset(const char *s, size_t n, uint64_t *value) {
  if (!s || !value || !n) return 0;
  unsigned base = n >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X') ? 16 : 10;
  size_t i = base == 16 ? 2 : 0;
  if (i == n) return 0;
  uint64_t v = 0;
  for (; i < n; ++i) {
    unsigned c = fo_lower((unsigned char)s[i]);
    unsigned d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
    if (d >= base || v > (UINT64_MAX - d) / base) return 0;
    v = v * base + d;
  }
  *value = v;
  return 1;
}

int fo_unhex(const char *s, size_t n, uint8_t *out, size_t cap) {
  if (!s || (!out && cap)) return -1;
  size_t j = 0;
  int hi = -1;
  for (size_t i = 0; i < n; ++i) {
    unsigned char c = (unsigned char)s[i];
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ':' || c == '-') continue;
    int v;
    if (c >= '0' && c <= '9') v = c - '0';
    else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
    else return -1;
    if (hi < 0) hi = v;
    else {
      if (j >= cap) return -1;
      out[j++] = (uint8_t)((hi << 4) | v);
      hi = -1;
    }
  }
  return hi < 0 ? (int)j : -1;
}

int64_t fo_find_bytes(const uint8_t *hay, size_t n, const uint8_t *needle, size_t m) {
  if (!hay || !needle || !m || m > n) return -1;
  size_t skip[256];
  for (int i = 0; i < 256; ++i) skip[i] = m;
  for (size_t i = 0; i < m - 1; ++i) skip[needle[i]] = m - 1 - i;
  for (size_t i = 0; i <= n - m;) {
    if (!memcmp(hay + i, needle, m)) return (int64_t)i;
    i += skip[hay[i + m - 1]];
  }
  return -1;
}

int64_t fo_find_text_ci(const uint8_t *hay, size_t n, const char *needle, size_t m) {
  if (!hay || !needle || !m || m > n) return -1;
  size_t skip[256];
  for (int i = 0; i < 256; ++i) skip[i] = m;
  for (size_t i = 0; i < m - 1; ++i) skip[fo_lower((unsigned char)needle[i])] = m - 1 - i;
  for (size_t i = 0; i <= n - m;) {
    size_t k = m;
    while (k-- > 0) {
      if (fo_lower(hay[i + k]) != fo_lower((unsigned char)needle[k])) break;
      if (k == 0) return (int64_t)i;
    }
    i += skip[fo_lower(hay[i + m - 1])];
  }
  return -1;
}

int fo_hex_format(const uint8_t *data, size_t len, uint64_t base_off, int cols, fo_buf *out) {
  static const char hx[] = "0123456789abcdef";
  if (!out || (!data && len)) return 0;
  if (cols != 8 && cols != 16) cols = 8;
  for (size_t i = 0; i < len; i += (size_t)cols) {
    char line[128];
    int p = snprintf(line, sizeof line, "%08llx: ", (unsigned long long)(base_off + i));
    if (p < 0) return 0;
    for (int j = 0; j < cols; ++j) {
      if (i + (size_t)j < len) {
        uint8_t b = data[i + (size_t)j];
        line[p++] = hx[b >> 4];
        line[p++] = hx[b & 15];
        line[p++] = ' ';
      } else {
        line[p++] = ' '; line[p++] = ' '; line[p++] = ' ';
      }
      if (cols == 16 && j == 7) line[p++] = ' ';
    }
    line[p++] = '|';
    for (int j = 0; j < cols && i + (size_t)j < len; ++j) {
      uint8_t b = data[i + (size_t)j];
      line[p++] = (b >= 0x20 && b < 0x7f) ? (char)b : '.';
    }
    line[p++] = '|';
    line[p++] = '\n';
    if (!fo_buf_put(out, line, (size_t)p)) return 0;
  }
  if (!len) fo_buf_put(out, "", 0);
  return !out->oom && !out->truncated;
}
