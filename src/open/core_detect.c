// SPDX-License-Identifier: GPL-3.0-or-later
#include "core_detect.h"
#include "core_text.h"

static int has_magic(const uint8_t *h, size_t n, const void *m, size_t ml) {
  return n >= ml && !memcmp(h, m, ml);
}

static int is_office_ext(const char *ext) {
  return fo_ieq(ext, "docx") || fo_ieq(ext, "xlsx") || fo_ieq(ext, "pptx") ||
         fo_ieq(ext, "doc") || fo_ieq(ext, "xls") || fo_ieq(ext, "ppt") ||
         fo_ieq(ext, "pages") || fo_ieq(ext, "numbers") || fo_ieq(ext, "key") ||
         fo_ieq(ext, "rtf") || fo_ieq(ext, "rtfd") || fo_ieq(ext, "epub");
}

static int is_preview_media_ext(const char *ext) {
  static const char *const exts[] = {
    "png", "jpg", "jpeg", "gif", "webp", "heic", "heif", "avif", "bmp", "tif", "tiff", "ico", "svg",
    "pdf", "mp3", "m4a", "aac", "wav", "flac", "ogg", "opus", "caf", "aiff", "mp4", "mov", "m4v", "mkv", "webm", "avi",
    "html", "htm", "xhtml", "webarchive", "usdz", "vcf", "ics"
  };
  for (unsigned i = 0; i < sizeof exts / sizeof *exts; ++i)
    if (fo_ieq(ext, exts[i])) return 1;
  return is_office_ext(ext);
}

static int is_ftyp_media(const uint8_t *h, size_t n) {
  if (n < 12 || memcmp(h + 4, "ftyp", 4)) return 0;
  static const char *const brands[] = {
    "heic", "heix", "hevc", "hevx", "mif1", "msf1", "avif", "avis",
    "isom", "iso2", "mp41", "mp42", "M4A ", "M4V ", "M4B ", "qt  ", "3gp4", "3gp5"
  };
  for (unsigned i = 0; i < sizeof brands / sizeof *brands; ++i)
    if (!memcmp(h + 8, brands[i], 4)) return 1;
  return 0;
}

int fo_is_preview_native(const uint8_t *h, size_t n, const char *ext) {
  if (h && n >= 4) {
    if (has_magic(h, n, "\x89PNG\r\n\x1a\n", 8)) return 1;
    if (has_magic(h, n, "\xff\xd8\xff", 3)) return 1;
    if (has_magic(h, n, "GIF87a", 6) || has_magic(h, n, "GIF89a", 6)) return 1;
    if (has_magic(h, n, "%PDF-", 5)) return 1;
    if (n >= 12 && !memcmp(h, "RIFF", 4) &&
        (!memcmp(h + 8, "WEBP", 4) || !memcmp(h + 8, "WAVE", 4) || !memcmp(h + 8, "AVI ", 4))) return 1;
    if (has_magic(h, n, "II*\0", 4) || has_magic(h, n, "MM\0*", 4)) return 1;
    if (is_ftyp_media(h, n)) return 1;
    if (has_magic(h, n, "ID3", 3) || has_magic(h, n, "fLaC", 4) || has_magic(h, n, "OggS", 4)) return 1;
    if (has_magic(h, n, "\x1a\x45\xdf\xa3", 4)) return 1; // Matroska/WebM
    if (has_magic(h, n, "BM", 2) && n >= 14 && fo_le32(h + 10) < 1024 && fo_ieq(ext, "bmp")) return 1;
    if (has_magic(h, n, "PK\x03\x04", 4) && is_office_ext(ext)) return 1;
    if (has_magic(h, n, "\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1", 8) && is_office_ext(ext)) return 1;
    if (has_magic(h, n, "{\\rtf", 5)) return 1;
  }
  // HTML rendered cleanly by QuickLook on iOS 26
  if (fo_ieq(ext, "html") || fo_ieq(ext, "htm") || fo_ieq(ext, "xhtml")) return 1;
  if (is_preview_media_ext(ext)) return 1;
  return 0;
}

