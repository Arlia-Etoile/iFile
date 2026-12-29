// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "core_plist.h"

#define PL_MAX_OBJS 32000
#define PL_MAX_VISITS 64000
#define PL_MAX_DEPTH 48
#define PL_MAX_BYTES (4 * FO_MB)

typedef struct {
  const uint8_t *p;
  size_t end, count, visits, bytes;
  int off, ref;
  uint8_t *on_stack; // cycle-detection bitset (1 byte per object, up to PL_MAX_OBJS)
} pl_graph;

static int pl_visit(pl_graph *g, size_t idx, int depth) {
  if (depth > PL_MAX_DEPTH || idx >= g->count || ++g->visits > PL_MAX_VISITS) return 0;
  if (g->on_stack[idx]) return 0; // direct or indirect cycle!
  g->on_stack[idx] = 1;

  size_t pos = (size_t)fo_be(g->p + g->end + idx * (size_t)g->off, g->off);
  if (pos < 8 || pos >= g->end) { g->on_stack[idx] = 0; return 0; }
  int tag = g->p[pos++], type = tag >> 4;
  size_t n = (size_t)(tag & 15);
  int ok = 0;

  if (type == 0) {
    // 0x00 null, 0x08 false, 0x09 true, 0x0f fill
    ok = (tag == 0x00 || tag == 0x08 || tag == 0x09 || tag == 0x0f);
  } else if (type == 1 || type == 2 || type == 3) {
    // int (1), real (2), date (3)
    ok = (n <= 4) && ((size_t)1 << n) <= g->end - pos;
  } else if (type == 8) {
    // UID: n+1 bytes
    ok = (n + 1 <= g->end - pos);
  } else {
    if (n == 15) {
      if (pos >= g->end || (g->p[pos] >> 4) != 1 || (g->p[pos] & 15) > 3) { g->on_stack[idx] = 0; return 0; }
      int w = 1 << (g->p[pos++] & 3);
      if ((size_t)w > g->end - pos) { g->on_stack[idx] = 0; return 0; }
      uint64_t big = fo_be(g->p + pos, w);
      pos += (size_t)w;
      if (big > g->end - pos) { g->on_stack[idx] = 0; return 0; }
      n = (size_t)big;
    }
    if (type == 4 || type == 5 || type == 6) {
      size_t mult = (type == 6) ? 2 : 1;
      size_t bytes = 0;
      if (!fo_mul_ov(n, mult, &bytes) && bytes <= g->end - pos) {
        size_t total = 0;
        if (!fo_add_ov(g->bytes, bytes, &total) && total <= PL_MAX_BYTES) {
          g->bytes = total;
          ok = 1;
        }
      }
    } else if (type == 10 || type == 12 || type == 13) {
      // Array (10), Set (12), Dict (13)
      size_t refs = n;
      if (type == 13 && fo_mul_ov(n, 2, &refs)) { g->on_stack[idx] = 0; return 0; }
      if (refs <= (g->end - pos) / (size_t)g->ref) {
        ok = 1;
        for (size_t j = 0; j < refs; ++j) {
          uint64_t child = fo_be(g->p + pos + j * (size_t)g->ref, g->ref);
          if (child >= g->count || !pl_visit(g, (size_t)child, depth + 1)) { ok = 0; break; }
        }
      }
    }
  }
  g->on_stack[idx] = 0;
  return ok;
}

static int check_bplist(const uint8_t *p, size_t n) {
  if (n < 41 || memcmp(p, "bplist00", 8)) return 0;
  const uint8_t *t = p + n - 32;
  int off = t[6], ref = t[7];
  uint64_t count = fo_be64(t + 8), top = fo_be64(t + 16), end = fo_be64(t + 24);
  if (off < 1 || off > 8 || ref < 1 || ref > 8) return 0;
  if (!count || count > PL_MAX_OBJS || top >= count) return 0;
  if (end < 9 || end > n - 32) return 0;
  size_t tbl_bytes = 0;
  if (fo_mul_ov((size_t)count, (size_t)off, &tbl_bytes) || tbl_bytes != (n - 32) - (size_t)end) return 0;

  uint8_t *stack = (uint8_t *)calloc((size_t)count, 1);
  if (!stack) return 0;
  pl_graph g = { p, (size_t)end, (size_t)count, 0, 0, off, ref, stack };
  int ok = pl_visit(&g, (size_t)top, 0);
  free(stack);
  return ok;
}

