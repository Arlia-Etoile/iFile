// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
static fo_arc_status fo_decode_zstd_lib(void *h, const uint8_t *in, size_t n, size_t limit, uint8_t **out, size_t *len) {
  unsigned long long (*size)(const void *, size_t) = dlsym(h, "ZSTD_getFrameContentSize");
  size_t (*decode)(void *, size_t, const void *, size_t) = dlsym(h, "ZSTD_decompress");
  unsigned (*error)(size_t) = dlsym(h, "ZSTD_isError");
  int (*code)(size_t) = dlsym(h, "ZSTD_getErrorCode");
  if (!size || !decode || !error || !code) return FO_ARC_UNSUPPORTED;
  unsigned long long expected = size(in, n);
  if (expected == (unsigned long long)-2) return FO_ARC_ERR;
  if (expected != (unsigned long long)-1 && expected > limit) return FO_ARC_TOO_LARGE;
  size_t cap = expected && expected <= limit ? expected : (limit < 8192 ? limit : 8192);
  for (;;) {
    uint8_t *buf = malloc(cap);
    if (!buf) return FO_ARC_ERR;
    size_t r = decode(buf, cap, in, n);
    if (!error(r)) { *out = buf; *len = r; return FO_ARC_OK; }
    free(buf);
    if (code(r) != 70 /* dstSize_tooSmall */) return FO_ARC_ERR;
    if (cap == limit) return FO_ARC_TOO_LARGE;
    cap = cap > limit / 2 ? limit : cap * 2;
  }
}
