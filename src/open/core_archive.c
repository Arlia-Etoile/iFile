// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "core_archive.h"
#ifdef FO_HOST_LIBC
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#else
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
int open(const char *, int, ...);
int openat(int, const char *, int, ...);
int mkdirat(int, const char *, unsigned short);
int unlinkat(int, const char *, int);
int fchmod(int, unsigned short);
int fsync(int);
int renameat(int, const char *, int, const char *);
unsigned arc4random(void);
int close(int);
long write(int, const void *, size_t);
int *__error(void);
#ifndef O_RDONLY
#define O_RDONLY 0x0000
#define O_WRONLY 0x0001
#define O_CREAT  0x0200
#define O_TRUNC  0x0400
#define O_EXCL   0x0800
#define O_NOFOLLOW 0x0100
#define O_DIRECTORY 0x100000
#define O_CLOEXEC 0x1000000
#endif
#ifndef EEXIST
#define EEXIST 17
#define ENOSPC 28
#endif
#define errno (*__error())
#endif

#define ARC_MAX_ENTRIES 20000
#define ARC_MAX_EXTRACT_TOTAL (256ULL * FO_MB)
#define ARC_MAX_DECOMP_TAR (48UL * FO_MB)

int fo_arc_safe_path(const char *raw, char *clean, size_t cap) {
  if (!raw || !clean || cap < 8) return 0;
  size_t len = strlen(raw);
  if (!len || len > 4096) return 0;
  if (raw[0] == '/' || raw[0] == '\\') return 0;

  size_t i = 0, out = 0;
  int depth = 0;
  // Skip leading "./"
  while (raw[i] == '.' && raw[i + 1] == '/') {
    i += 2;
    while (raw[i] == '/') i++;
  }
  while (i < len) {
    while (i < len && raw[i] == '/') i++;
    if (i >= len) break;
    size_t start = i;
    while (i < len && raw[i] != '/') {
      unsigned char c = (unsigned char)raw[i];
      if (c < 0x20 || c == 0x7f || c == '\\') return 0;
      i++;
    }
    size_t clen = i - start;
    if (!clen || clen > 255) return 0;
    if ((clen == 1 && raw[start] == '.') ||
        (clen == 2 && raw[start] == '.' && raw[start + 1] == '.'))
      return 0;
    if (++depth > 32) return 0;
    size_t need = (out ? 1 : 0) + clen + 1;
    if (out + need > cap) return 0;
    if (out) clean[out++] = '/';
    memcpy(clean + out, raw + start, clen);
    out += clen;
  }
  if (!out) return 0;
  clean[out] = 0;
  return 1;
}

fo_arc_fmt fo_arc_detect(const uint8_t *b, size_t n, const char *ext) {
  if (!b || n < 4) return FO_ARC_UNKNOWN;
  if (!memcmp(b, "PK\x03\x04", 4) || !memcmp(b, "PK\x05\x06", 4))
    return fo_ieq(ext, "ipa") ? FO_ARC_IPA : FO_ARC_ZIP;
  if (n >= 8 && !memcmp(b, "!<arch>\n", 8)) {
    if (fo_ieq(ext, "deb")) return FO_ARC_DEB;
    size_t lim = n < 256 ? n : 256;
    for (size_t i = 8; i + 13 <= lim; ++i)
      if (!memcmp(b + i, "debian-binary", 13)) return FO_ARC_DEB;
    return FO_ARC_AR;
  }
  if (b[0] == 0x1f && b[1] == 0x8b) return FO_ARC_GZIP;
  if (b[0] == 'B' && b[1] == 'Z' && b[2] == 'h' && b[3] >= '1' && b[3] <= '9') return FO_ARC_BZIP2;
  if (n >= 6 && !memcmp(b, "\xfd""7zXZ\x00", 6)) return FO_ARC_XZ;
  if (!memcmp(b, "\x28\xb5\x2f\xfd", 4)) return FO_ARC_ZSTD;
  if (n >= 6 && !memcmp(b, "7z\xbc\xaf\x27\x1c", 6)) return FO_ARC_7Z;
  if (n >= 6 && !memcmp(b, "Rar!\x1a\x07", 6)) return FO_ARC_RAR;
  if (n >= 263 && !memcmp(b + 257, "ustar", 5)) return FO_ARC_TAR;
  return FO_ARC_UNKNOWN;
}

static size_t arc_initial_capacity(size_t n, size_t factor, size_t minimum, size_t limit) {
  if (limit <= minimum || n > limit / factor) return limit;
  return n * factor < minimum ? minimum : n * factor;
}

// --- Dynamic zlib / bz2 / lzma / libcompression loaders ---
typedef struct {
  const uint8_t *next_in; unsigned avail_in; unsigned long total_in;
  uint8_t *next_out; unsigned avail_out; unsigned long total_out;
  const char *msg; void *state;
  void *(*zalloc)(void *, unsigned, unsigned);
  void (*zfree)(void *, void *);
  void *opaque; int data_type; unsigned long adler, reserved;
} fo_z_stream;

static struct {
  int tried, ok;
  int (*init2)(fo_z_stream *, int, const char *, int);
  int (*inflate)(fo_z_stream *, int);
  int (*end)(fo_z_stream *);
} ZLIB;

static int zlib_load(void) {
  if (ZLIB.tried) return ZLIB.ok;
  ZLIB.tried = 1;
#ifdef __APPLE__
  void *h = dlopen("/usr/lib/libz.1.dylib", 1);
#else
  void *h = dlopen("libz.so.1", 1);
  if (!h) h = dlopen("libz.so", 1);
#endif
  if (!h) return 0;
  ZLIB.init2 = (int (*)(fo_z_stream *, int, const char *, int))dlsym(h, "inflateInit2_");
  ZLIB.inflate = (int (*)(fo_z_stream *, int))dlsym(h, "inflate");
  ZLIB.end = (int (*)(fo_z_stream *))dlsym(h, "inflateEnd");
  ZLIB.ok = ZLIB.init2 && ZLIB.inflate && ZLIB.end;
  return ZLIB.ok;
}

