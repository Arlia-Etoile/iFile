// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "core_text.h"

static int is_gb18030_valid(const uint8_t *p, size_t n, int partial) {
  size_t i = 0, ctrl = 0;
  while (i < n) {
    uint8_t c = p[i];
    if (c == 0) return 0;
    if (c < 0x80) {
      if (c < 0x20 && c != '\t' && c != '\n' && c != '\r' && c != '\f' && c != '\v' && c != 0x1b)
        ctrl++;
      i++;
      continue;
    }
    if (c >= 0x81 && c <= 0xfe) {
      if (i + 1 >= n) { if (partial) break; return 0; }
      uint8_t b2 = p[i + 1];
      if ((b2 >= 0x40 && b2 <= 0x7e) || (b2 >= 0x80 && b2 <= 0xfe)) {
        i += 2;
        continue;
      }
      if (b2 >= 0x30 && b2 <= 0x39) {
        if (i + 3 >= n) {
          if (partial && (i + 2 >= n || (p[i + 2] >= 0x81 && p[i + 2] <= 0xfe))) break;
          return 0;
        }
        uint8_t b3 = p[i + 2], b4 = p[i + 3];
        if (b3 >= 0x81 && b3 <= 0xfe && b4 >= 0x30 && b4 <= 0x39) {
          i += 4;
          continue;
        }
      }
      return 0;
    }
    return 0;
  }
  return n == 0 || ctrl * 20 <= n;
}

int fo_text_encoding(const uint8_t *p, size_t n, int partial, int *bom_len) {
  if (bom_len) *bom_len = 0;
  if (!p || !n) return FO_ENC_UTF8;
  if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) {
    if (bom_len) *bom_len = 3;
    return FO_ENC_UTF8;
  }
  if (n >= 2 && ((p[0] == 0xff && p[1] == 0xfe) || (p[0] == 0xfe && p[1] == 0xff))) {
    if (bom_len) *bom_len = 2;
    return p[0] == 0xff ? FO_ENC_UTF16LE : FO_ENC_UTF16BE;
  }
  size_t odd_nul = 0, even_nul = 0, ctrl = 0;
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = p[i];
    if (!c) { if (i & 1) odd_nul++; else even_nul++; }
    else if (c < 0x20 && c != '\t' && c != '\n' && c != '\r' && c != '\f' && c != '\v' && c != 0x1b)
      ctrl++;
  }
  if (n >= 2 && (partial || (n & 1) == 0) && odd_nul > n / 5 && !even_nul) return FO_ENC_UTF16LE;
  if (n >= 2 && (partial || (n & 1) == 0) && even_nul > n / 5 && !odd_nul) return FO_ENC_UTF16BE;
  if (odd_nul + even_nul > 0) return FO_ENC_BIN;

  int utf8_ok = 1;
  for (size_t i = 0; i < n;) {
    unsigned c = p[i++];
    if (c < 0x80) continue;
    if (c < 0xc2 || c > 0xf4) { utf8_ok = 0; break; }
    int k = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
    if (n - i < (size_t)k) {
      if (!partial) { utf8_ok = 0; break; }
      k = (int)(n - i);
      if (!k) break;
    }
    if ((c == 0xe0 && p[i] < 0xa0) || (c == 0xed && p[i] >= 0xa0) ||
        (c == 0xf0 && p[i] < 0x90) || (c == 0xf4 && p[i] >= 0x90)) {
      utf8_ok = 0; break;
    }
    while (k--) {
      if ((p[i++] & 0xc0) != 0x80) { utf8_ok = 0; break; }
    }
    if (!utf8_ok) break;
  }
  if (utf8_ok) return (ctrl * 20 <= n) ? FO_ENC_UTF8 : FO_ENC_BIN;
  return is_gb18030_valid(p, n, partial) ? FO_ENC_GB18030 : FO_ENC_BIN;
}

