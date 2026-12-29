// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Content-magic-first file format detection and iOS Preview passthrough classification.
#pragma once
#include "core_base.h"

typedef enum {
  FO_NONE = 0,     // Hand off to iOS Preview / QuickLook
  FO_TEXT = 1,     // Plain text / source / config viewer & editor
  FO_PLIST = 2,    // Property List (bplist / XML / OpenStep / .strings / .mobileprovision)
  FO_HEX = 3,      // Arbitrary binary hex viewer & editor
  FO_SQLITE = 4,   // SQLite browser
  FO_JSON = 5,     // JSON formatted view & text edit
  FO_XML = 6,      // XML formatted view & text edit
  FO_LOG = 7,      // Log tail viewer & text edit
  FO_ARCHIVE = 8,  // Archive browser & safe extractor (zip/tar/gz/bz2/xz/zst/7z/rar)
  FO_PKG = 9,      // Package inspector (.deb / .ipa, metadata + Share)
  FO_MACHO = 10,   // Mach-O binary inspector
  FO_FONT = 11,    // TTF / OTF / TTC font previewer
  FO_MD = 12
} fo_kind;

// Returns 1 if iOS Preview / QuickLook natively renders this file (images, PDF, audio/video, Office, HTML).
int fo_is_preview_native(const uint8_t *hdr, size_t len, const char *ext);

// Detects the best viewer by inspecting file header bytes first, using ext only as secondary hint.
fo_kind fo_detect(const uint8_t *hdr, size_t len, const char *ext);

// Returns 1 if tap-to-open should pass directly to our viewer (i.e., Preview cannot natively open it).
int fo_should_intercept_tap(const uint8_t *hdr, size_t len, const char *ext);