static fo_arc_status zlib_inflate_buf(const uint8_t *in, size_t in_len, int wbits,
                                      size_t max_out, uint8_t **out, size_t *out_len) {
  if (!max_out) return FO_ARC_TOO_LARGE;
  if (!zlib_load()) return FO_ARC_UNSUPPORTED;
  if (in_len > 0x7fffffffU) return FO_ARC_TOO_LARGE;
  fo_z_stream zs;
  memset(&zs, 0, sizeof zs);
  if (ZLIB.init2(&zs, wbits, "1.2.12", (int)sizeof(fo_z_stream)) != 0) return FO_ARC_ERR;
  size_t cap = arc_initial_capacity(in_len, 2, 4096, max_out);
  uint8_t *buf = (uint8_t *)malloc(cap);
  if (!buf) { ZLIB.end(&zs); return FO_ARC_ERR; }
  zs.next_in = in;
  zs.avail_in = (unsigned)in_len;
  size_t total = 0;
  int rc = 0;
  for (;;) {
    if (total == cap) {
      if (cap >= max_out) { free(buf); ZLIB.end(&zs); return FO_ARC_TOO_LARGE; }
      size_t nc = cap > max_out / 2 ? max_out : cap * 2;
      uint8_t *nb = (uint8_t *)realloc(buf, nc);
      if (!nb) { free(buf); ZLIB.end(&zs); return FO_ARC_ERR; }
      buf = nb; cap = nc;
    }
    zs.next_out = buf + total;
    zs.avail_out = (unsigned)(cap - total > 0x40000000U ? 0x40000000U : cap - total);
    rc = ZLIB.inflate(&zs, 0);
    total = (size_t)(zs.next_out - buf);
    if (rc == 1) break; // Z_STREAM_END
    if (rc != 0) { free(buf); ZLIB.end(&zs); return FO_ARC_ERR; }
    if (zs.avail_in == 0 && zs.avail_out > 0) { free(buf); ZLIB.end(&zs); return FO_ARC_ERR; }
  }
  ZLIB.end(&zs);
  *out = buf;
  *out_len = total;
  return FO_ARC_OK;
}

// Optional libbz2 via dlopen
typedef struct {
  char *next_in; unsigned avail_in; unsigned total_in_lo32, total_in_hi32;
  char *next_out; unsigned avail_out; unsigned total_out_lo32, total_out_hi32;
  void *state; void *(*bzalloc)(void *, int, int); void (*bzfree)(void *, void *); void *opaque;
} fo_bz_stream;

static fo_arc_status bz2_decompress_buf(const uint8_t *in, size_t in_len, size_t max_out, uint8_t **out, size_t *out_len) {
#ifdef __APPLE__
  void *h = dlopen("/usr/lib/libbz2.1.0.dylib", 1);
#else
  void *h = dlopen("libbz2.so.1.0", 1);
  if (!h) h = dlopen("libbz2.so.1", 1);
#endif
  if (!h) return FO_ARC_UNSUPPORTED;
  int (*init)(fo_bz_stream *, int, int) = (int (*)(fo_bz_stream *, int, int))dlsym(h, "BZ2_bzDecompressInit");
  int (*decomp)(fo_bz_stream *) = (int (*)(fo_bz_stream *))dlsym(h, "BZ2_bzDecompress");
  int (*end)(fo_bz_stream *) = (int (*)(fo_bz_stream *))dlsym(h, "BZ2_bzDecompressEnd");
  if (!init || !decomp || !end) return FO_ARC_UNSUPPORTED;
  fo_bz_stream s; memset(&s, 0, sizeof s);
  if (init(&s, 0, 0) != 0) return FO_ARC_ERR;
  size_t cap = arc_initial_capacity(in_len, 2, 4096, max_out);
  uint8_t *buf = (uint8_t *)malloc(cap);
  if (!buf) { end(&s); return FO_ARC_ERR; }
  s.next_in = (char *)in; s.avail_in = (unsigned)in_len;
  size_t total = 0;
  for (;;) {
    if (total == cap) {
      if (cap >= max_out) { free(buf); end(&s); return FO_ARC_TOO_LARGE; }
      size_t nc = cap > max_out / 2 ? max_out : cap * 2;
      uint8_t *nb = (uint8_t *)realloc(buf, nc);
      if (!nb) { free(buf); end(&s); return FO_ARC_ERR; }
      buf = nb; cap = nc;
    }
    s.next_out = (char *)(buf + total);
    s.avail_out = (unsigned)(cap - total > 0x40000000U ? 0x40000000U : cap - total);
    unsigned before = s.avail_in;
    size_t written = total;
    int rc = decomp(&s);
    total = (size_t)((uint8_t *)s.next_out - buf);
    if (rc == 4) break; // BZ_STREAM_END
    if (rc != 0 || (before == s.avail_in && written == total)) { free(buf); end(&s); return FO_ARC_ERR; }
  }
  end(&s);
  *out = buf; *out_len = total;
  return FO_ARC_OK;
}

// Optional XZ via Apple libcompression (COMPRESSION_LZMA = 0x306) or Linux liblzma
typedef struct {
  uint8_t *dst_ptr; size_t dst_size;
  const uint8_t *src_ptr; size_t src_size;
  void *state;
} fo_comp_stream;

static fo_arc_status xz_decompress_buf(const uint8_t *in, size_t in_len, size_t max_out, uint8_t **out, size_t *out_len) {
  // Reject incomplete XZ footers before a buffer error triggers repeated growth.
  // Stream padding consists of zero bytes in groups of four.
  size_t end = in_len;
  while (end && !in[end - 1]) --end;
  if ((in_len & 3) || (end & 3) || end < 32 || in[end - 2] != 'Y' || in[end - 1] != 'Z')
    return FO_ARC_ERR;
#ifdef __APPLE__
  void *h = dlopen("/usr/lib/libcompression.dylib", 1);
  if (!h) return FO_ARC_UNSUPPORTED;
  int (*c_init)(fo_comp_stream *, int, int) = (int (*)(fo_comp_stream *, int, int))dlsym(h, "compression_stream_init");
  int (*c_proc)(fo_comp_stream *, int) = (int (*)(fo_comp_stream *, int))dlsym(h, "compression_stream_process");
  int (*c_dest)(fo_comp_stream *) = (int (*)(fo_comp_stream *))dlsym(h, "compression_stream_destroy");
  if (!c_init || !c_proc || !c_dest) return FO_ARC_UNSUPPORTED;
  fo_comp_stream s; memset(&s, 0, sizeof s);
  if (c_init(&s, 1 /* DECODE */, 0x306 /* LZMA */) != 0) return FO_ARC_ERR;
  size_t cap = arc_initial_capacity(in_len, 3, 8192, max_out);
  uint8_t *buf = (uint8_t *)malloc(cap);
  if (!buf) { c_dest(&s); return FO_ARC_ERR; }
  s.src_ptr = in; s.src_size = in_len;
  size_t total = 0;
  for (;;) {
    if (total == cap) {
      if (cap >= max_out) { free(buf); c_dest(&s); return FO_ARC_TOO_LARGE; }
      size_t nc = cap > max_out / 2 ? max_out : cap * 2;
      uint8_t *nb = (uint8_t *)realloc(buf, nc);
      if (!nb) { free(buf); c_dest(&s); return FO_ARC_ERR; }
      buf = nb; cap = nc;
    }
    s.dst_ptr = buf + total; s.dst_size = cap - total;
    size_t before = s.src_size, written = total;
    int rc = c_proc(&s, 1 /* FINALIZE */);
    total = (size_t)(s.dst_ptr - buf);
    if (rc == 1 /* END */) break;
    if (rc != 0 || (before == s.src_size && written == total)) { free(buf); c_dest(&s); return FO_ARC_ERR; }
  }
  c_dest(&s);
  *out = buf; *out_len = total;
  return FO_ARC_OK;
#else
  void *h = dlopen("liblzma.so.5", 1);
  if (!h) return FO_ARC_UNSUPPORTED;
  // The allocator argument precedes the input buffer, even with default allocation.
  typedef int (*decode_fn)(uint64_t *, uint32_t, const void *, const uint8_t *,
                           size_t *, size_t, uint8_t *, size_t *, size_t);
  decode_fn buf_dec = (decode_fn)dlsym(h, "lzma_stream_buffer_decode");
  if (!buf_dec) return FO_ARC_UNSUPPORTED;
  size_t cap = arc_initial_capacity(in_len, 4, 8192, max_out);
  for (;;) {
    uint8_t *buf = (uint8_t *)malloc(cap);
    if (!buf) return FO_ARC_ERR;
    uint64_t memlim = 64 * FO_MB;
    size_t ip = 0, op = 0;
    int rc = buf_dec(&memlim, 0, 0, in, &ip, in_len, buf, &op, cap);
    if (rc == 0) { *out = buf; *out_len = op; return FO_ARC_OK; }
    free(buf);
    if (rc == 10 /* LZMA_BUF_ERROR */ && cap < max_out) {
      cap = cap > max_out / 2 ? max_out : cap * 2;
      continue;
    }
    return rc == 10 ? FO_ARC_TOO_LARGE : FO_ARC_ERR;
  }
#endif
}