static int is_macho_magic(const uint8_t *h, size_t n) {
  if (n < 4) return 0;
  uint32_t m = fo_be32(h);
  if (m == 0xfeedfaceu || m == 0xcefaedfeu || m == 0xfeedfacfu || m == 0xcffaedfeu) return 1;
  if (m == 0xcafebabeu || m == 0xbebafecau) {
    // Distinguish Fat Mach-O from Java .class (Java class version >= 45 in bytes 6..7, while Mach-O nfat_arch is 1..32 in bytes 4..7)
    if (n < 8) return 0;
    uint32_t narch = (m == 0xcafebabeu) ? fo_be32(h + 4) : fo_le32(h + 4);
    if (narch >= 1 && narch <= 32) return 1;
  }
  return 0;
}

static int is_font_magic(const uint8_t *h, size_t n, const char *ext) {
  if (n >= 12 && !memcmp(h, "\x00\x01\x00\x00", 4)) {
    uint16_t nt = fo_be16(h + 4);
    uint16_t sr = fo_be16(h + 6);
    // SFNT searchRange is a power of 2 * 16 and numTables in 1..256
    if (nt >= 1 && nt <= 256 && sr >= 16 && (sr & (sr - 1)) == 0) return 1;
  }
  if (has_magic(h, n, "OTTO", 4) || has_magic(h, n, "ttcf", 4) || has_magic(h, n, "true", 4)) return 1;
  if ((fo_ieq(ext, "ttf") || fo_ieq(ext, "otf") || fo_ieq(ext, "ttc")) && n >= 4) return 1;
  return 0;
}

static int is_tar_header(const uint8_t *h, size_t n) {
  if (n < 263) return 0;
  return !memcmp(h + 257, "ustar", 5);
}

static int mem_find_lit(const uint8_t *h, size_t n, const char *lit) {
  size_t m = strlen(lit);
  if (!m || m > n) return 0;
  for (size_t i = 0; i <= n - m; ++i)
    if (!memcmp(h + i, lit, m)) return 1;
  return 0;
}

static size_t skip_ws_bom(const uint8_t *h, size_t n) {
  size_t i = (n >= 3 && !memcmp(h, "\xef\xbb\xbf", 3)) ? 3 : 0;
  while (i < n && (h[i] == ' ' || h[i] == '\t' || h[i] == '\r' || h[i] == '\n')) ++i;
  return i;
}

