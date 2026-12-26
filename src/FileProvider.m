// SPDX-License-Identifier: GPL-3.0-or-later
// fileproviderd ends itself when an extension reports another persona than its own (internal error 18). iDroid has the one user only, yet the Photos
// extension reports it at each start: the daemon went down within a second of every launch, launchd waits 10 s before the next, and the Files app stood still.
#include "c.h"
#pragma clang diagnostic error "-Wimplicit-function-declaration"
static signed char (*o_is)(id, SEL, long); static signed char h_is(id me, SEL c, long code) { return code == 18 ? 0 : o_is(me, c, code); }
static void start(void *x) { Method m = class_getInstanceMethod(objc_getClass("NSError"), sel_registerName("fp_isFileProviderInternalError:")); if (m) o_is = (void *)method_setImplementation(m, (IMP)h_is); }
__attribute__((constructor)) static void init(void) { start(0); }