#include "../jbroot.h"
static void *fo_archive_library(void) {
#ifdef __APPLE__
  void *h = dlopen("/usr/lib/libarchive.2.dylib", 1);
  if (!h) h = dlopen("/usr/lib/libarchive.dylib", 1);
  char jb[1100];
  if (!h) h = dlopen(jb_path("/usr/lib/libarchive.13.dylib", jb, sizeof jb), 1);
  return h;
#else
  return dlopen("libarchive.so.13", 1);
#endif
}

static fo_arc_status zstd_filter(const uint8_t *in, size_t n, size_t limit, uint8_t **out, size_t *len) {
  void *h = fo_archive_library();
  if (!h) return FO_ARC_UNSUPPORTED;
  void *(*create)(void) = dlsym(h, "archive_read_new");
  int (*release)(void *) = dlsym(h, "archive_read_free");
  int (*enable)(void *) = dlsym(h, "archive_read_support_filter_zstd");
  int (*raw)(void *) = dlsym(h, "archive_read_support_format_raw");
  int (*start)(void *, const void *, size_t) = dlsym(h, "archive_read_open_memory");
  int (*next)(void *, void **) = dlsym(h, "archive_read_next_header");
  long (*read_data)(void *, void *, size_t) = dlsym(h, "archive_read_data");
  if (!create || !release || !enable || !raw || !start || !next || !read_data) return FO_ARC_UNSUPPORTED;
  void *ar = create(), *entry = 0;
  if (!ar) return FO_ARC_ERR;
  fo_arc_status status = FO_ARC_UNSUPPORTED;
  uint8_t *data = 0;
  size_t used = 0, cap = arc_initial_capacity(n, 3, 8192, limit);
  // A warning here means libarchive would need an external program.
  if (enable(ar) || raw(ar)) goto done;
  status = FO_ARC_ERR;
  if (start(ar, in, n) || next(ar, &entry)) goto done;
  data = malloc(cap);
  if (!data) goto done;
  for (;;) {
    uint8_t extra;
    long r = used < cap ? read_data(ar, data + used, cap - used) : read_data(ar, &extra, 1);
    if (r < 0) break;
    if (!r) { status = FO_ARC_OK; *out = data; *len = used; data = 0; break; }
    if (used == cap) {
      if (cap == limit) { status = FO_ARC_TOO_LARGE; break; }
      cap = cap > limit / 2 ? limit : cap * 2;
      uint8_t *more = realloc(data, cap);
      if (!more) break;
      data = more; data[used] = extra;
    }
    used += (size_t)r;
  }
done:
  free(data); release(ar);
  return status;
}

#include "zstd_decode.h"
#ifdef __APPLE__
#include "zstd_client.h"
#endif
static fo_arc_status zstd_decode(const uint8_t *in, size_t n, size_t limit, uint8_t **out, size_t *len) {
#ifdef __APPLE__
  void *h = dlopen("/usr/lib/libzstd.1.dylib", 1);
  if (!h) h = dlopen("/usr/lib/libzstd.dylib", 1);
  char jb[1100];
  if (!h) h = dlopen(jb_path("/usr/lib/libzstd.1.dylib", jb, sizeof jb), 1);
#else
  void *h = dlopen("libzstd.so.1", 1);
#endif
  if (!h) {
    fo_arc_status st = zstd_filter(in, n, limit, out, len);
#ifdef __APPLE__
    if (st == FO_ARC_UNSUPPORTED) return fo_zstd_child(in, n, limit, out, len);
#endif
    return st;
  }
  return fo_decode_zstd_lib(h, in, n, limit, out, len);
}

fo_arc_status fo_arc_decompress(fo_arc_fmt fmt, const uint8_t *in, size_t in_len,
                                size_t max_out, uint8_t **out, size_t *out_len) {
  if (!in || !in_len || !out || !out_len || !max_out) return FO_ARC_ERR;
  *out = 0; *out_len = 0;
  if (fmt == FO_ARC_ZSTD) return zstd_decode(in, in_len, max_out, out, out_len);
  if (fmt == FO_ARC_GZIP) return zlib_inflate_buf(in, in_len, 16 + 15, max_out, out, out_len);
  if (fmt == FO_ARC_BZIP2 && in_len > 0xffffffffU) return FO_ARC_TOO_LARGE;
  if (fmt == FO_ARC_BZIP2) return bz2_decompress_buf(in, in_len, max_out, out, out_len);
  if (fmt == FO_ARC_XZ) return xz_decompress_buf(in, in_len, max_out, out, out_len);
  return FO_ARC_UNSUPPORTED;
}

static int push_entry(fo_arc_list *list, size_t *cap, const fo_arc_entry *e) {
  if (list->count >= ARC_MAX_ENTRIES) { list->truncated = 1; return 0; }
  if (list->count >= *cap) {
    size_t nc = *cap ? *cap * 2 : 32;
    if (nc > ARC_MAX_ENTRIES) nc = ARC_MAX_ENTRIES;
    fo_arc_entry *ni = (fo_arc_entry *)realloc(list->items, nc * sizeof *ni);
    if (!ni) return 0;
    list->items = ni; *cap = nc;
  }
  list->items[list->count++] = *e;
  if (e->size <= ARC_MAX_EXTRACT_TOTAL - list->total_size) list->total_size += e->size;
  else list->total_size = ARC_MAX_EXTRACT_TOTAL;
  return 1;
}

