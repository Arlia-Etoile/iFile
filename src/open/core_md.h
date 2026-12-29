// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include "core_base.h"
enum { MD_BODY, MD_H1, MD_H2, MD_H3, MD_QUOTE, MD_CODE, MD_RULE, MD_BOLD, MD_ITALIC,
       MD_INLINE, MD_LINK, MD_STRIKE, MD_TABLE, MD_MUTED };
typedef struct { size_t start, len; unsigned style; } fo_md_span;
typedef struct { fo_buf text; fo_md_span *spans; size_t count, capacity; } fo_md_doc;
int fo_md_parse(const char *, size_t, fo_md_doc *);
void fo_md_free(fo_md_doc *);