static int check_xml_plist(const uint8_t *p, size_t n, size_t a) {
  int depth = 0, items = 0, saw_plist = 0;
  for (size_t i = a; i < n; ++i) {
    uint8_t c = p[i];
    if (!c) return 0;
    if (c != '<') continue;
    if (i + 1 >= n) return 0;
    if (n - i >= 4 && !memcmp(p + i, "<!--", 4)) {
      i += 4;
      while (i + 2 < n && memcmp(p + i, "-->", 3)) { if (!p[i]) return 0; i++; }
      if (i + 2 >= n) return 0;
      i += 2;
      continue;
    }
    if (n - i >= 9 && !memcmp(p + i, "<![CDATA[", 9)) {
      i += 9;
      while (i + 2 < n && memcmp(p + i, "]]>", 3)) { if (!p[i]) return 0; i++; }
      if (i + 2 >= n) return 0;
      i += 2;
      continue;
    }
    if (p[i + 1] == '!') {
      if (n - i < 9 || memcmp(p + i, "<!DOCTYPE", 9)) return 0;
      while (i < n && p[i] != '>') { if (p[i] == '[' || !p[i]) return 0; i++; }
      if (i >= n) return 0;
      continue;
    }
    if (n - i >= 6 && !memcmp(p + i, "<plist", 6)) saw_plist = 1;
    int close = (p[i + 1] == '/'), pi = (p[i + 1] == '?');
    char q = 0;
    i++;
    while (i < n) {
      uint8_t ch = p[i];
      if (!ch) return 0;
      if (q) { if (ch == (uint8_t)q) q = 0; }
      else if (ch == '"' || ch == '\'') q = (char)ch;
      else if (ch == '<') return 0;
      else if (ch == '>') break;
      i++;
    }
    if (i >= n || q) return 0;
    int self_close = (!close && !pi && p[i - 1] == '/');
    if (!pi) depth += close ? -1 : (self_close ? 0 : 1);
    if (++items > 32000 || depth < 0 || depth > PL_MAX_DEPTH) return 0;
  }
  return depth == 0 && saw_plist;
}

static int check_openstep(const uint8_t *p, size_t n, size_t a) {
  int depth = 0, quote = 0, items = 0, hex = 0;
  for (size_t i = a; i < n; ++i) {
    uint8_t c = p[i];
    if (!c) return 0;
    if (quote) {
      if (c == '\\') { if (++i >= n) return 0; }
      else if (c == '"') quote = 0;
      continue;
    }
    if (hex) {
      if (c == '>') { hex = 0; continue; }
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
      if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 0;
      continue;
    }
    if (c == '"') { quote = 1; items++; continue; }
    if (c == '<') { hex = 1; items++; continue; }
    if (c == '/' && i + 1 < n && p[i + 1] == '/') {
      while (i < n && p[i] != '\n' && p[i] != '\r') i++;
      continue;
    }
    if (c == '/' && i + 1 < n && p[i + 1] == '*') {
      i += 2;
      while (i + 1 < n && (p[i] != '*' || p[i + 1] != '/')) i++;
      if (i + 1 >= n) return 0;
      i++;
      continue;
    }
    if (c == '{' || c == '(') { depth++; items++; }
    else if (c == '}' || c == ')') { depth--; }
    else if (c == '=' || c == ';' || c == ',') { items++; }
    if (depth < 0 || depth > PL_MAX_DEPTH || items > 32000) return 0;
  }
  return depth == 0 && !quote && !hex;
}

int fo_provision_extract(const uint8_t *p, size_t n, size_t *out_off, size_t *out_len) {
  if (!p || n < 32 || n > 4 * FO_MB || p[0] != 0x30) return 0;
  const char *s1 = "<?xml", *s2 = "</plist>";
  size_t l1 = 5, l2 = 8;
  size_t start = (size_t)-1, end = (size_t)-1;
  for (size_t i = 0; i + l1 <= n; ++i) {
    if (!memcmp(p + i, s1, l1)) { start = i; break; }
  }
  if (start == (size_t)-1) return 0;
  for (size_t i = start; i + l2 <= n; ++i) {
    if (!memcmp(p + i, s2, l2)) { end = i + l2; break; }
  }
  if (end == (size_t)-1 || end - start > 2 * FO_MB) return 0;
  if (!check_xml_plist(p + start, end - start, 0)) return 0;
  if (out_off) *out_off = start;
  if (out_len) *out_len = end - start;
  return 1;
}

int fo_plist_bounded(const uint8_t *p, size_t n) {
  if (!p || !n || n > 4 * FO_MB) return FO_PL_INVALID;
  if (n >= 6 && !memcmp(p, "bplist", 6))
    return check_bplist(p, n) ? FO_PL_BPLIST : FO_PL_INVALID;
  if (p[0] == 0x30 && fo_provision_extract(p, n, 0, 0))
    return FO_PL_PROVISION;
  if (n > 2 * FO_MB) return FO_PL_INVALID;
  size_t a = (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) ? 3 : 0;
  while (a < n && p[a] <= 32) a++;
  if (a >= n) return FO_PL_INVALID;
  if (p[a] == '<') return check_xml_plist(p, n, a) ? FO_PL_XML : FO_PL_INVALID;
  return check_openstep(p, n, a) ? FO_PL_OPENSTEP : FO_PL_INVALID;
}
