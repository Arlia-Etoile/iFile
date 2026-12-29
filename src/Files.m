// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Files: folders outside "On My iPhone" (reached through a link) belong to the local storage, so that they open.
#include "c.h"
#pragma clang diagnostic error "-Wimplicit-function-declaration"
int memcmp(const void *, const void *, size_t);
#define S(t, ...) ((t (*)(id, SEL, ##__VA_ARGS__))objc_msgSend)
#define s(n) sel_registerName(n)
#define LOCAL "com.apple.FileProvider.LocalStorage"
#define LOGF (const char *)0
static volatile int filling; static id (*o_id)(id, SEL), (*o_dom)(id, SEL), (*o_doma)(id, SEL, unsigned long); static id name, dom;
static int foreign(id me) { return !o_id(me, s("providerDomainID")); }
static void keep(id me, id d) { if (d && !dom) { id i = o_id(me, s("providerDomainID")); if (i && S(BOOL, id)(i, s("isEqualToString:"), name)) dom = S(id)(d, s("retain")); } }
static id h_id(id me, SEL c) { id r = o_id(me, c); return r ? r : name; }
static id h_dom(id me, SEL c) { id r = o_dom(me, c); if (r) keep(me, r); else if (foreign(me)) r = dom; return r; }
static id h_doma(id me, SEL c, unsigned long a) { id r = o_doma(me, c, a); if (r) keep(me, r); else if (foreign(me)) r = dom; return r; }
Class object_getClass(id);
static void *hook(const char *k, const char *n, void *f) { Method m = class_getInstanceMethod(objc_getClass(k), s(n)); return m ? (void *)method_setImplementation(m, (IMP)f) : 0; }
static void *hookClass(const char *k, const char *n, void *f) { Class c = objc_getClass(k); Method m = c ? class_getInstanceMethod(object_getClass((id)c), s(n)) : 0; return m ? (void *)method_setImplementation(m, (IMP)f) : 0; }
// DesktopServices lists such a folder only from the items it already knows: look every item up when the folder changed.
struct sta { char a[48]; long mt, mn; char b[200]; }; int stat(const char *, void *);
static int lk; int usleep(unsigned); char *strcpy(char *, const char *); int strcmp(const char *, const char *);
#define KEEP 48
static struct { char path[1024]; long mt, mn; id kids; unsigned long used; } K[KEEP]; static unsigned long tick;
static long sizeOf(const char *); static volatile int zwait; static volatile double busy;
static volatile double hurry; // until then lists do not wait for sizes: a link opens all folders above its own as well
int strncmp(const char *, const char *, unsigned long); void *calloc(unsigned long, unsigned long); struct mk { id a; id *to; }; void dispatch_apply_f(unsigned long, id, void *, void (*)(void *, unsigned long));
// Where a node is. Its URL is a reference that is looked up anew each time, which takes milliseconds, and sorting asks thousands of times: remember it for a while.
void objc_setAssociatedObject(id, const void *, id, unsigned long); id objc_getAssociatedObject(id, const void *); static char pkey, tkey;
static void isAt(id n, id q) { objc_setAssociatedObject(n, &pkey, q, 0x303); objc_setAssociatedObject(n, &tkey, S(id, long)((id)objc_getClass("NSNumber"), s("numberWithInteger:"), (long)now()), 0x301); }
static const char *whereIs(id n) { id q = objc_getAssociatedObject(n, &pkey), t = q ? objc_getAssociatedObject(n, &tkey) : 0; long at = (long)now(); if (t && at - S(long)(t, s("integerValue")) < 20) return S(const char *)(S(id)(S(id)(q, s("retain")), s("autorelease")), s("UTF8String"));
  id u = S(id)(n, s("fileURL")); q = u ? S(id)(u, s("path")) : 0; if (!q) return 0; isAt(n, q); return S(const char *)(q, s("UTF8String")); }
static void make(void *x, unsigned long i) { struct mk *m = x; id pool = S(id)(S(id)((id)objc_getClass("NSAutoreleasePool"), s("alloc")), s("init"));
  id u = S(id, unsigned long)(m->a, s("objectAtIndex:"), i), k = S(id, id)((id)objc_getClass("FINode"), s("fiNodeFromURL:"), u), q = S(id)(u, s("path")); if (k && q) isAt(k, q); m->to[i] = k ? S(id)(k, s("retain")) : 0; S(void)(pool, s("drain")); }
static void fill(id me) {
  if (!foreign(me) || !S(BOOL)(me, s("isContainer"))) return;
  id u = S(id)(me, s("fileURL")); const char *p = u ? S(const char *)(S(id)(u, s("path")), s("UTF8String")) : 0; struct sta st; if (!p || strlen(p) > 1000 || stat(p, &st)) return;
  id pool = S(id)(S(id)((id)objc_getClass("NSAutoreleasePool"), s("alloc")), s("init"));
  int at = -1, old = 0; while (__sync_lock_test_and_set(&lk, 1)) usleep(200);
  for (int i = 0; i < KEEP; ++i) { if (!strcmp(K[i].path, p)) at = i; if (K[i].used < K[old].used) old = i; }
  int hit = at >= 0 && K[at].mt == st.mt && K[at].mn == st.mn; if (hit) K[at].used = ++tick; __sync_lock_release(&lk);
  if (!hit) { busy = 0; __sync_fetch_and_add(&filling, 1);
    double t = now(); id a = S(id, id, id, unsigned long, id *)(S(id)((id)objc_getClass("NSFileManager"), s("defaultManager")), s("contentsOfDirectoryAtURL:includingPropertiesForKeys:options:error:"), u, 0, 4, 0);
    unsigned long n = a ? S(unsigned long)(a, s("count")) : 0; id kids = S(id)((id)objc_getClass("NSMutableArray"), s("new"));
    if (n && n < 100000) { struct mk m = { a, calloc(n, sizeof(id)) }; if (m.to) { dispatch_apply_f(n, dispatch_get_global_queue(0x19, 0), &m, (void (*)(void *, unsigned long))Sgn(make)); // one by one a node takes 5 to 40 ms
      for (unsigned long i = 0; i < n; ++i) if (m.to[i]) { S(void, id)(kids, s("addObject:"), m.to[i]); S(void)(m.to[i], s("release")); } free(m.to); } }
    double t1 = now(); __sync_fetch_and_sub(&filling, 1); // most folders are added up in no time: have them ready for the first picture
    for (unsigned long i = S(unsigned long)(kids, s("count")); i-- > 0;) { id k = S(id, unsigned long)(kids, s("objectAtIndex:"), i); if (!S(BOOL)(k, s("isFolder"))) continue; const char *q = whereIs(k); if (q) sizeOf(q); }
    while (zwait > 0 && now() - t1 < .5 && now() > hurry) usleep(5000); if (zwait > 0) busy = now() + 1.5; // then let the page come up first
    while (__sync_lock_test_and_set(&lk, 1)) usleep(200); if (at < 0) at = old; id was = K[at].kids; strcpy(K[at].path, p); K[at].mt = st.mt; K[at].mn = st.mn; K[at].kids = kids; K[at].used = ++tick; __sync_lock_release(&lk);
    if (was) S(void)(was, s("release"));
    if (LOGF) { FILE *f = fopen(LOGF, "a"); if (f) { fprintf(f, "%.3f %lu items %.0f ms, sizes %.0f ms, %d open\n", t, n, (t1 - t) * 1000, (now() - t1) * 1000, zwait); fclose(f); } }
  }
  S(void)(pool, s("drain"));
}