// --- Pure-C ZIP / IPA parser ---
static fo_arc_status parse_zip(const uint8_t *b, size_t n, fo_arc_fmt fmt, fo_arc_list *out) {
  if (n < 22) return FO_ARC_ERR;
  size_t min_pos = n > 65557 ? n - 65557 : 0;
  size_t eocd = (size_t)-1;
  for (size_t i = n - 22;; --i) {
    if (!memcmp(b + i, "PK\x05\x06", 4)) {
      uint16_t clen = fo_le16(b + i + 20);
      if (i + 22 + clen == n) { eocd = i; break; }
    }
    if (i == min_pos) break;
  }
  if (eocd == (size_t)-1) return FO_ARC_ERR;
  uint16_t cd_entries = fo_le16(b + eocd + 10);
  uint32_t cd_size = fo_le32(b + eocd + 12);
  uint32_t cd_off = fo_le32(b + eocd + 16);
  size_t cd_end = 0;
  if (fo_add_ov(cd_off, cd_size, &cd_end) || cd_end > eocd) return FO_ARC_ERR;

  size_t pos = cd_off, cap = 0;
  out->fmt = fmt;
  for (uint32_t k = 0; k < cd_entries && pos + 46 <= cd_end; ++k) {
    if (memcmp(b + pos, "PK\x01\x02", 4)) break;
    uint16_t method = fo_le16(b + pos + 10);
    uint32_t crc = fo_le32(b + pos + 16);
    uint32_t csize = fo_le32(b + pos + 20);
    uint32_t usize = fo_le32(b + pos + 24);
    uint16_t nlen = fo_le16(b + pos + 28);
    uint16_t xlen = fo_le16(b + pos + 30);
    uint16_t clen = fo_le16(b + pos + 32);
    uint32_t ext_attr = fo_le32(b + pos + 38);
    uint32_t lhoff = fo_le32(b + pos + 42);
    size_t rec_end = 0;
    if (fo_add_ov(pos + 46, (size_t)nlen + xlen + clen, &rec_end) || rec_end > cd_end) break;
    if (nlen > 0 && nlen < 1024 && lhoff < cd_off) {
      char raw[1024], clean[1024];
      memcpy(raw, b + pos + 46, nlen); raw[nlen] = 0;
      int is_dir = (raw[nlen - 1] == '/');
      uint32_t unix_mode = ext_attr >> 16;
      int is_link = ((unix_mode & 0170000) == 0120000);
      if (fo_arc_safe_path(raw, clean, sizeof clean)) {
        fo_arc_entry e;
        memset(&e, 0, sizeof e);
        size_t sl = strlen(clean);
        e.path = (char *)malloc(sl + 1);
        if (e.path) {
          memcpy(e.path, clean, sl + 1);
          e.size = usize; e.csize = csize; e.offset = lhoff; e.method = method; e.crc = crc;
          e.is_dir = (uint8_t)is_dir; e.is_link = (uint8_t)is_link;
          e.mode = fo_arc_safe_mode(unix_mode, is_dir);
          if (!push_entry(out, &cap, &e)) { free(e.path); break; }
        }
      }
    }
    pos = rec_end;
  }
  return FO_ARC_OK;
}

// --- Pure-C TAR (ustar / GNU / PAX) parser ---
static int parse_octal(const uint8_t *p, size_t n, uint64_t *val) {
  size_t i = 0;
  while (i < n && (p[i] == ' ' || p[i] == '\0')) i++;
  if (i == n) { *val = 0; return 1; }
  uint64_t v = 0;
  for (; i < n && p[i] != '\0' && p[i] != ' '; ++i) {
    if (p[i] < '0' || p[i] > '7') return 0;
    if (v > (UINT64_MAX >> 3)) return 0;
    v = (v << 3) | (uint64_t)(p[i] - '0');
  }
  *val = v;
  return 1;
}

static int tar_checksum_ok(const uint8_t *hdr) {
  uint64_t want = 0;
  if (!parse_octal(hdr + 148, 8, &want)) return 0;
  uint64_t u = 0; int64_t s = 0;
  for (int i = 0; i < 512; ++i) {
    uint8_t c = (i >= 148 && i < 156) ? ' ' : hdr[i];
    u += c; s += (int8_t)c;
  }
  return u == want || (s >= 0 && (uint64_t)s == want);
}

static fo_arc_status parse_tar(const uint8_t *b, size_t n, fo_arc_list *out) {
  size_t pos = 0, cap = 0;
  char long_name[1024]; long_name[0] = 0;
  out->fmt = FO_ARC_TAR;
  while (pos + 512 <= n) {
    const uint8_t *h = b + pos;
    int all_zero = 1;
    for (int i = 0; i < 512; ++i) if (h[i]) { all_zero = 0; break; }
    if (all_zero) break;
    if (!tar_checksum_ok(h)) return out->count ? FO_ARC_OK : FO_ARC_ERR;
    uint64_t sz = 0, mode = 0;
    if (!parse_octal(h + 124, 12, &sz) || !parse_octal(h + 100, 8, &mode)) break;
    size_t data_off = pos + 512;
    uint64_t padded = (sz + 511ULL) & ~511ULL;
    if (padded < sz || padded > n - data_off) break;
    char tf = (char)h[156];
    if (tf == 'L') { // GNU LongLink name
      size_t cp = sz < sizeof long_name - 1 ? (size_t)sz : sizeof long_name - 1;
      memcpy(long_name, b + data_off, cp); long_name[cp] = 0;
      pos = data_off + (size_t)padded;
      continue;
    }
    if (tf == 'x' || tf == 'g') { // PAX extended header (extract bounded path= if present)
      size_t q = 0;
      while (q < sz) {
        size_t nl = q;
        while (nl < sz && b[data_off + nl] != '\n') nl++;
        size_t sp = q;
        while (sp < nl && b[data_off + sp] != ' ') sp++;
        if (sp + 6 < nl && !memcmp(b + data_off + sp + 1, "path=", 5)) {
          size_t pl = nl - (sp + 6);
          if (pl < sizeof long_name) { memcpy(long_name, b + data_off + sp + 6, pl); long_name[pl] = 0; }
        }
        q = nl + 1;
      }
      pos = data_off + (size_t)padded;
      continue;
    }
    char raw[1024], clean[1024];
    if (long_name[0]) {
      snprintf(raw, sizeof raw, "%s", long_name);
      long_name[0] = 0;
    } else {
      char pfx[156], nm[101];
      memcpy(pfx, h + 345, 155); pfx[155] = 0;
      memcpy(nm, h, 100); nm[100] = 0;
      if (pfx[0]) snprintf(raw, sizeof raw, "%s/%s", pfx, nm);
      else snprintf(raw, sizeof raw, "%s", nm);
    }
    int is_dir = (tf == '5') || (raw[0] && raw[strlen(raw) - 1] == '/');
    int is_link = (tf == '1' || tf == '2');
    if ((tf == '0' || tf == '\0' || is_dir || is_link) && fo_arc_safe_path(raw, clean, sizeof clean)) {
      fo_arc_entry e;
      memset(&e, 0, sizeof e);
      size_t sl = strlen(clean);
      e.path = (char *)malloc(sl + 1);
      if (e.path) {
        memcpy(e.path, clean, sl + 1);
        e.size = sz; e.offset = data_off;
        e.is_dir = (uint8_t)is_dir; e.is_link = (uint8_t)is_link;
        e.mode = fo_arc_safe_mode((uint32_t)mode, is_dir);
        if (!push_entry(out, &cap, &e)) { free(e.path); break; }
      }
    }
    pos = data_off + (size_t)padded;
  }
  return FO_ARC_OK;
}