int fo_text_chunk(const uint8_t *p, size_t n, int64_t off, int enc, int more, size_t *lead) {
  size_t odd = (size_t)(off & 1), near = n < 4096 ? n : 4096;
  *lead = 0;
  if (!enc && n > odd) {
    int e = fo_text_encoding(p + odd, n - odd, more, 0);
    if (e == FO_ENC_UTF16LE || e == FO_ENC_UTF16BE) enc = e;
  }
  if (enc == FO_ENC_UTF16LE || enc == FO_ENC_UTF16BE) {
    size_t hi = enc == FO_ENC_UTF16LE;
    for (size_t i = odd; i + 3 < near; i += 2)
      if (p[i + !hi] == '\n' && !p[i + hi]) { *lead = i + 2; return enc; }
    if (odd + 1 < n && (p[odd + hi] & 0xfc) == 0xdc) odd += 2; // second half of a surrogate pair
    *lead = odd < n ? odd : n;
    return enc;
  }
  size_t s = 0;
  while (s + 1 < near && p[s] != '\n') s++;
  if (s + 1 < near) {
    *lead = ++s;
    return enc ? enc : fo_text_encoding(p + s, n - s, more, 0);
  }
  if (enc != FO_ENC_GB18030) {
    for (s = 0; s < 3 && s < n && (p[s] & 0xc0) == 0x80;) s++;
    if (enc || fo_text_encoding(p + s, n - s, more, 0) == FO_ENC_UTF8) { *lead = s; return FO_ENC_UTF8; }
  }
  for (s = 0; s < 4 && s < n; ++s)
    if (is_gb18030_valid(p + s, n - s, more)) { *lead = s; return FO_ENC_GB18030; }
  return enc;
}

int fo_parse_int(const char *s, int64_t *v, uint64_t *u) {
  int neg = *s == '-';
  uint64_t x = 0;
  if (*s == '-' || *s == '+') s++;
  if (!*s) return 0;
  for (; *s; ++s) {
    if (*s < '0' || *s > '9') return 0;
    uint64_t d = (uint64_t)(*s - '0');
    if (x > (UINT64_MAX - d) / 10) return 0;
    x = x * 10 + d;
  }
  if (neg ? x > (uint64_t)INT64_MAX + 1 : x > INT64_MAX) {
    if (neg) return 0;
    *u = x;
    return 2;
  }
  *v = neg ? (int64_t)(0 - x) : (int64_t)x;
  return 1;
}

int fo_parse_real(const char *s, double *v) {
  if (!*s) return 0;
  for (const char *p = s; *p; ++p)
    if ((*p < '0' || *p > '9') && *p != '.' && *p != '-' && *p != '+' && *p != 'e' && *p != 'E') return 0;
  char *end = 0;
  *v = strtod(s, &end);
  return end != s && !*end && *v - *v == 0; // not infinite
}

int fo_field_same(const char *typed, const char *filled) {
  if (!strcmp(typed, filled)) return 1;
  for (int mode = 0; mode < 3; ++mode) { // breaks dropped, each one a space, CRLF as one space
    const char *t = typed, *f = filled;
    for (; *f; ++f) {
      char c = *f;
      if (c == '\n' || c == '\r') {
        if (!mode || (mode == 2 && c == '\r' && f[1] == '\n')) continue;
        c = ' ';
      }
      if (*t != c) break;
      t++;
    }
    if (!*f && !*t) return 1;
  }
  return 0;
}

int fo_text_newline(const char *s, size_t n) {
  size_t crlf = 0, lf = 0, cr = 0;
  for (size_t i = 0; i < n; ++i) {
    if (s[i] == '\r') {
      if (i + 1 < n && s[i + 1] == '\n') { crlf++; i++; }
      else cr++;
    } else if (s[i] == '\n') lf++;
  }
  if (crlf >= lf && crlf >= cr && crlf > 0) return FO_NL_CRLF;
  if (cr > lf && cr > crlf) return FO_NL_CR;
  return FO_NL_LF;
}