// Sizes of folders: added up in the background, one folder at a time, kept until the folder is asked for again later.
struct dirent_ { unsigned long ino, off; unsigned short rec, nl; unsigned char type; char name[1024]; };
void *opendir(const char *); void *readdir(void *); int closedir(void *); int lstat(const char *, void *); void *malloc(size_t); void free(void *); char *strdup(const char *);
struct st64 { int dev; unsigned short mode, nlink; unsigned long ino; unsigned uid, gid; int rdev, pad; long t[8]; long size, blocks; char b[40]; };
#define SZ 4096
static struct { char *path; double at; long size; int state, slow; } Z[SZ]; static int zlk; static void *zq[2]; static char *todo[SZ]; static int ntodo; /* newest first: what is on screen now matters more */
static void zl(void) { while (__sync_lock_test_and_set(&zlk, 1)) usleep(100); }
static void zu(void) { __sync_lock_release(&zlk); }
static unsigned zh(const char *p) { unsigned h = 2166136261u; for (; *p; ++p) h = (h ^ (unsigned char)*p) * 16777619u; return h & (SZ - 1); }


int fsctl(const char *, unsigned long, void *, unsigned);
static volatile double busy; static void rest(void) { while (filling || now() < busy) usleep(20000); }
static long addup(char *b, size_t n, int deep) { // b holds the path, n its length
  rest(); unsigned char q[272]; memset(q, 0, sizeof q); q[0] = 3; long v; // from the third level on the volume adds up itself (APFSIOC_DIR_STATS_OP): much faster, but not to be interrupted
  if (deep && !strcmp(b, "/private/var/idroid")) return 0; // Android's own folders hang below
  // Reading the folders here also pushes the paths of the files on screen out of the kernel's small table, and each is then searched for on the whole volume.
  if ((deep > 2 || !strncmp(b, "/private/var/mobile/Containers/", 31) || !strncmp(b, "/private/var/containers/", 24) || !strncmp(b, "/var/containers/", 16) || !strncmp(b, "/var/mobile/Containers/", 23)) && !fsctl(b, 0xc1104a71u, q, 0)) { memcpy(&v, q + 0x40, 8); return v; }
  void *d = opendir(b); if (!d) return 0; long sum = 0; struct dirent_ *e;
  while ((e = readdir(d))) { const char *m = e->name; if (m[0] == '.' && (!m[1] || (m[1] == '.' && !m[2]))) continue; size_t l = strlen(m); if (n + l + 2 > 4000) continue;
    size_t k = n; if (k > 1 || b[0] != '/') b[k++] = '/'; memcpy(b + k, m, l + 1); struct st64 st; if (!lstat(b, &st)) { int t = st.mode & 0170000; if (t == 0100000) sum += st.size; else if (t == 0040000 && deep < 60 && strcmp(b, "/dev") && strcmp(b, "/.nofollow") && strcmp(b, "/.resolve")) sum += addup(b, k + l, deep + 1); } b[n] = 0; }
  closedir(d); return sum;
}
static int telling; static void changed(void *); static char *news[SZ]; static int nnews; // paths whose size is new, under zlk
static void store(void); static void work(void *x) { zl(); char *p = ntodo ? todo[--ntodo] : 0; zu(); if (!p) return; char *b = malloc(4096); size_t n = strlen(p); memcpy(b, p, n + 1); double t = now(); long r = addup(b, n, 0); free(b); unsigned h = zh(p); int diff = 0, left, slow = 0;
  zl(); for (int i = 0; i < 64; ++i) { int j = (h + i) & (SZ - 1); if (Z[j].path && !strcmp(Z[j].path, p)) { diff = Z[j].size != r; if (diff && nnews < SZ) news[nnews++] = strdup(p); Z[j].size = r; Z[j].at = now(); Z[j].state = 2; slow = Z[j].slow = now() - t > 3; break; } } left = --zwait; zu(); 
  if (LOGF && now() - t > .3) { FILE *f = fopen(LOGF, "a"); if (f) { fprintf(f, "size of %s: %ld in %.1f s\n", p, r, now() - t); fclose(f); } }
  free(p); if (slow) store(); if (diff && !__sync_lock_test_and_set(&telling, 1)) dispatch_after_f(dispatch_time(0, left ? 1000000000 : 50000000), dispatch_get_main_queue(), 0, changed); }
