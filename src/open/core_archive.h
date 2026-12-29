// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Pure-C archive & package (.zip, .ipa, .tar[.gz/.bz2/.xz], .deb) parser, path validator, and safe extractor.
#pragma once
#include "core_base.h"

typedef enum {
  FO_ARC_UNKNOWN = 0,
  FO_ARC_ZIP = 1,
  FO_ARC_IPA = 2,
  FO_ARC_TAR = 3,
  FO_ARC_GZIP = 4,
  FO_ARC_BZIP2 = 5,
  FO_ARC_XZ = 6,
  FO_ARC_ZSTD = 7,
  FO_ARC_DEB = 8,
  FO_ARC_AR = 9,
  FO_ARC_7Z = 10,
  FO_ARC_RAR = 11
} fo_arc_fmt;

typedef enum {
  FO_ARC_OK = 0,
  FO_ARC_ERR = 1,
  FO_ARC_UNSUPPORTED = 2,
  FO_ARC_TOO_LARGE = 3,
  FO_ARC_UNSAFE_PATH = 4,
  FO_ARC_CANCELED = 5,
  FO_ARC_ENOSPC = 6
} fo_arc_status;

typedef struct {
  char *path;       // sanitized relative path
  uint64_t size;    // uncompressed size
  uint64_t csize;   // compressed size (0 for tar)
  uint64_t offset;  // local header offset (zip) or payload offset (tar/ar)
  uint32_t crc;     // zip CRC-32
  uint16_t method;  // zip compression method (0=store, 8=deflate)
  uint16_t mode;    // sanitized POSIX mode (mode & 0777)
  uint8_t is_dir;
  uint8_t is_link;
} fo_arc_entry;

typedef struct {
  fo_arc_fmt fmt;
  fo_arc_entry *items;
  size_t count;
  uint64_t total_size;
  int truncated;
  // Optional decoded container buffer (e.g., decompressed tar for .tar.gz / deb data.tar)
  uint8_t *owned_buf;
  size_t owned_len;
  // Package metadata (for .deb control or .ipa summary)
  char *pkg_meta;
  // For .deb: extracted control scripts (name + text)
  char **script_names;
  char **script_texts;
  size_t script_count;
} fo_arc_list;

// Sanitizes a relative archive path: strips leading ./ and trailing /, rejects /, .., \, NUL, ctrl, depth > 32.
int fo_arc_safe_path(const char *raw, char *clean, size_t cap);

// Strips setuid/setgid/sticky bits.
static inline uint16_t fo_arc_safe_mode(uint32_t m, int is_dir) {
  uint16_t r = (uint16_t)(m & 0777u);
  if (!r) r = is_dir ? 0755 : 0644;
  return r;
}

// Identifies archive format by magic first, extension secondary.
fo_arc_fmt fo_arc_detect(const uint8_t *buf, size_t len, const char *ext);

// Parses archive/package from an in-memory buffer (bounded; <= 64 MB recommended).
fo_arc_status fo_arc_parse(const uint8_t *buf, size_t len, const char *ext, fo_arc_list *out);
void fo_arc_free(fo_arc_list *list);

// Extracts a single entry into a bounded memory buffer (max_bytes <= 8 MB).
fo_arc_status fo_arc_extract_entry(const uint8_t *src, size_t src_len, const fo_arc_list *list,
                                   size_t index, size_t max_bytes, uint8_t **out_buf, size_t *out_len);

// Safe decompression helper for gz / bz2 / xz streams (uses system libz / libbz2 / liblzma / libcompression via dlopen).
fo_arc_status fo_arc_decompress(fo_arc_fmt fmt, const uint8_t *in, size_t in_len,
                                size_t max_out, uint8_t **out, size_t *out_len);

// Safe filesystem extraction using openat(O_NOFOLLOW), rejecting links/escapes, honoring overwrite & cancel callbacks.
typedef int (*fo_arc_overwrite_cb)(const char *relpath, void *ctx); // returns 1=overwrite, 0=skip, -1=cancel
typedef int (*fo_arc_progress_cb)(size_t done, size_t total, void *ctx); // returns nonzero to cancel

fo_arc_status fo_arc_extract_to_dir(const uint8_t *src, size_t src_len, const fo_arc_list *list,
                                    const char *dest_dir, fo_arc_overwrite_cb ow_cb,
                                    fo_arc_progress_cb prog_cb, void *cb_ctx,
                                    size_t *extracted_files, size_t *skipped_files);

uint8_t *fo_arc_replace(const uint8_t *, size_t, const fo_arc_list *, size_t,
                        const uint8_t *, size_t, size_t *);
