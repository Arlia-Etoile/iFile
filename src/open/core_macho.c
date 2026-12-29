// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "core_macho.h"

static uint32_t rd32(const uint8_t *p, int swap) { return swap ? fo_be32(p) : fo_le32(p); }

static const char *arch_name(uint32_t cpu, uint32_t sub) {
  uint32_t sm = sub & 0x00ffffffu;
  if (cpu == 0x0100000cu) return sm == 2 ? "arm64e" : "arm64";
  if (cpu == 0x0200000cu) return "arm64_32";
  if (cpu == 12u) return sm == 9 ? "armv7" : sm == 11 ? "armv7s" : "arm";
  if (cpu == 0x01000007u) return "x86_64";
  if (cpu == 7u) return "i386";
  return "unknown";
}

static const char *filetype_name(uint32_t ft) {
  switch (ft) {
    case 1: return "MH_OBJECT";
    case 2: return "MH_EXECUTE";
    case 6: return "MH_DYLIB";
    case 7: return "MH_DYLINKER";
    case 8: return "MH_BUNDLE";
    case 10: return "MH_DSYM";
    case 11: return "MH_KEXT_BUNDLE";
    default: return "MH_OTHER";
  }
}

static const char *platform_name(uint32_t p) {
  switch (p) {
    case 1: return "macOS";
    case 2: return "iOS";
    case 3: return "tvOS";
    case 4: return "watchOS";
    case 7: return "iOS Simulator";
    case 11: return "visionOS";
    default: return "Platform";
  }
}

static void parse_codesig(const uint8_t *base, size_t len, uint32_t off, uint32_t sz, fo_buf *out, fo_buf *ent) {
  size_t end = 0;
  if (fo_add_ov(off, sz, &end) || end > len || sz < 12) return;
  const uint8_t *cs = base + off;
  if (fo_be32(cs) != 0xfade0cc0u) return; // CSMAGIC_EMBEDDED_SIGNATURE
  uint32_t count = fo_be32(cs + 8);
  if (count > 64 || (size_t)count * 8 > sz - 12) return;
  fo_buf_puts(out, "\n[Code Signature]\n");
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t btype = fo_be32(cs + 12 + i * 8);
    uint32_t boff = fo_be32(cs + 16 + i * 8);
    if (boff > sz || sz - boff < 8) continue;
    const uint8_t *blob = cs + boff;
    uint32_t bmag = fo_be32(blob);
    uint32_t blen = fo_be32(blob + 4);
    if (blen < 8 || blen > sz - boff) continue;
    if (bmag == 0xfade0c02u && blen >= 44) { // CodeDirectory
      uint32_t ver = fo_be32(blob + 8);
      uint32_t flags = fo_be32(blob + 12);
      uint32_t ident_off = fo_be32(blob + 20);
      fo_buf_printf(out, "  CodeDirectory v0x%x flags=0x%x%s%s\n", ver, flags,
                    (flags & 0x2u) ? " (adhoc)" : "",
                    (flags & 0x10000u) ? " (hardened)" : "");
      if (ident_off >= 44 && ident_off < blen) {
        size_t ml = blen - ident_off;
        if (ml > 256) ml = 256;
        size_t n = 0;
        while (n < ml && blob[ident_off + n]) n++;
        if (n) { fo_buf_puts(out, "  Identifier: "); fo_buf_put(out, blob + ident_off, n); fo_buf_putc(out, '\n'); }
      }
      if (ver >= 0x20200u && blen >= 52) {
        uint32_t team_off = fo_be32(blob + 48);
        if (team_off >= 52 && team_off < blen) {
          size_t ml = blen - team_off; if (ml > 64) ml = 64;
          size_t n = 0; while (n < ml && blob[team_off + n]) n++;
          if (n) { fo_buf_puts(out, "  Team ID: "); fo_buf_put(out, blob + team_off, n); fo_buf_putc(out, '\n'); }
        }
      }
    } else if (bmag == 0xfade7171u && blen > 8) { // XML Entitlements
      size_t el = blen - 8;
      if (el > 256 * 1024) el = 256 * 1024;
      fo_buf_printf(out, "  Embedded Entitlements (XML, %zu bytes)\n", el);
      if (ent) fo_buf_put(ent, blob + 8, el);
    } else if (bmag == 0xfade7172u) {
      fo_buf_printf(out, "  DER Entitlements (%u bytes)\n", blen - 8);
    } else if (btype == 0x10000u) {
      fo_buf_printf(out, "  CMS Signature Blob (%u bytes)\n", blen - 8);
    }
  }
}