char *strchr(const char *, int); long time(long *); char *fgets(char *, int, FILE *); char *getenv(const char *); long strtol(const char *, char **, int); int rename(const char *, const char *);
#define AGAIN(z) ((z).slow ? 86400 : 120)
static void keepfile(char *o, const char *end) { const char *h = getenv("HOME"); snprintf(o, 1100, "%s/Library/Caches/iDroidFolderSizes%s", h ? h : "/var/mobile", end); }
static void store(void) { char a[1100], b[1100]; keepfile(a, ".new"); keepfile(b, ""); FILE *f = fopen(a, "w"); if (!f) return; zl(); double n = now(); long t = time(0); for (int j = 0; j < SZ; ++j) if (Z[j].path && Z[j].slow && Z[j].size >= 0 && !strchr(Z[j].path, 10)) fprintf(f, "%ld %ld %s\n", Z[j].size, t - (long)(n - Z[j].at), Z[j].path); zu(); fclose(f); rename(a, b); }
static void recall(void) { char b[1300]; keepfile(b, ""); FILE *f = fopen(b, "r"); if (!f) return; long t = time(0); double n = now(); while (fgets(b, sizeof b, f)) { char *e, *nl = strchr(b, 10); if (!nl) continue; *nl = 0; long z = strtol(b, &e, 10), at = strtol(e, &e, 10); if (*e != ' ' || t < at) continue; ++e;
    unsigned h = zh(e); for (int i = 0; i < 64; ++i) { int j = (h + i) & (SZ - 1); if (Z[j].path) continue; Z[j].path = strdup(e); Z[j].size = z; Z[j].at = n - (t - at); Z[j].slow = 1; Z[j].state = 2; break; } } fclose(f); }
static long sizeOf(const char *p) { // -1: not known yet
  unsigned h = zh(p); long r = -1; int go = 0; if (!strcmp(p, "/dev")) return 0; zl(); for (int i = 0; i < 64; ++i) { int j = (h + i) & (SZ - 1); if (!Z[j].path) { Z[j].path = strdup(p); Z[j].size = -1; go = 1; } else if (strcmp(Z[j].path, p)) continue; else go = Z[j].state != 1 && now() - Z[j].at > AGAIN(Z[j]); if (go && ntodo < SZ) { Z[j].state = 1; ++zwait; todo[ntodo++] = strdup(p); } else go = 0; r = Z[j].size; break; } zu();
  static unsigned turn; if (go) dispatch_async_f(zq[__sync_fetch_and_add(&turn, 1) % 1], 0, work); return r;
}
void *dispatch_queue_create(const char *, void *); void dispatch_set_target_queue(void *, void *); static __thread int raw; static id (*o_size)(id, SEL);
static id h_size(id me, SEL c) { id r = o_size(me, c); if (raw || !S(BOOL)(me, s("isFolder"))) return r; const char *p = whereIs(me); if (!p) return r; long n = sizeOf(p); return n < 0 ? r : S(id, long)((id)objc_getClass("NSNumber"), s("numberWithLongLong:"), n); }
static id url(const char *p) { return S(id, id, BOOL)((id)objc_getClass("NSURL"), s("fileURLWithPath:isDirectory:"), S(id, const char *)((id)objc_getClass("NSString"), s("stringWithUTF8String:"), p), 1); }
static void changed(void *x) { double t0 = now(); __sync_lock_release(&telling); char *l[256]; int n = 0; zl(); while (nnews && n < 256) l[n++] = news[--nnews]; int more = nnews; zu();
  id pool = S(id)(S(id)((id)objc_getClass("NSAutoreleasePool"), s("alloc")), s("init")); Class F = objc_getClass("FINode");
  for (int i = 0; i < n; ++i) { id c = S(id, id)((id)F, s("fiNodeFromURL:"), url(l[i])); char *e = l[i] + strlen(l[i]); while (e > l[i] && *--e != '/'); if (e == l[i]) ++e; *e = 0; id d = S(id, id)((id)F, s("fiNodeFromURL:"), url(l[i])); free(l[i]);
    if (c && d) { S(void, unsigned, id, unsigned)(d, s("_sendNotification:node:property:"), 6, c, 0x6c6f6773); S(void, unsigned, id, unsigned)(d, s("_sendNotification:node:property:"), 6, c, 0x63686374); } /* logical size, child count */ }
  S(void)(pool, s("drain")); if (LOGF) { FILE *f = fopen(LOGF, "a"); if (f) { fprintf(f, "%.3f told %d in %.0f ms\n", t0, n, (now() - t0) * 1000); fclose(f); } } if (more) dispatch_async_f(dispatch_get_main_queue(), 0, changed); }
// "313 items" becomes "313 items, 5 MB": the text is asked for right after the count, on the same thread.
static id (*o_count)(id, SEL); static __thread long bytes = -1, items;
static id h_count(id me, SEL c) { id r = o_count(me, c); bytes = -1; if (r && S(BOOL)(me, s("isFolder"))) { const char *p = whereIs(me); if (p) { bytes = sizeOf(p); items = S(long)(r, s("integerValue")); } } return r; }
static id text(id f, id key) { if (bytes < 0 || !f) return f; const char *k = S(const char *)(key, s("UTF8String")); if (!k || strcmp(k, "%lu items")) return f; long b = bytes; bytes = -1; Class N = objc_getClass("NSString");
  id t = ((id (*)(id, SEL, id, ...))objc_msgSend)((id)N, s("localizedStringWithFormat:"), f, items), z = S(id, long, long)((id)objc_getClass("NSByteCountFormatter"), s("stringFromByteCount:countStyle:"), b, 0);
  return S(id, id)(S(id, id)(t, s("stringByAppendingString:"), S(id, const char *)((id)N, s("stringWithUTF8String:"), " \xc2\xb7 ")), s("stringByAppendingString:"), z); }