// --- Pure-C AR / DEB parser ---
static int parse_dec(const uint8_t *p, size_t n, uint64_t *val) {
  size_t i = 0;
  while (i < n && p[i] == ' ') i++;
  if (i == n) return 0;
  uint64_t v = 0;
  for (; i < n && p[i] != ' ' && p[i] != '\0'; ++i) {
    if (p[i] < '0' || p[i] > '9') return 0;
    if (v > (UINT64_MAX - 9) / 10) return 0;
    v = v * 10 + (uint64_t)(p[i] - '0');
  }
  *val = v;
  return 1;
}

static fo_arc_status parse_deb_or_ar(const uint8_t *b, size_t n, fo_arc_fmt fmt, fo_arc_list *out) {
  if (n < 8 || memcmp(b, "!<arch>\n", 8)) return FO_ARC_ERR;
  size_t pos = 8, cap = 0;
  out->fmt = fmt;
  const uint8_t *ctrl_ptr = 0, *data_ptr = 0;
  size_t ctrl_len = 0, data_len = 0;
  fo_arc_fmt ctrl_fmt = FO_ARC_UNKNOWN, data_fmt = FO_ARC_UNKNOWN;

  while (pos + 60 <= n) {
    const uint8_t *h = b + pos;
    if (h[58] != '`' || h[59] != '\n') break;
    uint64_t sz = 0;
    if (!parse_dec(h + 48, 10, &sz)) break;
    size_t doff = pos + 60;
    if (sz > n - doff) break;
    char nm[32];
    memcpy(nm, h, 16); nm[16] = 0;
    size_t nl = 16;
    while (nl > 0 && (nm[nl - 1] == ' ' || nm[nl - 1] == '/')) nm[--nl] = 0;
    if (fmt == FO_ARC_DEB) {
      if (!strncmp(nm, "control.tar", 11)) {
        ctrl_ptr = b + doff; ctrl_len = (size_t)sz;
        ctrl_fmt = fo_arc_detect(ctrl_ptr, ctrl_len, nm + 12);
        if (ctrl_fmt == FO_ARC_UNKNOWN && !strcmp(nm, "control.tar")) ctrl_fmt = FO_ARC_TAR;
      } else if (!strncmp(nm, "data.tar", 8)) {
        data_ptr = b + doff; data_len = (size_t)sz;
        data_fmt = fo_arc_detect(data_ptr, data_len, nm + 9);
        if (data_fmt == FO_ARC_UNKNOWN && !strcmp(nm, "data.tar")) data_fmt = FO_ARC_TAR;
      }
    } else {
      char clean[64];
      if (fo_arc_safe_path(nm, clean, sizeof clean)) {
        fo_arc_entry e; memset(&e, 0, sizeof e);
        e.path = (char *)malloc(strlen(clean) + 1);
        if (e.path) {
          memcpy(e.path, clean, strlen(clean) + 1);
          e.size = sz; e.offset = doff; e.mode = 0644;
          if (!push_entry(out, &cap, &e)) { free(e.path); break; }
        }
      }
    }
    pos = doff + (size_t)sz + (size_t)(sz & 1);
  }

  if (fmt != FO_ARC_DEB) return FO_ARC_OK;

  // Parse control.tar.* for Package metadata & maintainer scripts (read-only!)
  if (ctrl_ptr && ctrl_len) {
    uint8_t *ctar = 0; size_t ctar_len = 0;
    const uint8_t *use = ctrl_ptr; size_t use_len = ctrl_len;
    if (ctrl_fmt != FO_ARC_TAR) {
      if (fo_arc_decompress(ctrl_fmt, ctrl_ptr, ctrl_len, 4 * FO_MB, &ctar, &ctar_len) == FO_ARC_OK) {
        use = ctar; use_len = ctar_len;
      } else { use = 0; }
    }
    if (use) {
      fo_arc_list cl; memset(&cl, 0, sizeof cl);
      if (parse_tar(use, use_len, &cl) == FO_ARC_OK) {
        for (size_t i = 0; i < cl.count; ++i) {
          if (cl.items[i].is_dir || cl.items[i].size > 256 * 1024) continue;
          const char *bn = strrchr(cl.items[i].path, '/');
          bn = bn ? bn + 1 : cl.items[i].path;
          size_t sl = (size_t)cl.items[i].size;
          if (!strcmp(bn, "control") && !out->pkg_meta) {
            out->pkg_meta = (char *)malloc(sl + 1);
            if (out->pkg_meta) { memcpy(out->pkg_meta, use + cl.items[i].offset, sl); out->pkg_meta[sl] = 0; }
          } else if (!strcmp(bn, "preinst") || !strcmp(bn, "postinst") || !strcmp(bn, "prerm") || !strcmp(bn, "postrm")) {
            size_t sc = out->script_count;
            char **sn = (char **)realloc(out->script_names, (sc + 1) * sizeof(char *));
            char **st = (char **)realloc(out->script_texts, (sc + 1) * sizeof(char *));
            if (sn && st) {
              out->script_names = sn; out->script_texts = st;
              sn[sc] = (char *)malloc(strlen(bn) + 1);
              st[sc] = (char *)malloc(sl + 1);
              if (sn[sc] && st[sc]) {
                memcpy(sn[sc], bn, strlen(bn) + 1);
                memcpy(st[sc], use + cl.items[i].offset, sl); st[sc][sl] = 0;
                out->script_count = sc + 1;
              }
            }
          }
        }
      }
      fo_arc_free(&cl);
    }
    free(ctar);
  }

  // Parse data.tar.* for file listing
  if (data_ptr && data_len) {
    if (data_fmt == FO_ARC_TAR) {
      parse_tar(data_ptr, data_len, out);
      out->fmt = FO_ARC_DEB;
      // Offset points into original buffer -> adjust offsets relative to b
      for (size_t i = 0; i < out->count; ++i) out->items[i].offset += (uint64_t)(data_ptr - b);
    } else {
      uint8_t *dtar = 0; size_t dtar_len = 0;
      fo_arc_status st = fo_arc_decompress(data_fmt, data_ptr, data_len, ARC_MAX_DECOMP_TAR, &dtar, &dtar_len);
      if (st == FO_ARC_OK) {
        parse_tar(dtar, dtar_len, out);
        out->fmt = FO_ARC_DEB;
        out->owned_buf = dtar;
        out->owned_len = dtar_len;
      } else if (!out->pkg_meta) {
        return st;
      }
    }
  }
  return FO_ARC_OK;
}