static int parse_thin(const uint8_t *b, size_t n, fo_buf *out, fo_buf *ent) {
  if (n < 28) return 0;
  uint32_t m = fo_be32(b);
  int is64 = 0, swap = 0;
  if (m == 0xcffaedfeu) { is64 = 1; swap = 0; }      // MH_MAGIC_64 LE
  else if (m == 0xfeedfacfu) { is64 = 1; swap = 1; } // MH_MAGIC_64 BE
  else if (m == 0xcefaedfeu) { is64 = 0; swap = 0; } // MH_MAGIC LE
  else if (m == 0xfeedfaceu) { is64 = 0; swap = 1; } // MH_MAGIC BE
  else return 0;

  size_t hsz = is64 ? 32 : 28;
  if (n < hsz) return 0;
  uint32_t cpu = rd32(b + 4, swap);
  uint32_t sub = rd32(b + 8, swap);
  uint32_t ft = rd32(b + 12, swap);
  uint32_t ncmds = rd32(b + 16, swap);
  uint32_t sizeofcmds = rd32(b + 20, swap);
  uint32_t flags = rd32(b + 24, swap);
  if (ncmds > 4096 || sizeofcmds > n - hsz) return 0;

  fo_buf_printf(out, "Architecture: %s (cpu=0x%x sub=0x%x)\n", arch_name(cpu, sub), cpu, sub);
  fo_buf_printf(out, "Type: %s  Flags: 0x%x%s\n", filetype_name(ft), flags, (flags & 0x200000u) ? " (PIE)" : "");

  size_t pos = hsz, end = hsz + sizeofcmds;
  int dylibs_hdr = 0;
  uint32_t cs_off = 0, cs_sz = 0;

  for (uint32_t i = 0; i < ncmds && pos + 8 <= end; ++i) {
    uint32_t cmd = rd32(b + pos, swap);
    uint32_t cmdsize = rd32(b + pos + 4, swap);
    if (cmdsize < 8 || (cmdsize & 3) || cmdsize > end - pos) break;
    if (cmd == 0x1bu && cmdsize >= 24) { // LC_UUID
      const uint8_t *u = b + pos + 8;
      fo_buf_printf(out, "UUID: %02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X\n",
                    u[0], u[1], u[2], u[3], u[4], u[5], u[6], u[7],
                    u[8], u[9], u[10], u[11], u[12], u[13], u[14], u[15]);
    } else if (cmd == 0x32u && cmdsize >= 24) { // LC_BUILD_VERSION
      uint32_t plat = rd32(b + pos + 8, swap);
      uint32_t minos = rd32(b + pos + 12, swap);
      uint32_t sdk = rd32(b + pos + 16, swap);
      fo_buf_printf(out, "Build: %s minOS %u.%u.%u  SDK %u.%u.%u\n", platform_name(plat),
                    minos >> 16, (minos >> 8) & 255, minos & 255,
                    sdk >> 16, (sdk >> 8) & 255, sdk & 255);
    } else if ((cmd == 0x0cu || cmd == 0x0du || cmd == 0x80000018u || cmd == 0x8000001fu || cmd == 0x8000001cu) && cmdsize >= 12) {
      uint32_t soff = rd32(b + pos + 8, swap);
      if (soff >= 12 && soff < cmdsize) {
        size_t ml = cmdsize - soff;
        if (ml > 512) ml = 512;
        size_t sl = 0;
        while (sl < ml && b[pos + soff + sl]) sl++;
        if (!dylibs_hdr) { fo_buf_puts(out, "\n[Libraries & Paths]\n"); dylibs_hdr = 1; }
        const char *tag = cmd == 0x0du ? "ID" : cmd == 0x80000018u ? "WEAK" : cmd == 0x8000001fu ? "REEXPORT" : cmd == 0x8000001cu ? "RPATH" : "LOAD";
        fo_buf_printf(out, "  %-8s ", tag);
        fo_buf_put(out, b + pos + soff, sl);
        fo_buf_putc(out, '\n');
      }
    } else if (cmd == 0x1du && cmdsize >= 16) { // LC_CODE_SIGNATURE
      cs_off = rd32(b + pos + 8, swap);
      cs_sz = rd32(b + pos + 12, swap);
    }
    pos += cmdsize;
  }

  if (cs_off && cs_sz) parse_codesig(b, n, cs_off, cs_sz, out, ent);
  return 1;
}

int fo_macho_summary(const uint8_t *buf, size_t len, fo_buf *out, fo_buf *entitlements_out) {
  if (!buf || len < 28 || !out) return 0;
  uint32_t m = fo_be32(buf);
  if (m == 0xcafebabeu || m == 0xbebafecau) {
    uint32_t narch = (m == 0xcafebabeu) ? fo_be32(buf + 4) : fo_le32(buf + 4);
    if (narch < 1 || narch > 32 || (size_t)narch * 20 > len - 8) return 0;
    fo_buf_printf(out, "Universal Mach-O (%u slices)\n", narch);
    int parsed = 0;
    for (uint32_t i = 0; i < narch; ++i) {
      const uint8_t *fa = buf + 8 + i * 20;
      uint32_t cpu = fo_be32(fa), sub = fo_be32(fa + 4), off = fo_be32(fa + 8), sz = fo_be32(fa + 12);
      size_t end = 0;
      fo_buf_printf(out, "\n--- Slice %u: %s (offset 0x%x, size %u) ---\n", i + 1, arch_name(cpu, sub), off, sz);
      if (!fo_add_ov(off, sz, &end) && end <= len && sz >= 28) {
        if (parse_thin(buf + off, sz, out, parsed ? 0 : entitlements_out)) parsed++;
      }
    }
    return parsed > 0;
  }
  return parse_thin(buf, len, out, entitlements_out);
}

int fo_macho_strings(const uint8_t *buf, size_t len, size_t min_len, size_t max_strings, fo_buf *out) {
  if (!buf || !out) return 0;
  if (min_len < 4) min_len = 5;
  if (!max_strings || max_strings > 5000) max_strings = 2000;
  size_t lim = len > 4 * FO_MB ? 4 * FO_MB : len;
  size_t found = 0, i = 0;
  while (i < lim && found < max_strings && !out->truncated && !out->oom) {
    size_t s = i;
    while (i < lim && buf[i] >= 0x20 && buf[i] < 0x7f) i++;
    size_t sl = i - s;
    if (sl >= min_len) {
      if (sl > 256) sl = 256;
      if (!fo_buf_put(out, buf + s, sl) || !fo_buf_putc(out, '\n')) break;
      found++;
    }
    if (i < lim) i++;
  }
  if (!out->data) fo_buf_put(out, "", 0);
  return 1;
}