static id (*o_loc)(id, SEL, id, id, id); static id h_loc(id me, SEL c, id k, id v, id t) { return text(o_loc(me, c, k, v, t), k); }
static id (*o_loc4)(id, SEL, id, id, id, id); static id h_loc4(id me, SEL c, id k, id v, id t, id l) { long b = bytes; bytes = -1; id r = o_loc4(me, c, k, v, t, l); bytes = b; return text(r, k); }
// The way up ends at "/": the computer above it is no place of the Files app, and a link to a folder was lost there.
static id (*o_up)(id, SEL), (*o_fup)(id, SEL); static int top(id me) { const char *p = whereIs(me); return p && p[0] == '/' && !p[1]; }
static id h_up(id me, SEL c) { return top(me) ? 0 : o_up(me, c); }
static id h_fup(id me, SEL c) { return top(me) ? 0 : o_fup(me, c); }
// shareddocuments://PATH of a folder outside "On My iPhone": the app itself gets no further than its first page.
void *dlsym(void *, const char *); static char want[1024], ways[1024], trashPath[1100]; static id trashTitle; static int tlk, tries; static unsigned long ticket;
static void ensureDom(void) { if (!dom && ways[0]) { id r = S(id, id)((id)objc_getClass("FINode"), s("fiNodeFromURL:"), url(ways)), d = r ? S(id)(r, s("fiDomain")) : 0; if (d) keep(r, d); } }
static id seek(id vc, Class k, int deep) { if (!vc || deep > 24) return 0; if (S(BOOL, Class)(vc, s("isKindOfClass:"), k)) return S(id)(S(id)(vc, s("viewIfLoaded")), s("window")) ? vc : 0;
  id l = S(id)(vc, s("childViewControllers")); for (unsigned long i = S(unsigned long)(l, s("count")); i-- > 0;) { id r = seek(S(id, unsigned long)(l, s("objectAtIndex:"), i), k, deep + 1); if (r) return r; } return 0; }
#define NOTE(...) if (LOGF) { FILE *f_ = fopen(LOGF, "a"); if (f_) { fprintf(f_, "%.3f ", now()); fprintf(f_, __VA_ARGS__); fclose(f_); } }
static void nothing(void *b) { NOTE("revealed\n") }
static void reveal(void *x) { if (x != (void *)ticket || !want[0]) return; id w = S(id)(S(id)((id)objc_getClass("UIApplication"), s("sharedApplication")), s("windows")), vc = 0;
  for (unsigned long i = S(unsigned long)(w, s("count")); i-- > 0 && !vc;) vc = seek(S(id)(S(id, unsigned long)(w, s("objectAtIndex:"), i), s("rootViewController")), objc_getClass("DOCFullDocumentManagerViewController"), 0);
  ensureDom();
  NOTE("reveal %s: try %d, browser %d, domain %d\n", want, tries, vc != 0, dom != 0)
  if (!vc || !dom) { if (++tries < 40) dispatch_after_f(dispatch_time(0, 200000000), dispatch_get_main_queue(), x, reveal); return; }
  id n = S(id, id)((id)objc_getClass("FINode"), s("fiNodeFromURL:"), url(want)); if (x != (void *)ticket) return; want[0] = 0; if (!n) return;
  id l = S(id, id, id)(S(id)((id)objc_getClass("DOCConcreteLocation"), s("alloc")), s("initWithSourceIdentifier:node:"), name, n); static struct { unsigned long r, size; } d = { 0, 32 }; static struct { void *isa; int flags, r; void *run, *d; } done; done.isa = dlsym((void *)-2, "_NSConcreteGlobalBlock"); done.flags = 1 << 28; done.run = (void *)nothing; done.d = &d;
  if (x == (void *)ticket) S(void, id, BOOL, void *)(vc, s("revealLocation:animated:completion:"), l, 0, &done); }
static int caught(id contexts, long wait) { id c = S(id)(contexts, s("anyObject")), u = c ? S(id)(c, s("URL")) : 0; const char *p = u ? S(const char *)(S(id)(u, s("path")), s("UTF8String")) : 0, *k = u ? S(const char *)(S(id)(u, s("scheme")), s("UTF8String")) : 0;
  if (!p || p[0] != '/' || !k || strcmp(k, "shareddocuments") || strlen(p) > 1000 || strstr(p, "/File Provider Storage")) return 0; strcpy(want, p); tries = 0; hurry = now() + 6; NOTE("link %s, wait %ld\n", p, wait / 1000000) dispatch_after_f(dispatch_time(0, wait), dispatch_get_main_queue(), (void *)++ticket, reveal); return 1; }
static void (*o_open)(id, SEL, id, id), (*o_conn)(id, SEL, id, id, id);
static void h_open(id me, SEL c, id sc, id k) { if (!caught(k, 200000000)) o_open(me, c, sc, k); }
static int mine; static id (*o_ctx)(id, SEL); static id h_ctx(id me, SEL c) { return mine ? S(id)((id)objc_getClass("NSSet"), s("set")) : o_ctx(me, c); } // the app is not to try as well
static id (*o_last)(id, SEL); static id h_last(id me, SEL c) { return mine ? 0 : o_last(me, c); } // nor to open the folder of last time first
static double linked; static void h_conn(id me, SEL c, id sc, id se, id o) { mine = caught(S(id)(o, s("URLContexts")), 600000000); if (mine) linked = now(); o_conn(me, c, sc, se, o); mine = 0; }
static BOOL (*o_again)(id, SEL); static BOOL h_again(id me, SEL c) { int no = linked && now() - linked < 10; NOTE("restore asked, linked %d\n", no) return no ? 0 : o_again(me, c); } // its own memory of it comes in late and would win over the link
static id (*o_it)(id, SEL, unsigned long); static id h_it(id me, SEL c, unsigned long o) { fill(me); return o_it(me, c, o); }
// The ways in: links beside Downloads. They themselves can be neither deleted, renamed nor moved, and nothing the system starts from can be changed.
int unlink(const char *); int chmod(const char *, unsigned short); int strncmp(const char *, const char *, size_t); long readlink(const char *, char *, unsigned long); int symlink(const char *, const char *); static size_t wayl;
#include "fixed.h"
static int fixed_(const char *p) {
  if (bootPath(p)) return 1;
  if (under(p, ANDROID)) return 0; // Keep the exception ahead of the entry-link check.
  char t[1024]; return wayl && !strncmp(p, ways, wayl) && p[wayl] == '/' && !strchr(p + wayl + 1, '/') && readlink(p, t, sizeof t) > 0; }
