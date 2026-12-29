// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Native arm64 helper for an arm64-only decoder. No filenames or command strings.
#include "open/core_archive.h"
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
long read(int, void *, size_t);
long write(int, const void *, size_t);
#include "open/zstd_decode.h"

static int transfer(int output, void *data, size_t n) {
  uint8_t *p = data;
  while (n) {
    long r = output ? write(1, p, n) : read(0, p, n);
    if (r <= 0) return 0;
    n -= r; p += r;
  }
  return 1;
}
int main(int argc, char **argv) {
  size_t hdr[2], len = 0;
  if (!transfer(0, hdr, sizeof hdr) || !hdr[0] || !hdr[1] ||
      hdr[0] > 48 * FO_MB || hdr[1] > 48 * FO_MB) return FO_ARC_ERR;
  void *h = argc > 1 ? dlopen(argv[1], 1) : 0; // the jailbreak's own
  if (!h) return FO_ARC_UNSUPPORTED;
  uint8_t *in = malloc(hdr[0]), *out = 0;
  if (!in || !transfer(0, in, hdr[0])) return FO_ARC_ERR;
  int rc = fo_decode_zstd_lib(h, in, hdr[0], hdr[1], &out, &len);
  free(in);
  if (!rc && (!transfer(1, &len, sizeof len) || !transfer(1, out, len))) rc = FO_ARC_ERR;
  free(out);
  return rc;
}