// Restrict libarchive to the selected container. Never use filesystem extraction or external filters.
static fo_arc_status read_optional_archive(const uint8_t *buf, size_t len, fo_arc_list *out) {
  void *h = fo_archive_library();
  if (!h) return FO_ARC_UNSUPPORTED;
  void *(*create)(void) = dlsym(h, "archive_read_new");
  int (*release)(void *) = dlsym(h, "archive_read_free");
  int (*enable)(void *) = dlsym(h, out->fmt == FO_ARC_7Z ? "archive_read_support_format_7zip" :
    len >= 8 && buf[6] == 1 ? "archive_read_support_format_rar5" : "archive_read_support_format_rar");
  int (*start)(void *, const void *, size_t) = dlsym(h, "archive_read_open_memory");
  int (*next)(void *, void **) = dlsym(h, "archive_read_next_header");
  const char *(*name)(void *) = dlsym(h, "archive_entry_pathname");
  unsigned (*type)(void *) = dlsym(h, "archive_entry_filetype");
  long long (*size)(void *) = dlsym(h, "archive_entry_size");
  long (*read_data)(void *, void *, size_t) = dlsym(h, "archive_read_data");
  const char *(*hard)(void *) = dlsym(h, "archive_entry_hardlink");
  if (!create || !release || !enable || !start || !next || !type || !name || !size || !read_data || !hard)
    return FO_ARC_UNSUPPORTED;
  void *ar = create(), *entry = 0;
  if (!ar) return FO_ARC_ERR;
  fo_arc_status status = FO_ARC_ERR;
  size_t cap = 0, bytes = 0, allocated = 0;
  if (enable(ar) != 0) { status = FO_ARC_UNSUPPORTED; goto done; }
  if (start(ar, buf, len)) goto done;
  for (size_t i = 0; ; ++i) {
    int rc = next(ar, &entry);
    if (rc == 1) { status = FO_ARC_OK; break; }
    if (rc || !entry) break;
    if (i >= ARC_MAX_ENTRIES) { status = FO_ARC_TOO_LARGE; break; }
    char path[1024];
    unsigned ft = type(entry);
    if ((ft != 0100000 && ft != 0040000) || hard(entry) || !fo_arc_safe_path(name(entry), path, sizeof path)) continue;
    long long n = ft == 0040000 ? 0 : size(entry);
    if (n < 0 || (uint64_t)n > 32 * FO_MB - bytes) { status = FO_ARC_TOO_LARGE; break; }
    if (bytes + n > allocated) {
      allocated = bytes + n;
      if (allocated < 16384) allocated = 16384;
      else if (allocated < 16 * FO_MB) allocated *= 2;
      uint8_t *p = realloc(out->owned_buf, allocated);
      if (!p) break;
      out->owned_buf = p;
    }
    fo_arc_entry e = {0};
    e.offset = bytes; e.size = (uint64_t)n; e.is_dir = ft == 0040000; e.mode = e.is_dir ? 0755 : 0644;
    while (n > 0) {
      long r = read_data(ar, out->owned_buf + bytes, (size_t)n);
      if (r <= 0 || r > n) goto done;
      bytes += r; n -= r;
    }
    uint8_t tail;
    if (read_data(ar, &tail, 1) != 0) goto done;
    out->owned_len = bytes;
    e.path = malloc(strlen(path) + 1);
    if (!e.path) break;
    memcpy(e.path, path, strlen(path) + 1);
    if (!push_entry(out, &cap, &e)) { free(e.path); break; }
  }
done:
  release(ar);
  return status;
}

fo_arc_status fo_arc_parse(const uint8_t *buf, size_t len, const char *ext, fo_arc_list *out) {
  if (!buf || !len || !out) return FO_ARC_ERR;
  memset(out, 0, sizeof *out);
  fo_arc_fmt fmt = fo_arc_detect(buf, len, ext);
  out->fmt = fmt;
  if (fmt == FO_ARC_ZIP || fmt == FO_ARC_IPA) return parse_zip(buf, len, fmt, out);
  if (fmt == FO_ARC_TAR) return parse_tar(buf, len, out);
  if (fmt == FO_ARC_DEB || fmt == FO_ARC_AR) return parse_deb_or_ar(buf, len, fmt, out);
  if (fmt == FO_ARC_GZIP || fmt == FO_ARC_BZIP2 || fmt == FO_ARC_XZ || fmt == FO_ARC_ZSTD) {
    uint8_t *dec = 0; size_t dlen = 0;
    fo_arc_status st = fo_arc_decompress(fmt, buf, len, ARC_MAX_DECOMP_TAR, &dec, &dlen);
    if (st != FO_ARC_OK) return st;
    if (dlen >= 263 && !memcmp(dec + 257, "ustar", 5)) {
      fo_arc_status ts = parse_tar(dec, dlen, out);
      out->owned_buf = dec; out->owned_len = dlen;
      return ts;
    }
    // Single compressed file (not a tar)
    out->owned_buf = dec; out->owned_len = dlen;
    size_t cap = 0;
    fo_arc_entry e; memset(&e, 0, sizeof e);
    e.path = (char *)malloc(16);
    if (e.path) {
      memcpy(e.path, "decompressed", 13);
      e.size = dlen; e.offset = 0; e.mode = 0644;
      push_entry(out, &cap, &e);
    }
    return FO_ARC_OK;
  }
  if (fmt == FO_ARC_7Z || fmt == FO_ARC_RAR) return read_optional_archive(buf, len, out);
  return FO_ARC_ERR;
}

void fo_arc_free(fo_arc_list *list) {
  if (!list) return;
  for (size_t i = 0; i < list->count; ++i) free(list->items[i].path);
  free(list->items);
  free(list->owned_buf);
  free(list->pkg_meta);
  for (size_t i = 0; i < list->script_count; ++i) {
    free(list->script_names[i]);
    free(list->script_texts[i]);
  }
  free(list->script_names);
  free(list->script_texts);
  memset(list, 0, sizeof *list);
}

