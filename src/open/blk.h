// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Arm64e-signed C blocks and minimal Obj-C runtime helpers for iDroidFileOpen (no -fblocks required).
#pragma once
#import <Foundation/Foundation.h>
#include "../c.h"

struct fo_blk {
  void *isa;
  int flags, reserved;
  void *run;
  void *desc;
  void *ctx;
  long tag;
};

static inline void fo_fill_blk(struct fo_blk *b, void *fn, void *ctx, long tag) {
  static struct { unsigned long reserved, size; } d = { 0, sizeof(struct fo_blk) };
  b->isa = dlsym((void *)-2, "_NSConcreteGlobalBlock");
  b->flags = 1 << 28; // BLOCK_IS_GLOBAL: _Block_copy is a no-op
  b->reserved = 0;
  b->desc = &d;
  b->ctx = ctx;
  b->tag = tag;
  void *p = fn;
  PAC("pacia %0, %1" : "+r"(p) : "r"(&b->run));
  b->run = p;
}

static inline id fo_call_blk1(id blk, id arg) {
  void *p = ((struct fo_blk *)blk)->run;
  PAC("xpaci %0" : "+r"(p));
  return ((id (*)(id, id))p)(blk, arg);
}

// Ring pool of global-style blocks for UI actions and alerts (never frees while viewer is alive).
#define FO_BLK_POOL 1024
static struct fo_blk fo_bpool[FO_BLK_POOL];
static unsigned fo_bidx;

static inline struct fo_blk *fo_blk_make(void *fn, void *ctx, long tag) {
  struct fo_blk *b = &fo_bpool[__sync_fetch_and_add(&fo_bidx, 1) & (FO_BLK_POOL - 1)];
  fo_fill_blk(b, fn, ctx, tag);
  return b;
}