int fo_text_apply_newline(const char *s, size_t n, int style, fo_buf *out) {
  if (!s || !out) return 0;
  for (size_t i = 0; i < n; ++i) {
    if (s[i] == '\r' || s[i] == '\n') {
      if (s[i] == '\r' && i + 1 < n && s[i + 1] == '\n') i++;
      if (style == FO_NL_CRLF) { if (!fo_buf_put(out, "\r\n", 2)) return 0; }
      else if (style == FO_NL_CR) { if (!fo_buf_putc(out, '\r')) return 0; }
      else { if (!fo_buf_putc(out, '\n')) return 0; }
    } else {
      if (!fo_buf_putc(out, s[i])) return 0;
    }
  }
  if (!out->data) fo_buf_put(out, "", 0);
  return !out->oom && !out->truncated;
}

static size_t fo_break_count(const char *s, size_t n) {
  size_t count = 0;
  for (size_t i = 0; i < n; ++i) {
    if (s[i] == '\r' || s[i] == '\n') ++count;
    if (s[i] == '\r' && i + 1 < n && s[i+1] == '\n') ++i;
  }
  return count;
}

// When line counts agree, retain each original terminator even if UIKit normalized it.
int fo_text_preserve_breaks(const char *s, size_t n, const char *old, size_t m, int style, fo_buf *out) {
  if (!s || !old || !out) return 0;
  int paired = fo_break_count(s,n) == fo_break_count(old,m);
  size_t cursor = 0, start = 0;
  for (size_t i = 0; i < n; ++i) {
    if (s[i] != '\n' && s[i] != '\r') continue;
    if (!fo_buf_put(out, s + start, i - start)) return 0;
    int crlf = s[i] == '\r' && i+1<n && s[i+1] == '\n';
    if (paired) {
      while (cursor < m && old[cursor] != '\r' && old[cursor] != '\n') ++cursor;
      if (cursor >= m) return 0;
      size_t width = old[cursor] == '\r' && cursor+1<m && old[cursor+1] == '\n' ? 2 : 1;
      if (!fo_buf_put(out, old+cursor, width)) return 0;
      cursor += width;
    } else if (s[i] == '\r') {
      if (!fo_buf_put(out,s+i,crlf ? 2 : 1)) return 0;
    } else if (!fo_text_apply_newline("\n",1,style,out)) return 0;
    if (crlf) ++i;
    start = i+1;
  }
  return fo_buf_put(out, s+start, n-start);
}

size_t fo_line_offset(const char *s, size_t n, size_t line_1based) {
  if (line_1based <= 1) return 0;
  size_t cur = 1;
  for (size_t i = 0; i < n; ++i) {
    if (s[i] == '\r' || s[i] == '\n') {
      if (s[i] == '\r' && i + 1 < n && s[i + 1] == '\n') i++;
      if (++cur == line_1based) return i + 1;
    }
  }
  return (size_t)-1;
}

int64_t fo_tail_offset(int64_t file_size, int64_t window) {
  if (file_size <= 0 || window <= 0 || file_size <= window) return 0;
  return file_size - window;
}

// --- Pure-C bounded JSON pretty-printer ---
typedef struct {
  const char *s;
  size_t n, i;
  fo_buf *out;
  int depth;
  size_t items;
} json_p;

