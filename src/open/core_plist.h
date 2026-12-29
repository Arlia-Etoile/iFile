// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Bounded Property List validation (bplist00 with cycle detection, XML, OpenStep/.strings, .mobileprovision CMS).
#pragma once
#include "core_base.h"

enum {
  FO_PL_INVALID = 0,
  FO_PL_BPLIST = 1,
  FO_PL_XML = 2,
  FO_PL_OPENSTEP = 3,
  FO_PL_PROVISION = 4
};

// Returns FO_PL_* if bounded & safe to pass to NSPropertyListSerialization, else FO_PL_INVALID.
int fo_plist_bounded(const uint8_t *p, size_t n);

// Extracts the embedded XML plist from a CMS/PKCS#7 .mobileprovision blob and validates it.
int fo_provision_extract(const uint8_t *p, size_t n, size_t *out_off, size_t *out_len);