static unsigned (*o_perm)(id, SEL, unsigned), (*o_perme)(id, SEL, unsigned, id *);
static void *owner_(id); static int fixed(id me) { if (owner_(me)) return 1; const char *p = whereIs(me); return p && fixed_(p); }
#define LOOK 0x90800u /* what the app itself leaves of a folder of root's */
static unsigned h_perm(id me, SEL c, unsigned a) { unsigned r = o_perm(me, c, a); return r & 0xffffffu & ~LOOK && fixed(me) ? r & ~(0xffffffu & ~LOOK) : r; }
static unsigned h_perme(id me, SEL c, unsigned a, id *e) { unsigned r = o_perme(me, c, a, e); return r & 0xffffffu & ~LOOK && fixed(me) ? r & ~(0xffffffu & ~LOOK) : r; }
// Deleting outside "On My iPhone" goes to Files' Recently Deleted (Trash) when that Trash is enabled, and Put Back restores to the original folder.
static id (*o_trashNode)(id, SEL, id), (*o_relPath)(id, SEL, id), (*o_origParent)(id, SEL, id, id);
static int trashUsable(id tr) { const char *tp = tr ? whereIs(tr) : 0; struct st64 st; return tp && !lstat(tp, &st) && (st.mode & 0170000) == 0040000 && !access(tp, 3); }
static id h_trashNode(id me, SEL c, id node) { id r = o_trashNode(me, c, node); if (r || !node || !ways[0] || !foreign(node) || fixed(node)) return r;
  if (S(BOOL)(node, s("isTrashed")) || S(BOOL)(node, s("isInTrash"))) return 0;
  id root = S(id, id)((id)objc_getClass("FINode"), s("fiNodeFromURL:"), url(ways)); if (!root) return 0;
  id d = S(id)(root, s("fiDomain")); if (d && S(BOOL, SEL)(d, s("respondsToSelector:"), s("supportsSyncingTrash")) && !S(BOOL)(d, s("supportsSyncingTrash"))) return 0;
  id tr = o_trashNode(me, c, root); return trashUsable(tr) ? tr : 0; }
static id h_relPath(id me, SEL c, id parent) { if (parent && foreign(parent)) { const char *p = whereIs(parent); if (p && p[0] == '/' && p[1]) return S(id, const char *)((id)objc_getClass("NSString"), s("stringWithUTF8String:"), p); } return o_relPath(me, c, parent); }
static id h_origParent(id me, SEL c, id rel, id node) { const char *p = rel ? S(const char *)(rel, s("UTF8String")) : 0; if (p && p[0] == '/' && p[1]) { struct st64 st; if (stat(p, &st) || (st.mode & 0170000) != 0040000) return 0; ensureDom(); return S(id, id)((id)objc_getClass("FINode"), s("fiNodeFromURL:"), url(p)); } return o_origParent(me, c, rel, node); }
// Recently Deleted normally relies on CoreSpotlight, which is disabled on iDroid: fall back to local .Trash when iCloud Trash is empty.
static id (*o_prov)(id, SEL, id, id, BOOL, BOOL);
static int trashDirOk(void) { struct st64 st; return trashPath[0] && !lstat(trashPath, &st) && (st.mode & 0170000) == 0040000; }
static int cloudTrashHasItems(void) { void *d = opendir("/private/var/mobile/Library/Mobile Documents/com~apple~CloudDocs/.Trash"); if (!d) return 0; struct dirent_ *e; int any = 0;
  while ((e = readdir(d))) { const char *m = e->name; if (m[0] == '.' && (!m[1] || (m[1] == '.' && !m[2]))) continue; any = 1; break; } closedir(d); return any; }
static id trashLocTitle(id loc) { id t = loc && S(BOOL, SEL)(loc, s("respondsToSelector:"), s("title")) ? S(id)(loc, s("title")) : 0;
  while (__sync_lock_test_and_set(&tlk, 1)) usleep(100);
  if (t && S(unsigned long)(t, s("length")) && !trashTitle) trashTitle = S(id)(t, s("copy"));
  id r = trashTitle ? S(id)(S(id)(trashTitle, s("retain")), s("autorelease")) : 0;
  __sync_lock_release(&tlk); if (r) return r;
  id langs = S(id)((id)objc_getClass("NSLocale"), s("preferredLanguages")), first = langs ? S(id)(langs, s("firstObject")) : 0;
  const char *u = first ? S(const char *)(first, s("UTF8String")) : 0;
  return S(id, const char *)((id)objc_getClass("NSString"), s("stringWithUTF8String:"), (u && !strncmp(u, "zh", 2)) ? "最近删除" : "Recently Deleted"); }
static int isTrashDir(id me) { if (!trashPath[0]) return 0; const char *p = whereIs(me), *q = trashPath; if (!p) return 0;
  if (!strncmp(p, "/private/", 9)) p += 8; if (!strncmp(q, "/private/", 9)) q += 8; return !strcmp(p, q); }
static int isTrashLoc(id loc) { if (!loc) return 0;
  if (S(BOOL, SEL)(loc, s("respondsToSelector:"), s("isTrash")) && S(BOOL)(loc, s("isTrash"))) return 1;
  if (S(BOOL, SEL)(loc, s("respondsToSelector:"), s("sourceIdentifier"))) { id sid = S(id)(loc, s("sourceIdentifier"));
    const char *u = sid ? S(const char *)(sid, s("UTF8String")) : 0; if (u && !strcmp(u, "com.apple.DocumentManager.TrashedItems")) return 1; }
  return 0; }
static id localSrcFor(id vc) {
  id so = vc && S(BOOL, SEL)(vc, s("respondsToSelector:"), s("sourceObserver")) ? S(id)(vc, s("sourceObserver")) : 0; if (!so) return 0;
  if (S(BOOL, SEL)(so, s("respondsToSelector:"), s("sourceForIdentifier:"))) { id x = S(id, id)(so, s("sourceForIdentifier:"), name); if (x) return x; }
  id list = S(BOOL, SEL)(so, s("respondsToSelector:"), s("sources")) ? S(id)(so, s("sources")) : 0;
  for (unsigned long i = list ? S(unsigned long)(list, s("count")) : 0; i-- > 0;) { id x = S(id, unsigned long)(list, s("objectAtIndex:"), i);
    id iden = x && S(BOOL, SEL)(x, s("respondsToSelector:"), s("identifier")) ? S(id)(x, s("identifier")) : 0;
    if (iden && S(BOOL, id)(iden, s("isEqualToString:"), name)) return x; }
  return 0; }
