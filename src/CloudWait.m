// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The Files app asks iCloud Drive's daemon (bird) for the account at its start, and waits for the answer without a limit. When bird cannot start,
// launchd holds each new try back longer, so Files stood on a black screen until the watchdog ended it after 20 s. Such a question gets a limit here;
// past it the answer is the one CloudDocs already gives when bird dies half way: "connection interrupted". While one question is still open, later
// ones get that answer at once, so an app does not wait again and again. Nothing is changed on disk or in bird.
//
// bird also learns of changes made on other devices only by a push. Where pushes don't arrive, a new file never shows up. So Files has bird look
// when it comes to the front and once a minute while it is there, with the request CloudDocs has for this.
#include "c.h"
#include <Foundation/Foundation.h>
#pragma clang diagnostic error "-Wimplicit-function-declaration"
typedef struct sem *sema; sema dispatch_semaphore_create(long); long dispatch_semaphore_wait(sema, uint64_t); long dispatch_semaphore_signal(sema);
void dispatch_release(void *); Method class_getClassMethod(Class, SEL); void *objc_autoreleasePoolPush(void); void objc_autoreleasePoolPop(void *); int strcmp(const char *, const char *); void *calloc(size_t, size_t); void free(void *); id objc_retain(id); void objc_release(id);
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
static SEL sync_;
static void h_fwd(id me, SEL cmd, id call) {
  // Only look() below asks this, away from the main thread. It may take as long as the network does and must not count as an open question.
  if (((SEL (*)(id, SEL))objc_msgSend)(call, sel_registerName("selector")) == sync_) { o_fwd(me, cmd, call); return; }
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
// The answer's block, with the type XPC wants to know. The answer itself is not needed: what came shows up in the list, and errors are tried again.
static struct { unsigned long r, size; const char *type; } about = { 0, 32, "v16@?0@\"NSError\"8" };
static struct { void *isa; int flags, r; void *run; void *about; } answer;
static void answered(void *b, id error) {}
static volatile int busy, front;
static void look(void *x) {
  void *pool = objc_autoreleasePoolPush();
  id c = ((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("BRDaemonConnection"), sel_registerName("defaultConnection"));
  id proxy = c ? ((id (*)(id, SEL))objc_msgSend)(c, sel_registerName("newSyncProxy")) : 0; // answers nothing but this itself: all else goes to bird
  id name = ((id (*)(Class, SEL, const char *))objc_msgSend)(objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), "com.apple.CloudDocs");
  if (proxy) { if (((id (*)(id, SEL, SEL))objc_msgSend)(proxy, sel_registerName("methodSignatureForSelector:"), sync_)) ((void (*)(id, SEL, id, void *))objc_msgSend)(proxy, sync_, name, &answer); objc_release(proxy); }
  objc_autoreleasePoolPop(pool); __sync_lock_release(&busy);
}
static void tick(void *x) {
  if ((long)x != front) return; // Files went to the back meanwhile, or came again and has a newer one
  if (!__sync_lock_test_and_set(&busy, 1)) dispatch_async_f(dispatch_get_global_queue(0x11, 0), 0, look);
  dispatch_after_f(dispatch_time(0, 60000000000), dispatch_get_main_queue(), x, tick);
}
static void came(CFNotificationCenterRef c, void *o, CFStringRef n, const void *b, CFDictionaryRef i) { static int k; front = ++k; dispatch_after_f(dispatch_time(0, 1000000000), dispatch_get_main_queue(), (void *)(long)front, tick); }
static void left(CFNotificationCenterRef c, void *o, CFStringRef n, const void *b, CFDictionaryRef i) { front = 0; }

__attribute__((constructor)) static void init(void) {
  int here = access("/private/var/idroid", 0) || !access("/private/var/idroid/fpfs", 0);
  // iDroid without its iCloud Drive support switched on: bird can never answer.
  limit = !access("/private/var/idroid", 0) && access("/private/var/idroid/fpfs", 0) ? 0.3 : 5;
  dlopen("/System/Library/PrivateFrameworks/CloudDocs.framework/CloudDocs", 1);
  Method m = class_getInstanceMethod(objc_getClass("BRXPCSyncProxy"), sel_registerName("forwardInvocation:"));
  sync_ = sel_registerName("forceSyncContainerID:reply:");
  if (m) o_fwd = (void *)method_setImplementation(m, (IMP)h_fwd);
  if (!m || !here || strcmp(getprogname(), "Files")) return;
  Class k = objc_getClass("BRDaemonConnection"); // private, so make sure of it
  if (!k || !class_getClassMethod(k, sel_registerName("defaultConnection")) || !class_getInstanceMethod(k, sel_registerName("newSyncProxy"))) return;
  answer.isa = dlsym((void *)-2, "_NSConcreteGlobalBlock"); answer.flags = 1 << 28 | 1 << 30; answer.about = &about; void *p = (void *)answered; PAC("pacia %0, %1" : "+r"(p) : "r"(&answer.run)); answer.run = p;
  CFNotificationCenterRef n = CFNotificationCenterGetLocalCenter();
  CFNotificationCenterAddObserver(n, 0, came, CFSTR("UIApplicationDidBecomeActiveNotification"), 0, 4);
  CFNotificationCenterAddObserver(n, 0, left, CFSTR("UIApplicationDidEnterBackgroundNotification"), 0, 4);
}
