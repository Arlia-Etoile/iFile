// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// A bounded, offline Markdown reader. No HTML execution or resource fetching.
#include "core_md.h"

void fo_md_free(fo_md_doc *d) {
  fo_buf_free(&d->text);
  free(d->spans);
  memset(d, 0, sizeof *d);
}
static int md_put(fo_md_doc *d, const char *s, size_t n, unsigned style) {
  if (!n) return 1;
  if (d->count && d->spans[d->count-1].style == style) d->spans[d->count-1].len += n;
  else {
    if (d->count >= 16000) return 0;
    if (d->count == d->capacity) {
      size_t cap = d->capacity ? 2 * d->capacity : 128;
      void *p = realloc(d->spans, cap * sizeof *d->spans);
      if (!p) return 0;
      d->spans = p; d->capacity = cap;
    }
    d->spans[d->count++] = (fo_md_span){d->text.len, n, style};
  }
  return fo_buf_put(&d->text, s, n);
}
#define MD_PUT(s,n,k) do { if (!md_put(d,s,n,k)) return 0; } while (0)
#define MD_LIT(s,k) MD_PUT(s,sizeof(s)-1,k)
static int md_inline(fo_md_doc *d, const char *s, size_t n, unsigned style) {
  size_t start = 0;
  for (size_t i = 0; i < n;) {
    char c = s[i];
    if (c == '\\' && i + 1 < n && strchr("*_[]~\x60\\", s[i+1])) {
      MD_PUT(s+start, i-start, style); MD_PUT(s+i+1, 1, style);
      start = i += 2; continue;
    }
    if (c == '[' || (c == '!' && i+1 < n && s[i+1] == '[')) {
      size_t a = i + (c == '!' ? 2 : 1), b = a;
      while (b < n && b-a < 512 && s[b] != ']') b++;
      if (b+1 < n && s[b] == ']' && s[b+1] == '(') {
        size_t e = b+2;
        while (e < n && e-b < 2048 && s[e] != ')') e++;
        if (e < n && s[e] == ')') {
          MD_PUT(s+start, i-start, style);
          if (c == '!') MD_LIT("▧ ", MD_MUTED);
          MD_PUT(s+a, b-a, MD_LINK);
          if (c == '[') { MD_LIT(" (", MD_MUTED); MD_PUT(s+b+2,e-b-2,MD_MUTED); MD_LIT(")",MD_MUTED); }
          start = i = e+1; continue;
        }
      }
    }
    if (c != '*' && c != '_' && c != 96 && c != '~') { i++; continue; }
    size_t width = i+1 < n && s[i+1] == c && c != 96 ? 2 : 1;
    if ((c == '~' && width == 1) || (c == '_' && i && s[i-1] != ' ' && width == 1)) { i++; continue; }
    size_t j = i + width;
    while (j+width <= n && j-i < 4096 && memcmp(s+j,s+i,width)) j++;
    if (j+width > n || j-i >= 4096 || j == i+width) { i += width; continue; }
    MD_PUT(s+start, i-start, style);
    MD_PUT(s+i+width,j-i-width,c==96 ? MD_INLINE : c=='~' ? MD_STRIKE : width==2 ? MD_BOLD : MD_ITALIC);
    start = i = j+width;
  }
  MD_PUT(s+start,n-start,style);
  return 1;
}
int fo_md_parse(const char *text, size_t n, fo_md_doc *d) {
  memset(d, 0, sizeof *d);
  fo_buf_init(&d->text, 4 * FO_MB);
  if (!text || n > 4 * FO_MB) return 0;
  char fence = 0;
  for (size_t pos = 0; pos < n;) {
    size_t end = pos;
    while (end < n && text[end] != '\r' && text[end] != '\n') ++end;
    const char *s = text + pos;
    size_t len = end-pos;
    pos = end;
    if (pos < n && text[pos] == '\r') ++pos;
    if (pos < n && text[pos] == '\n') ++pos;
    size_t indent = 0;
    while (indent < len && s[indent] == ' ') ++indent;
    if (len-indent >= 3 && (s[indent] == 96 || s[indent] == '~') &&
        s[indent] == s[indent+1] && s[indent] == s[indent+2] && (!fence || s[indent] == fence)) {
      fence = fence ? 0 : s[indent];
      if (fence && len > indent+3) { MD_PUT(s+indent+3,len-indent-3,MD_MUTED); MD_LIT("\n",MD_MUTED); }
      continue;
    }
    if (fence) { MD_LIT("  ",MD_CODE); MD_PUT(s,len,MD_CODE); MD_LIT("\n",MD_CODE); continue; }
    if (len == 3 && (!memcmp(s,"---",3) || !memcmp(s,"***",3))) { MD_LIT("──────────────\n", MD_RULE); continue; }
    if (len > 1 && s[0] == '|') {
      int divider = 1;
      for (size_t k=0;k<len;k++) if (!strchr("| :-",s[k])) { divider = 0; break; }
      if (!divider) { MD_PUT(s,len,MD_TABLE); MD_LIT("\n",MD_TABLE); }
      continue;
    }
    unsigned style = MD_BODY;
    size_t i = 0;
    while (i < len && s[i] == '#' && i < 6) ++i;
    if (i && i < len && s[i] == ' ') { style = i == 1 ? MD_H1 : i == 2 ? MD_H2 : MD_H3; ++i; }
    else if (len && s[0] == '>') { style = MD_QUOTE; MD_LIT("┃ ",MD_LINK); i=1; }
    else if (len >= indent+2 && strchr("-+*",s[indent]) && s[indent+1]==' ') {
      MD_PUT(s,indent,MD_BODY); i=indent+2;
      if (len-i>=4 && s[i]=='[' && s[i+2]==']' && s[i+3]==' ' && strchr(" xX",s[i+1])) {
        if (s[i+1]==' ') MD_LIT("☐  ",MD_MUTED); else MD_LIT("☑  ",MD_LINK);
        i+=4;
      } else MD_LIT("•  ",MD_LINK);
    } else i=0;
    if (!md_inline(d,s+i,len-i,style)) return 0;
    MD_LIT("\n",style);
  }
  return 1;
}
#undef MD_PUT
#undef MD_LIT