static uint32_t arc_crc(const uint8_t *p, size_t n) {
  uint32_t t[256], v = 0xffffffffu;
  for (uint32_t i = 0; i < 256; ++i) {
    t[i] = i;
    for (int k = 0; k < 8; ++k) t[i] = (t[i] >> 1) ^ ((t[i] & 1) ? 0xedb88320u : 0);
  }
  while (n--) v = (v >> 8) ^ t[(v ^ *p++) & 255];
  return ~v;
}

fo_arc_status fo_arc_extract_entry(const uint8_t *src, size_t src_len, const fo_arc_list *list,
                                   size_t index, size_t max_bytes, uint8_t **out_buf, size_t *out_len) {
  if (!list || index >= list->count || !out_buf || !out_len) return FO_ARC_ERR;
  *out_buf = 0; *out_len = 0;
  const fo_arc_entry *e = &list->items[index];
  if (e->is_dir || e->is_link) return FO_ARC_ERR;
  if (e->size > max_bytes) return FO_ARC_TOO_LARGE;

  const uint8_t *base = list->owned_buf ? list->owned_buf : src;
  size_t blen = list->owned_buf ? list->owned_len : src_len;
  if (!base) return FO_ARC_ERR;

  if (list->fmt == FO_ARC_ZIP || list->fmt == FO_ARC_IPA) {
    if (e->offset > blen || blen - e->offset < 30) return FO_ARC_ERR;
    const uint8_t *lh = base + e->offset;
    if (memcmp(lh, "PK\x03\x04", 4)) return FO_ARC_ERR;
    uint16_t nlen = fo_le16(lh + 26), xlen = fo_le16(lh + 28);
    size_t data_off = 0, data_end = 0;
    if (fo_add_ov((size_t)e->offset + 30, (size_t)nlen + xlen, &data_off) ||
        fo_add_ov(data_off, (size_t)e->csize, &data_end) || data_end > blen)
      return FO_ARC_ERR;
    if (e->method == 0) {
      if (e->csize != e->size || arc_crc(base + data_off, (size_t)e->size) != e->crc) return FO_ARC_ERR;
      uint8_t *r = (uint8_t *)malloc((size_t)e->size + 1);
      if (!r) return FO_ARC_ERR;
      if (e->size) memcpy(r, base + data_off, (size_t)e->size);
      r[e->size] = 0;
      *out_buf = r; *out_len = (size_t)e->size;
      return FO_ARC_OK;
    }
    if (e->method == 8) {
      // One byte more than declared: enough to see that an entry is larger than it says.
      fo_arc_status st = zlib_inflate_buf(base + data_off, (size_t)e->csize, -15, (size_t)e->size + 1, out_buf, out_len);
      if (st == FO_ARC_TOO_LARGE) return FO_ARC_ERR;
      if (st == FO_ARC_OK && (*out_len != e->size || arc_crc(*out_buf, *out_len) != e->crc)) {
        free(*out_buf); *out_buf = 0; *out_len = 0;
        return FO_ARC_ERR;
      }
      return st;
    }
    return FO_ARC_UNSUPPORTED;
  }

  // TAR / AR / single decompressed file
  size_t end = 0;
  if (e->offset > blen || fo_add_ov((size_t)e->offset, (size_t)e->size, &end) || end > blen) return FO_ARC_ERR;
  uint8_t *r = (uint8_t *)malloc((size_t)e->size + 1);
  if (!r) return FO_ARC_ERR;
  if (e->size) memcpy(r, base + e->offset, (size_t)e->size);
  r[e->size] = 0;
  *out_buf = r; *out_len = (size_t)e->size;
  return FO_ARC_OK;
}

