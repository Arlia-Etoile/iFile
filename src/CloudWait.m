// SPDX-License-Identifier: GPL-3.0-or-later
// The Files app asks iCloud Drive's daemon (bird) for the account at its start, and waits for the answer without a limit. When bird cannot start,
// launchd holds each new try back longer, so Files stood on a black screen until the watchdog ended it after 20 s. Such a question gets a limit here;
// past it the answer is the one CloudDocs already gives when bird dies half way: "connection interrupted". While one question is still open, later
// ones get that answer at once, so an app does not wait again and again. Nothing is changed on disk or in bird.
#include "c.h"
#pragma clang diagnostic error "-Wimplicit-function-declaration"
typedef struct sem *sema; sema dispatch_semaphore_create(long); long dispatch_semaphore_wait(sema, uint64_t); long dispatch_semaphore_signal(sema);
void dispatch_release(void *); void *calloc(size_t, size_t); void free(void *); id objc_retain(id); void objc_release(id);
static void (*o_fwd)(id, SEL, id); static volatile int waiting; static double limit;
typedef struct { id me, call; SEL cmd; sema done; int state, users; } question; // state: 0 open, 1 answered, 2 given up

static void drop(question *q) {
  if (__sync_sub_and_fetch(&q->users, 1)) return;
  objc_release(q->me); objc_release(q->call); dispatch_release(q->done); free(q);
}
static void ask(void *x) {
  question *q = x; o_fwd(q->me, q->cmd, q->call);
  if (__sync_lock_test_and_set(&q->state, 1) == 2) __sync_fetch_and_sub(&waiting, 1);
  dispatch_semaphore_signal(q->done); drop(q);
}
static void fail(id me) {
  id domain = ((id (*)(Class, SEL, const char *))objc_msgSend)(objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), "NSCocoaErrorDomain");
  id error = ((id (*)(Class, SEL, id, long, id))objc_msgSend)(objc_getClass("NSError"), sel_registerName("errorWithDomain:code:userInfo:"), domain, 4097, 0);
  ((void (*)(id, SEL, id))objc_msgSend)(me, sel_registerName("setError:"), error);
}
static void h_fwd(id me, SEL cmd, id call) {
  if (waiting) { fail(me); return; }
  question *q = calloc(1, sizeof *q); if (!q) { fail(me); return; }
  // Copies the reply block, so that a late answer writes to memory that is still there.
  ((void (*)(id, SEL))objc_msgSend)(call, sel_registerName("retainArguments"));
  q->me = objc_retain(me); q->call = objc_retain(call); q->cmd = cmd; q->done = dispatch_semaphore_create(0); q->users = 2;
  dispatch_async_f(dispatch_get_global_queue(0x21, 0), q, ask);
  if (dispatch_semaphore_wait(q->done, dispatch_time(0, (int64_t)(limit * 1e9)))) {
    __sync_fetch_and_add(&waiting, 1);
    if (__sync_val_compare_and_swap(&q->state, 0, 2)) __sync_fetch_and_sub(&waiting, 1); // the answer came just now
    else fail(me);
  }
  drop(q);
}
__attribute__((constructor)) static void init(void) {
  // iDroid without its iCloud Drive support switched on: bird can never answer.
  limit = !access("/private/var/idroid", 0) && access("/private/var/idroid/fpfs", 0) ? 0.3 : 5;
  dlopen("/System/Library/PrivateFrameworks/CloudDocs.framework/CloudDocs", 1);
  Method m = class_getInstanceMethod(objc_getClass("BRXPCSyncProxy"), sel_registerName("forwardInvocation:"));
  if (m) o_fwd = (void *)method_setImplementation(m, (IMP)h_fwd);
}