static id h_prov(id me, SEL c, id loc, id from, BOOL user, BOOL browsingTrash) {
  if (isTrashLoc(loc) && trashDirOk() && !cloudTrashHasItems()) { id ls = localSrcFor(me);
    if (ls) { ensureDom(); id tn = S(id, id)((id)objc_getClass("FINode"), s("fiNodeFromURL:"), url(trashPath));
      id nl = tn ? S(id)(S(id, id, id)(S(id)((id)objc_getClass("DOCConcreteLocation"), s("alloc")), s("initWithSourceIdentifier:node:"), name, tn), s("autorelease")) : 0;
      if (nl) { id t = trashLocTitle(loc); if (t && S(BOOL, SEL)(nl, s("respondsToSelector:"), s("setTitle:"))) S(void, id)(nl, s("setTitle:"), t);
        return o_prov(me, c, nl, ls, user, 0); } } }
  return o_prov(me, c, loc, from, user, browsingTrash); }
static void way(const char *to, const char *as) { char b[1100], t[1024]; snprintf(b, sizeof b, "%s/%s", ways, as); long n = readlink(b, t, sizeof t); if (n == (long)strlen(to) && !memcmp(t, to, n)) return; if (n > 0) unlink(b); symlink(to, b); }
static void enter(void) { id u = S(id, id)(S(id)((id)objc_getClass("NSFileManager"), s("defaultManager")), s("containerURLForSecurityApplicationGroupIdentifier:"), S(id, const char *)((id)objc_getClass("NSString"), s("stringWithUTF8String:"), "group.com.apple.FileProvider.LocalStorage"));
  const char *p = u ? S(const char *)(S(id)(u, s("path")), s("UTF8String")) : 0; if (LOGF) { FILE *f = fopen(LOGF, "a"); if (f) { fprintf(f, "group %s\n", p ? p : "-"); fclose(f); } } if (!p || strlen(p) > 900) return; const char *q = strncmp(p, "/var/", 5) ? "" : "/private"; snprintf(ways, sizeof ways, "%s%s/File Provider Storage", q, p); wayl = strlen(ways); snprintf(trashPath, sizeof trashPath, "%s/.Trash", ways);
  way("/", "iPhone"); if (!access(ANDROID, 0)) way(ANDROID, "Android"); else { char b[1100], t[1024]; snprintf(b, sizeof b, "%s/Android", ways); if (readlink(b, t, sizeof t) > 0) unlink(b); } }
void *calloc(size_t, size_t); typedef struct { double x, y; } Two;
// The folders the system keeps apps in are named by UUIDs: show the app's name, and its icon on the folder. They themselves are not to be renamed or moved, or the app loses them.
typedef struct { double x, y, w, h; } Box; void *CGColorSpaceCreateDeviceRGB(void); void CGColorSpaceRelease(void *); void *CGBitmapContextCreate(void *, unsigned long, unsigned long, unsigned long, unsigned long, void *, unsigned); void CGContextDrawImage(void *, Box, void *); void *CGBitmapContextCreateImage(void *); void CGContextRelease(void *); void CGImageRelease(void *); void CGContextSetInterpolationQuality(void *, int);
void objc_setAssociatedObject(id, const void *, id, unsigned long); id objc_getAssociatedObject(id, const void *);
#define NSStr(c) S(id, const char *)((id)objc_getClass("NSString"), s("stringWithUTF8String:"), c)
static struct own { char uuid[37]; id entry; } Own[512]; static int olk; static char okey, ikey; static id groups; // group id -> the app it belongs to
static id titleOf(id o) { return S(id)(o, s("firstObject")); }
static id whoOf(id o) { return S(unsigned long)(o, s("count")) == 2 ? S(id)(o, s("lastObject")) : 0; }
static id ownerAt(const char *p) { static const char *const r[] = { "/var/containers/Bundle/", "/var/containers/Shared/", "/var/containers/Data/", "/var/mobile/Containers/Data/", "/var/mobile/Containers/Shared/" };
  if (!p) return 0; if (!strncmp(p, "/private/", 9)) p += 8; const char *q = 0; for (unsigned i = 0; i < sizeof r / sizeof *r; ++i) if (!strncmp(p, r[i], strlen(r[i]))) q = p + strlen(r[i]); if (!q) return 0;
  const char *k = strchr(q, '/'); if (!k || strlen(++k) != 36 || k[8] != '-' || k[23] != '-') return 0; int group = !strncmp(q, "AppGroup/", 9), plug = !strncmp(q, "PluginKitPlugin/", 16);
  unsigned h = 5381; for (int i = 0; i < 36; ++i) h = h * 33 + k[i]; while (__sync_lock_test_and_set(&olk, 1)) usleep(200); id o = 0;
  for (int i = 0; i < 512; ++i) { struct own *e = &Own[(h + i) & 511]; if (*e->uuid && strcmp(e->uuid, k)) continue; if (*e->uuid) { o = e->entry; break; }
    if (i > 400) break; strcpy(e->uuid, k); id title = 0, who = 0; id pool = S(id)((id)objc_getClass("NSAutoreleasePool"), s("new")); char b[1100]; snprintf(b, sizeof b, "%s/.com.apple.mobile_container_manager.metadata.plist", p);
    id m = S(id, id)((id)objc_getClass("NSDictionary"), s("dictionaryWithContentsOfFile:"), NSStr(b)), n = m ? S(id, id)(m, s("objectForKey:"), NSStr("MCMMetadataIdentifier")) : 0, x = 0, t = 0, w = n;
    if (n && group) { if (!groups) { groups = S(id)((id)objc_getClass("NSMutableDictionary"), s("new")); id l = S(id)(S(id)((id)objc_getClass("LSApplicationWorkspace"), s("defaultWorkspace")), s("allInstalledApplications"));
        for (unsigned long a = S(unsigned long)(l, s("count")); a-- > 0;) { id y = S(id, unsigned long)(l, s("objectAtIndex:"), a), g = S(id)(S(id)(y, s("groupContainerURLs")), s("allKeys")), c = S(id)(y, s("bundleIdentifier")); if (!g || !c) continue;
          for (unsigned long j = S(unsigned long)(g, s("count")); j-- > 0;) { id key = S(id, unsigned long)(g, s("objectAtIndex:"), j), old = S(id, id)(groups, s("objectForKey:"), key); // shared by several: the one it is named after
            if (!old || strstr(S(const char *)(key, s("UTF8String")), S(const char *)(c, s("UTF8String")))) S(void, id, id)(groups, s("setObject:forKey:"), c, key); } } } w = S(id, id)(groups, s("objectForKey:"), n); }
    if (n && plug) { id g = S(id, id)((id)objc_getClass("LSPlugInKitProxy"), s("pluginKitProxyForIdentifier:"), n), c = g ? S(id)(g, s("containingBundle")) : 0; w = c ? S(id)(c, s("bundleIdentifier")) : 0; t = g ? S(id)(g, s("localizedName")) : 0; }
    x = w ? S(id, id)((id)objc_getClass("LSApplicationProxy"), s("applicationProxyForIdentifier:"), w) : 0; if (x && !S(BOOL)(S(id)(x, s("appState")), s("isInstalled"))) x = 0;
    if (x) { if (!t || !S(unsigned long)(t, s("length"))) t = S(id)(x, s("localizedName")); if (t && S(unsigned long)(t, s("length"))) { title = S(id)(t, s("copy")); who = S(id)(w, s("copy")); } }
    if (!title && n) title = S(id)(n, s("copy")); // nobody's, or a program's without a face: what the system calls it
    id fields[] = {title, who};
    if (title) o = e->entry = S(id, id *, unsigned long)(S(id)((id)objc_getClass("NSArray"), s("alloc")), s("initWithObjects:count:"), fields, who ? 2 : 1);
    S(void)(title, s("release")); S(void)(who, s("release"));
    S(void)(pool, s("drain")); break; }
  __sync_lock_release(&olk); return o; }
