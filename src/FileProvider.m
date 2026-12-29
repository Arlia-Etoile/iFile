// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Two faults of fileproviderd on iDroid, which kept the Files app loading. On other devices this does nothing.
//
// It ends itself when an extension reports another persona than its own (internal error 18). iDroid has the one user only, yet the Photos
// extension reports it at each start: the daemon went down within a second of every launch, and launchd waits 10 s before the next.
//
// It sets up the volume of iCloud Drive's domain again as soon as that fails. iDroid's volume lacks an ability that this needs (error 19), so it
// tried ten times a second for ever and kept more than one processor core busy. The tries now wait, up to 30 s, and one that works ends the waiting.
#include "c.h"
#pragma clang diagnostic error "-Wimplicit-function-declaration"
int usleep(unsigned);
static signed char (*o_is)(id, SEL, long); static signed char h_is(id me, SEL c, long code) { return code == 18 ? 0 : o_is(me, c, code); }
static signed char (*o_set)(id, SEL, id, id *); static int failed;
static signed char h_set(id me, SEL c, id path, id *error) {
  int n = __atomic_load_n(&failed, __ATOMIC_RELAXED);
  if (n > 3) for (unsigned left = n > 11 ? 300 : 1u << (n - 3); left && __atomic_load_n(&failed, __ATOMIC_RELAXED); --left) usleep(100000);
  signed char ok = o_set(me, c, path, error);
  if (ok) __atomic_store_n(&failed, 0, __ATOMIC_RELAXED); else __atomic_add_fetch(&failed, 1, __ATOMIC_RELAXED);
  return ok;
}
static void *swap(const char *cls, const char *sel, void *to) { Method m = class_getInstanceMethod(objc_getClass(cls), sel_registerName(sel)); return m ? (void *)method_setImplementation(m, (IMP)to) : 0; }
__attribute__((constructor)) static void init(void) {
  if (access("/private/var/idroid", 0)) return;
  dlopen("/System/Library/PrivateFrameworks/FileProviderDaemon.framework/FileProviderDaemon", 1);
  o_is = swap("NSError", "fp_isFileProviderInternalError:", h_is); o_set = swap("FPFSVolume", "setupForPath:error:", h_set);
}