static void j_ws(json_p *j) {
  while (j->i < j->n && (j->s[j->i] == ' ' || j->s[j->i] == '\t' || j->s[j->i] == '\r' || j->s[j->i] == '\n'))
    j->i++;
}
static int j_indent(json_p *j) {
  if (!fo_buf_putc(j->out, '\n')) return 0;
  for (int k = 0; k < j->depth; ++k)
    if (!fo_buf_put(j->out, "  ", 2)) return 0;
  return 1;
}
static int j_hex4(const char *p) {
  for (int k = 0; k < 4; ++k) {
    unsigned char c = (unsigned char)p[k];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 0;
  }
  return 1;
}
static int j_str(json_p *j) {
  if (j->i >= j->n || j->s[j->i] != '"') return 0;
  size_t start = j->i++;
  while (j->i < j->n) {
    unsigned char c = (unsigned char)j->s[j->i++];
    if (c < 0x20) return 0;
    if (c == '"') return fo_buf_put(j->out, j->s + start, j->i - start);
    if (c == '\\') {
      if (j->i >= j->n) return 0;
      char e = j->s[j->i++];
      if (e == 'u') {
        if (j->n - j->i < 4 || !j_hex4(j->s + j->i)) return 0;
        j->i += 4;
      } else if (e != '"' && e != '\\' && e != '/' && e != 'b' && e != 'f' && e != 'n' && e != 'r' && e != 't')
        return 0;
    }
  }
  return 0;
}
static int j_val(json_p *j);
static int j_obj(json_p *j) {
  if (++j->depth > 64) return 0;
  j->i++; // '{'
  j_ws(j);
  if (j->i < j->n && j->s[j->i] == '}') { j->i++; j->depth--; return fo_buf_put(j->out, "{}", 2); }
  if (!fo_buf_putc(j->out, '{')) return 0;
  for (;;) {
    if (++j->items > 100000) return 0;
    j_ws(j);
    if (!j_indent(j) || !j_str(j)) return 0;
    j_ws(j);
    if (j->i >= j->n || j->s[j->i] != ':') return 0;
    j->i++;
    if (!fo_buf_put(j->out, ": ", 2)) return 0;
    if (!j_val(j)) return 0;
    j_ws(j);
    if (j->i >= j->n) return 0;
    if (j->s[j->i] == ',') { j->i++; if (!fo_buf_putc(j->out, ',')) return 0; continue; }
    if (j->s[j->i] == '}') { j->i++; break; }
    return 0;
  }
  j->depth--;
  return j_indent(j) && fo_buf_putc(j->out, '}');
}
static int j_arr(json_p *j) {
  if (++j->depth > 64) return 0;
  j->i++; // '['
  j_ws(j);
  if (j->i < j->n && j->s[j->i] == ']') { j->i++; j->depth--; return fo_buf_put(j->out, "[]", 2); }
  if (!fo_buf_putc(j->out, '[')) return 0;
  for (;;) {
    if (++j->items > 100000) return 0;
    if (!j_indent(j) || !j_val(j)) return 0;
    j_ws(j);
    if (j->i >= j->n) return 0;
    if (j->s[j->i] == ',') { j->i++; if (!fo_buf_putc(j->out, ',')) return 0; continue; }
    if (j->s[j->i] == ']') { j->i++; break; }
    return 0;
  }
  j->depth--;
  return j_indent(j) && fo_buf_putc(j->out, ']');
}
static int j_num(json_p *j) {
  size_t start = j->i;
  if (j->i < j->n && j->s[j->i] == '-') j->i++;
  if (j->i >= j->n) return 0;
  if (j->s[j->i] == '0') j->i++;
  else if (j->s[j->i] >= '1' && j->s[j->i] <= '9') { while (j->i < j->n && j->s[j->i] >= '0' && j->s[j->i] <= '9') j->i++; }
  else return 0;
  if (j->i < j->n && j->s[j->i] == '.') {
    j->i++;
    if (j->i >= j->n || j->s[j->i] < '0' || j->s[j->i] > '9') return 0;
    while (j->i < j->n && j->s[j->i] >= '0' && j->s[j->i] <= '9') j->i++;
  }
  if (j->i < j->n && (j->s[j->i] == 'e' || j->s[j->i] == 'E')) {
    j->i++;
    if (j->i < j->n && (j->s[j->i] == '+' || j->s[j->i] == '-')) j->i++;
    if (j->i >= j->n || j->s[j->i] < '0' || j->s[j->i] > '9') return 0;
    while (j->i < j->n && j->s[j->i] >= '0' && j->s[j->i] <= '9') j->i++;
  }
  return fo_buf_put(j->out, j->s + start, j->i - start);
}
static int j_val(json_p *j) {
  j_ws(j);
  if (j->i >= j->n) return 0;
  char c = j->s[j->i];
  if (c == '{') return j_obj(j);
  if (c == '[') return j_arr(j);
  if (c == '"') return j_str(j);
  if (c == '-' || (c >= '0' && c <= '9')) return j_num(j);
  if (j->n - j->i >= 4 && !memcmp(j->s + j->i, "true", 4)) { j->i += 4; return fo_buf_put(j->out, "true", 4); }
  if (j->n - j->i >= 5 && !memcmp(j->s + j->i, "false", 5)) { j->i += 5; return fo_buf_put(j->out, "false", 5); }
  if (j->n - j->i >= 4 && !memcmp(j->s + j->i, "null", 4)) { j->i += 4; return fo_buf_put(j->out, "null", 4); }
  return 0;
}