static id owner(id me) {
  id v = objc_getAssociatedObject(me, &okey);
  if (!v) { v = ownerAt(whereIs(me)); if (!v) v = S(id)((id)objc_getClass("NSArray"), s("array"));
    objc_setAssociatedObject(me, &okey, v, 0x301); }
  return titleOf(v) ? v : 0;
}
static void *owner_(id me) { return owner(me); }
static id (*o_title)(id, SEL); static id h_title(id me, SEL c) { if (isTrashDir(me)) return trashLocTitle(0); id o = owner(me); return o ? titleOf(o) : o_title(me, c); }
// An icon that draws itself: the folder as it is, for the size and the look asked for, and the app's icon on its front.
static id (*o_file)(id, SEL); static id h_file(id me, SEL c) { id o = owner(me); return o ? titleOf(o) : o_file(me, c); }
static void *shot(id icon, id d) { id i = icon ? S(id, id)(icon, s("prepareImageForDescriptor:"), d) : 0; return i ? S(void *)(i, s("CGImage")) : 0; }
static id draw(id me, SEL sel, id d) { id who = objc_getAssociatedObject(me, &okey); if (!who || !d) return 0; id plain = objc_getAssociatedObject(me, &ikey), r = 0; double z = S(Two)(d, s("size")).x, k = S(double)(d, s("scale")); unsigned long n = z * k + .5; if (n < 1 || n > 2048) return 0;
  void *pool = S(id)((id)objc_getClass("NSAutoreleasePool"), s("new")); id e = S(id)(d, s("copy")), a = S(id, id)(S(id)((id)objc_getClass("ISIcon"), s("alloc")), s("initWithBundleIdentifier:"), who); S(void, Two)(e, s("setSize:"), (Two){ z * .42, z * .42 }); void *f = shot(plain, d), *g = shot(a, e);
  if (f) { void *sp = CGColorSpaceCreateDeviceRGB(), *c = sp ? CGBitmapContextCreate(0, n, n, 8, n * 4, sp, 1) : 0; if (sp) CGColorSpaceRelease(sp); if (c) { CGContextSetInterpolationQuality(c, 3); CGContextDrawImage(c, (Box){ 0, 0, n, n }, f); double w = n * .42; if (g) CGContextDrawImage(c, (Box){ (n - w) / 2, n * .23, w, w }, g);
      void *m = CGBitmapContextCreateImage(c); CGContextRelease(c); if (m) { r = S(id, void *, double)(S(id)((id)objc_getClass("IFImage"), s("alloc")), s("initWithCGImage:scale:"), m, k); CGImageRelease(m); } } }
  S(void)(a, s("release")); S(void)(e, s("release")); S(void)((id)pool, s("drain")); return r ? S(id)(r, s("autorelease")) : 0; }
Class objc_allocateClassPair(Class, const char *, size_t); void objc_registerClassPair(Class);
static id face(id o, id plain) { if (!plain) return 0; while (__sync_lock_test_and_set(&olk, 1)) usleep(200); static Class k;
  if (!k) { k = objc_allocateClassPair(objc_getClass("ISImageBagIcon"), "iDroidAppFolderIcon", 0); class_addMethod(k, s("_generateImageWithDescriptor:"), (IMP)Sgn(draw), "@24@0:8@16"); class_addMethod(k, s("_remoteGenerateImageWithDescriptor:"), (IMP)Sgn(draw), "@24@0:8@16"); objc_registerClassPair(k); }
  id icon = objc_getAssociatedObject(o, &ikey); if (!icon) { id i = S(id, id)(S(id)((id)k, s("alloc")), s("initWithImages:"), S(id)((id)objc_getClass("NSArray"), s("array"))); objc_setAssociatedObject(i, &okey, whoOf(o), 0x301); objc_setAssociatedObject(i, &ikey, plain, 0x301); objc_setAssociatedObject(o, &ikey, i, 0x301); icon = S(id)(i, s("autorelease")); }
  __sync_lock_release(&olk); return icon; }