fo_kind fo_detect(const uint8_t *h, size_t n, const char *ext) {
  int md = fo_ieq(ext, "md") || fo_ieq(ext, "markdown") || fo_ieq(ext, "mdown") || fo_ieq(ext, "mkd");
  if (!h || !n) {
    if (md) return FO_MD;
    if (fo_ieq(ext, "plist") || fo_ieq(ext, "strings")) return FO_PLIST;
    if (fo_ieq(ext, "json")) return FO_JSON;
    if (fo_ieq(ext, "xml")) return FO_XML;
    if (fo_ieq(ext, "log")) return FO_LOG;
    return FO_TEXT;
  }

  // 1. High-confidence binary magics
  if (has_magic(h, n, "bplist00", 8)) return FO_PLIST;
  if (has_magic(h, n, "SQLite format 3\0", 16)) return FO_SQLITE;
  if (is_macho_magic(h, n)) return FO_MACHO;

  if (has_magic(h, n, "!<arch>\n", 8)) {
    if (fo_ieq(ext, "deb") || mem_find_lit(h, n < 256 ? n : 256, "debian-binary")) return FO_PKG;
    return FO_ARCHIVE;
  }
  if (has_magic(h, n, "PK\x03\x04", 4) || has_magic(h, n, "PK\x05\x06", 4)) {
    if (fo_ieq(ext, "ipa")) return FO_PKG;
    if (is_office_ext(ext)) return FO_NONE;
    return FO_ARCHIVE;
  }
  if (has_magic(h, n, "\x1f\x8b", 2) ||
      (n >= 4 && !memcmp(h, "BZh", 3) && h[3] >= '1' && h[3] <= '9') ||
      has_magic(h, n, "\xfd""7zXZ\x00", 6) ||
      has_magic(h, n, "\x28\xb5\x2f\xfd", 4) ||
      has_magic(h, n, "7z\xbc\xaf\x27\x1c", 6) ||
      has_magic(h, n, "Rar!\x1a\x07", 6) ||
      is_tar_header(h, n))
    return FO_ARCHIVE;

  if (is_font_magic(h, n, ext)) return FO_FONT;

  // CMS .mobileprovision (ASN.1 DER SEQUENCE with embedded XML plist)
  if (h[0] == 0x30 && (fo_ieq(ext, "mobileprovision") ||
      (mem_find_lit(h, n, "<?xml") && mem_find_lit(h, n, "<plist"))))
    return FO_PLIST;

  // 2. Preview-native media/PDF/Office/HTML
  if (fo_is_preview_native(h, n, ext)) return FO_NONE;

  // 3. Text-based structured formats (content first!)
  int bom = 0;
  if (fo_ieq(ext, "bin") && !(n >= 2 && ((h[0] == 255 && h[1] == 254) || (h[0] == 254 && h[1] == 255)))) return FO_HEX;
  int enc = fo_text_encoding(h, n, &bom);
  if (md && (enc != FO_ENC_BIN || (n >= 4096 && fo_text_encoding(h, n - 1, &bom) != FO_ENC_BIN))) return FO_MD;
  if (enc != FO_ENC_BIN) {
    size_t i = skip_ws_bom(h, n);
    if (enc == FO_ENC_UTF8 && i < n) {
      if (h[i] == '<') {
        if (mem_find_lit(h + i, n - i, "<plist") || mem_find_lit(h + i, n - i, "<!DOCTYPE plist"))
          return FO_PLIST;
        if (fo_ieq(ext, "html") || fo_ieq(ext, "htm")) return FO_NONE;
        if (fo_ieq(ext, "xml") || fo_ieq(ext, "xsd") || fo_ieq(ext, "xsl") ||
            fo_ieq(ext, "entitlements") || fo_ieq(ext, "xib") || fo_ieq(ext, "storyboard") ||
            has_magic(h + i, n - i, "<?xml", 5))
          return FO_XML;
      }
      if ((h[i] == '{' || h[i] == '[') &&
          (fo_ieq(ext, "json") || fo_ieq(ext, "geojson") || fo_ieq(ext, "webmanifest") ||
           fo_ieq(ext, "har") || fo_ieq(ext, "arb") ||
           (i + 1 < n && (h[i] == '{' ? (h[i + 1] == '"' || h[i + 1] == '\n' || h[i + 1] == '\r' || h[i + 1] == ' ' || h[i + 1] == '}') : (h[i + 1] == '{' || h[i + 1] == '"' || h[i + 1] == '\n' || h[i + 1] == ']')) && mem_find_lit(h + i, n - i, "\":"))))
        return FO_JSON;
    }
    if (fo_ieq(ext, "plist") || fo_ieq(ext, "strings") || fo_ieq(ext, "stringsdict") ||
        fo_ieq(ext, "pbxproj") || fo_ieq(ext, "entitlements"))
      return FO_PLIST;
    if (fo_ieq(ext, "log") || fo_ieq(ext, "crash") || fo_ieq(ext, "ips") || fo_ieq(ext, "syslog"))
      return FO_LOG;
    return FO_TEXT;
  }

  return FO_HEX;
}

int fo_should_intercept_tap(const uint8_t *h, size_t n, const char *ext) {
  if (fo_is_preview_native(h, n, ext)) return 0;
  fo_kind k = fo_detect(h, n, ext);
  // Leave plain .txt / .csv / .zip to native Files tap (QuickLook/unarchive), intercept what Preview fails on!
  if (k == FO_NONE) return 0;
  if (k == FO_TEXT && (fo_ieq(ext, "txt") || fo_ieq(ext, "csv"))) return 0;
  if (k == FO_ARCHIVE && fo_ieq(ext, "zip")) return 0;
  return 1;
}