// --- Safe openat(O_NOFOLLOW) extraction into dest_dir ---
static int mkdirs_rel(int root_fd, const char *rel, int *leaf_dir_fd, const char **leaf_name) {
  int cur = openat(root_fd, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (cur < 0) return 0;
  const char *p = rel;
  for (;;) {
    const char *sl = strchr(p, '/');
    if (!sl) {
      *leaf_dir_fd = cur;
      *leaf_name = p;
      return 1;
    }
    size_t cl = (size_t)(sl - p);
    if (!cl || cl > 255) { close(cur); return 0; }
    char seg[256]; memcpy(seg, p, cl); seg[cl] = 0;
    mkdirat(cur, seg, 0755);
    int next = openat(cur, seg, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    close(cur);
    if (next < 0) return 0;
    cur = next;
    p = sl + 1;
  }
}

fo_arc_status fo_arc_extract_to_dir(const uint8_t *src, size_t src_len, const fo_arc_list *list,
                                    const char *dest_dir, fo_arc_overwrite_cb ow_cb,
                                    fo_arc_progress_cb prog_cb, void *cb_ctx,
                                    size_t *extracted_files, size_t *skipped_files) {
  if (extracted_files) *extracted_files = 0;
  if (skipped_files) *skipped_files = 0;
  if (!list || !dest_dir || dest_dir[0] != '/') return FO_ARC_ERR;
  int root_fd = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (root_fd < 0) return FO_ARC_ERR;
  const char *part = dest_dir + 1;
  while (*part) {
    const char *slash = strchr(part, '/');
    size_t n = slash ? (size_t)(slash - part) : strlen(part);
    if (!n || n > 255 || (n == 1 && *part == '.') || (n == 2 && !memcmp(part, "..", 2))) {
      close(root_fd); return FO_ARC_UNSAFE_PATH;
    }
    char component[256];
    memcpy(component, part, n); component[n] = 0;
    if (!slash && mkdirat(root_fd, component, 0755) && errno != EEXIST) {
      int err = errno; close(root_fd); return err == ENOSPC ? FO_ARC_ENOSPC : FO_ARC_ERR;
    }
    int next = openat(root_fd, component, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    close(root_fd);
    if (next < 0) return FO_ARC_UNSAFE_PATH;
    root_fd = next;
    if (!slash) break;
    part = slash + 1;
  }

  uint64_t written_total = 0;
  fo_arc_status final_st = FO_ARC_OK;

  for (size_t i = 0; i < list->count; ++i) {
    if (prog_cb && prog_cb(i, list->count, cb_ctx)) { final_st = FO_ARC_CANCELED; break; }
    const fo_arc_entry *e = &list->items[i];
    char clean[1024];
    if (!fo_arc_safe_path(e->path, clean, sizeof clean)) { final_st = FO_ARC_UNSAFE_PATH; break; }
    if (e->is_link) { if (skipped_files) (*skipped_files)++; continue; } // never extract symlinks

    int dfd = -1; const char *leaf = 0;
    if (!mkdirs_rel(root_fd, clean, &dfd, &leaf)) { final_st = FO_ARC_ERR; break; }
    if (e->is_dir) {
      mkdirat(dfd, leaf, e->mode);
      close(dfd);
      continue;
    }
    if (e->size > ARC_MAX_EXTRACT_TOTAL - written_total) { close(dfd); final_st = FO_ARC_TOO_LARGE; break; }

    char tmp[48];
    const char *target = leaf;
    int fd = openat(dfd, leaf, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, e->mode);
    if (fd < 0 && errno == EEXIST) {
      int dec = ow_cb ? ow_cb(clean, cb_ctx) : 0;
      if (dec < 0) { close(dfd); final_st = FO_ARC_CANCELED; break; }
      if (dec == 0) { close(dfd); if (skipped_files) (*skipped_files)++; continue; }
      // Keep the existing file until its replacement is complete.
      snprintf(tmp, sizeof tmp, ".fo-arc-%08x%08x", arc4random(), arc4random());
      target = tmp;
      fd = openat(dfd, target, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    }
    if (fd < 0) {
      int er = errno; close(dfd);
      final_st = (er == ENOSPC) ? FO_ARC_ENOSPC : FO_ARC_ERR;
      break;
    }
    uint8_t *data = 0; size_t dlen = 0;
    fo_arc_status es = fo_arc_extract_entry(src, src_len, list, i, 32 * FO_MB, &data, &dlen);
    if (es == FO_ARC_OK && dlen > ARC_MAX_EXTRACT_TOTAL - written_total) { free(data); es = FO_ARC_TOO_LARGE; }
    if (es != FO_ARC_OK) {
      close(fd); unlinkat(dfd, target, 0); close(dfd);
      final_st = es; break;
    }
    size_t off = 0; int werr = 0;
    while (off < dlen) {
      long w = write(fd, data + off, dlen - off);
      if (w <= 0) { werr = w < 0 ? errno : -1; break; }
      off += (size_t)w;
    }
    if (!werr && (fchmod(fd, e->mode & 0777) || (target == tmp && fsync(fd)))) werr = errno;
    if (close(fd) && !werr) werr = errno;
    free(data);
    if (!werr && target == tmp && renameat(dfd, tmp, dfd, leaf)) werr = errno;
    if (werr) {
      unlinkat(dfd, target, 0); close(dfd);
      final_st = (werr == ENOSPC) ? FO_ARC_ENOSPC : FO_ARC_ERR;
      break;
    }
    close(dfd);
    written_total += dlen;
    if (extracted_files) (*extracted_files)++;
  }
  close(root_fd);
  return final_st;
}

static void arc_put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

// Replace a regular member, keeping sibling payloads and metadata byte-for-byte.
uint8_t *fo_arc_replace(const uint8_t *src, size_t len, const fo_arc_list *list, size_t index,
                        const uint8_t *data, size_t size, size_t *result) {
  if (!src || !data || !result || !list || list->owned_buf || index >= list->count ||
      size > 2 * FO_MB || len > 16 * FO_MB) return 0;
  const fo_arc_entry *e = &list->items[index];
  if (e->is_dir || e->is_link || e->offset >= len || e->size > 2 * FO_MB) return 0;
  size_t off = e->offset;
  if (list->fmt == FO_ARC_TAR) {
    if (off < 512 || off % 512 || len % 512 || !tar_checksum_ok(src + off - 512)) return 0;
    const uint8_t *h = src + off - 512;
    if (h[156] != 0 && h[156] != '0') return 0;
    size_t old = (e->size + 511) & ~(size_t)511, padded = (size + 511) & ~(size_t)511;
    if (old > len - off) return 0;
    *result = len - old + padded;
    uint8_t *out = calloc(1, *result);
    if (!out) return 0;
    memcpy(out, src, off);
    memcpy(out + off, data, size);
    memcpy(out + off + padded, src + off + old, len - off - old);
    uint8_t *header = out + off - 512;
    snprintf((char *)header + 124, 12, "%011lo", (unsigned long)size);
    memset(header + 148, ' ', 8);
    unsigned sum = 0;
    for (int j = 0; j < 512; ++j) sum += header[j];
    snprintf((char *)header + 148, 7, "%06o", sum);
    return out;
  }
  if ((list->fmt != FO_ARC_ZIP && list->fmt != FO_ARC_IPA) || len - off < 30 ||
      memcmp(src + off, "PK\x03\x04", 4) || (fo_le16(src + off + 6) & 9)) return 0;
  size_t pos = off + 30 + fo_le16(src + off + 26) + fo_le16(src + off + 28);
  size_t end = len - 22;
  while (memcmp(src + end, "PK\x05\x06", 4) || end + 22 + fo_le16(src + end + 20) != len) {
    if (!end || len - end > 65557) return 0;
    --end;
  }
  size_t cd = fo_le32(src + end + 16), entries = fo_le16(src + end + 10);
  if (fo_le32(src + end + 4) || cd > end || fo_le32(src + end + 12) != end - cd ||
      pos > cd || e->csize > cd - pos || e->csize != fo_le32(src + off + 18)) return 0;
  size_t old = e->csize, total = len - old + size;
  uint8_t *out = malloc(total);
  if (!out) return 0;
  memcpy(out, src, pos);
  memcpy(out + pos, data, size);
  memcpy(out + pos + size, src + pos + old, len - pos - old);
  uint32_t crc = arc_crc(data, size);
  out[off+8] = out[off+9] = 0;
  arc_put32(out + off + 14, crc);
  arc_put32(out + off + 18, size);
  arc_put32(out + off + 22, size);
  size_t cursor = cd;
  int replaced = 0;
  for (size_t j = 0; j < entries; ++j) {
    if (end - cursor < 46 || memcmp(src + cursor, "PK\x01\x02", 4)) goto reject;
    const uint8_t *record = src + cursor;
    size_t step = 46 + fo_le16(record + 28) + fo_le16(record + 30) + fo_le16(record + 32);
    if (step > end - cursor) goto reject;
    uint8_t *patched = out + (cursor - old + size);
    size_t at = fo_le32(record + 42);
    if (at >= cd) goto reject;
    if (at == off) {
      if (replaced || (fo_le16(record + 8) & 9)) goto reject;
      patched[10] = patched[11] = 0;
      arc_put32(patched + 16, crc);
      arc_put32(patched + 20, size);
      arc_put32(patched + 24, size);
      replaced = 1;
    } else if (at > off) {
      if (at < pos + old) goto reject;
      arc_put32(patched + 42, at - old + size);
    }
    cursor += step;
  }
  if (!replaced || cursor != end) goto reject;
  arc_put32(out + (end - old + size) + 16, cd - old + size);
  *result = total;
  return out;
reject:
  free(out);
  return 0;
}