static id (*o_face)(id, SEL), (*o_small)(id, SEL); static id h_face(id me, SEL c) { id o = owner(me); id r = o_face(me, c); return whoOf(o) ? face(o, r) : r; } static id h_small(id me, SEL c) { id o = owner(me); return whoOf(o) ? face(o, o_face(me, s("folderIcon"))) : o_small(me, c); }
// Other apps' containers are closed to this app. The home screen, which is not confined, hands it a pass, left in the app's own container where no other app can read it.
char *sandbox_extension_issue_file(const char *, const char *, unsigned); long sandbox_extension_consume(const char *);
#define PASS "Library/Caches/iDroidPass"
static void hand(void *x) { void *pool = S(id)((id)objc_getClass("NSAutoreleasePool"), s("new")); id p = S(id, id)((id)objc_getClass("LSApplicationProxy"), s("applicationProxyForIdentifier:"), S(id, const char *)((id)objc_getClass("NSString"), s("stringWithUTF8String:"), "com.apple.DocumentsApp")), u = p ? S(id)(p, s("dataContainerURL")) : 0;
  const char *d = u ? S(const char *)(S(id)(u, s("path")), s("UTF8String")) : 0; char *t = d ? sandbox_extension_issue_file("com.apple.app-sandbox.read-write", "/private/var/mobile/Containers", 0) : 0;
  if (t && strlen(d) < 900) { char a[1100], b[1100]; snprintf(a, sizeof a, "%s/" PASS ".new", d); snprintf(b, sizeof b, "%s/" PASS, d); FILE *f = fopen(a, "w"); if (f) { fprintf(f, "%s", t); fclose(f); chmod(a, 0600); rename(a, b); } }
  if (t) free(t); else if (++tries < 30) dispatch_after_f(dispatch_time(0, 2000000000), dispatch_get_global_queue(17, 0), 0, hand); S(void)((id)pool, s("drain")); }
static void take(void) { const char *h = getenv("HOME"); char b[1100], t[2048]; if (!h) return; snprintf(b, sizeof b, "%s/" PASS, h); FILE *f = fopen(b, "r"); if (!f) return; if (fgets(t, sizeof t, f)) { long r = sandbox_extension_consume(t); if (LOGF) { FILE *g = fopen(LOGF, "a"); if (g) { fprintf(g, "pass %ld\n", r); fclose(g); } } } fclose(f); }
// File name extensions are shown unless the user turned "Show All Filename Extensions" off in View Options: only the default changes, nothing is written.
static void extensions(void) {
  id *k = dlsym((void *)-2, "DOCUserDefaultsForceShowFilenameExtensionsKey"), d = S(id)((id)objc_getClass("NSUserDefaults"), s("standardUserDefaults")); if (!k || !*k || !d) return;
  S(void, id)(d, s("registerDefaults:"), S(id, id, id)((id)objc_getClass("NSDictionary"), s("dictionaryWithObject:forKey:"), S(id, BOOL)((id)objc_getClass("NSNumber"), s("numberWithBool:"), 1), *k));
}
static void start(void *x) { static int turn; if (!objc_getClass("FIDSNode") || !objc_getClass("Files.BrowserSceneDelegate")) { if (++turn < 100) dispatch_after_f(dispatch_time(0, 50000000), dispatch_get_main_queue(), 0, start); return; }
  take(); extensions();
  name = S(id, const char *)(S(id)((id)objc_getClass("NSString"), s("alloc")), s("initWithUTF8String:"), LOCAL);
  o_id = hook("FINode", "providerDomainID", h_id); o_dom = hook("FINode", "cachedDomain", h_dom); o_doma = hook("FINode", "cachedDomain:", h_doma);
  for (int i = 0; i < 1; ++i) { zq[i] = dispatch_queue_create("idroid.sizes", 0); dispatch_set_target_queue(zq[i], dispatch_get_global_queue(17, 0)); } recall(); o_size = hook("FINode", "fileSize", h_size);
  o_count = hook("FINode", "childItemCount", h_count); o_loc = hook("NSBundle", "localizedStringForKey:value:table:", h_loc); if (class_getInstanceMethod(objc_getClass("NSBundle"), s("localizedStringForKey:value:table:localizations:"))) o_loc4 = hook("NSBundle", "localizedStringForKey:value:table:localizations:", h_loc4);
  o_perm = hook("FIDSNode", "nodePermissions:", h_perm); o_perme = hook("FIDSNode", "nodePermissions:error:", h_perme); o_trashNode = hook("FIMoveToTrashOperation", "trashNodeForNode:", h_trashNode); o_relPath = hookClass("FIPutBackOperation", "relativePathTo:", h_relPath); o_origParent = hookClass("FIPutBackOperation", "originalParentFrom:to:", h_origParent); o_prov = hook("DOCFullDocumentManagerViewController", "provideContainerControllerAt:from:isUserInteraction:isBrowsingTrash:", h_prov); o_title = hook("FINode", "displayName", h_title); o_file = hook("FINode", "filename", h_file); o_face = hook("FINode", "folderIcon", h_face); o_small = hook("FINode", "simplifiedFolderIcon", h_small); enter(); o_up = hook("FIDSNode", "parent", h_up); o_fup = hook("FIDSNode", "fileParent", h_fup); o_it = hook("FIDSNode", "iteratorWithOptions:", h_it);
}
// Not at once: when the loader brings this in, the app's own frameworks are not set up yet.
__attribute__((constructor)) static void init(void) {
  if (!strcmp(getprogname(), "SpringBoard")) { dispatch_after_f(dispatch_time(0, 3000000000), dispatch_get_global_queue(17, 0), 0, hand); return; }
  o_again = hook("DOCConfiguration", "restoreLastVisitedLocation", h_again); o_ctx = hook("UISceneConnectionOptions", "URLContexts", h_ctx); o_last = hook("UISceneSession", "stateRestorationActivity", h_last); o_open = hook("Files.BrowserSceneDelegate", "scene:openURLContexts:", h_open); o_conn = hook("Files.BrowserSceneDelegate", "scene:willConnectToSession:options:", h_conn); // a link can come with the launch
  dispatch_async_f(dispatch_get_main_queue(), 0, start);
}