int fo_json_pretty(const char *in, size_t n, fo_buf *out) {
  if (!in || !out) return 0;
  size_t off = (n >= 3 && (uint8_t)in[0] == 0xef && (uint8_t)in[1] == 0xbb && (uint8_t)in[2] == 0xbf) ? 3 : 0;
  json_p j = { in + off, n - off, 0, out, 0, 0 };
  if (!j_val(&j)) return 0;
  j_ws(&j);
  return j.i == j.n && !out->oom && !out->truncated;
}

// --- Pure-C bounded XML pretty-printer ---
static int x_indent(fo_buf *out, int depth) {
  if (out->len && !fo_buf_putc(out, '\n')) return 0;
  for (int k = 0; k < depth; ++k)
    if (!fo_buf_put(out, "  ", 2)) return 0;
  return 1;
}
int fo_xml_pretty(const char *in, size_t n, fo_buf *out) {
  if (!in || !out || !n) return 0;
  size_t i = (n >= 3 && (uint8_t)in[0] == 0xef && (uint8_t)in[1] == 0xbb && (uint8_t)in[2] == 0xbf) ? 3 : 0;
  int depth = 0;
  size_t tags = 0;
  while (i < n) {
    if (in[i] == 0) return 0;
    if (in[i] == '<') {
      if (++tags > 50000) return 0;
      if (n - i >= 4 && !memcmp(in + i, "<!--", 4)) {
        size_t s = i; i += 4;
        while (i + 2 < n && memcmp(in + i, "-->", 3)) i++;
        if (i + 2 >= n) return 0;
        i += 3;
        if (!x_indent(out, depth) || !fo_buf_put(out, in + s, i - s)) return 0;
        continue;
      }
      if (n - i >= 9 && !memcmp(in + i, "<![CDATA[", 9)) {
        size_t s = i; i += 9;
        while (i + 2 < n && memcmp(in + i, "]]>", 3)) i++;
        if (i + 2 >= n) return 0;
        i += 3;
        if (!fo_buf_put(out, in + s, i - s)) return 0;
        continue;
      }
      size_t s = i++;
      if (i >= n) return 0;
      int is_close = (in[i] == '/'), is_pi = (in[i] == '?'), is_bang = (in[i] == '!');
      if (is_bang) {
        if (n - s < 9 || memcmp(in + s, "<!DOCTYPE", 9)) return 0;
        while (i < n && in[i] != '>') { if (in[i] == '[') return 0; i++; }
        if (i >= n) return 0;
        i++;
        if (!x_indent(out, depth) || !fo_buf_put(out, in + s, i - s)) return 0;
        continue;
      }
      char quote = 0;
      while (i < n) {
        char c = in[i++];
        if (!c) return 0;
        if (quote) { if (c == quote) quote = 0; }
        else if (c == '"' || c == '\'') quote = c;
        else if (c == '>') break;
      }
      if (quote || in[i - 1] != '>') return 0;
      int self_close = (!is_close && !is_pi && i >= s + 2 && in[i - 2] == '/');
      if (is_close) {
        if (--depth < 0) return 0;
      }
      if (!x_indent(out, depth) || !fo_buf_put(out, in + s, i - s)) return 0;
      if (!is_close && !is_pi && !self_close) {
        if (++depth > 64) return 0;
      }
    } else {
      size_t s = i;
      while (i < n && in[i] != '<') { if (!in[i]) return 0; i++; }
      size_t a = s, b = i;
      while (a < b && (in[a] == ' ' || in[a] == '\t' || in[a] == '\r' || in[a] == '\n')) a++;
      while (b > a && (in[b - 1] == ' ' || in[b - 1] == '\t' || in[b - 1] == '\r' || in[b - 1] == '\n')) b--;
      if (b > a) {
        if (!x_indent(out, depth) || !fo_buf_put(out, in + a, b - a)) return 0;
      }
    }
  }
  return depth == 0 && tags > 0 && !out->oom && !out->truncated;
}
