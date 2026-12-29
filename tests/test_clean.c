// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The clean-up list's scan, on a tree of its own: what goes and what stays.
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#define CL_HOST_TEST
#include "../src/cleanlist.h"
#include <assert.h>

static char root[200]; static int bad;
static void put(const char *p, const char *data, size_t n) {
  char b[600], c[700]; snprintf(b, sizeof b, "%s/%s", root, p); snprintf(c, sizeof c, "mkdir -p \"$(dirname '%s')\"", b); assert(!system(c));
  FILE *f = fopen(b, "wb"); assert(f); fwrite(data, 1, n, f); fclose(f);
}
static void want(const char *p, int there) {
  char b[600]; snprintf(b, sizeof b, "%s/%s", root, p); int is = !access(b, F_OK);
  if (is != there) { printf("FAIL %s %s\n", p, is ? "is still there" : "is gone"); bad = 1; } else printf("ok   %s %s\n", p, there ? "stays" : "goes");
}
#define APP "mobile/Containers/Data/Application/00000000-0000-0000-0000-000000000001/"
#define OPEN "mobile/Containers/Data/Application/00000000-0000-0000-0000-000000000002/"
#define GROUP "mobile/Containers/Shared/AppGroup/00000000-0000-0000-0000-000000000003/"
#define ONE "mobile/Containers/Data/Application/00000000-0000-0000-0000-000000000004/"
static int docs(const char *d) { return strstr(d, "000000000001") != 0; } // the first app shows its Documents to nobody

int main(void) {
  static const char *const go[] = {
    APP "tmp/a", APP "Library/Caches/a", APP "Library/Application Support/V/P/Q/Cache/a", APP "Library/Logs/x/a", APP "Documents/logs/a", GROUP "Library/Caches/a", GROUP "Logs/a",
    "root/Library/Caches/a", "root/Library/Logs/a", "wireless/Library/Logs/a", "installd/Library/Logs/a", "jb/tmp/a", "jb/var/log/a", "jb/var/cache/a",
    "log/a", "logs/a", "tmp/a", "mobile/Library/Logs/a", "mobile/Library/Service/x/y/tmp/a"
  };
  static const char *const stay[] = {
    OPEN "Documents/Logs/trip", GROUP "roots/default/data/var/log/a", GROUP "projects/app/logs/a", APP "Library/Application Support/work/.git/logs/HEAD",
    APP "Library/Application Support/work/logs/a", APP "Library/bare/HEAD", APP "Library/bare/objects/a", APP "Library/bare/refs/a", APP "Library/bare/logs/a",
    APP "Library/vm/bin/a", APP "Library/vm/etc/a", APP "Library/vm/usr/a", APP "Library/vm/tmp/a", OPEN "Documents/My/Cache/find", APP "Library/Preferences/tmp/a", APP "Documents/a", APP "Library/Caches/iDroidPass",
    APP "Library/Caches/iDroidFileOpenBackups/1.bak", APP "Library/Caches/ldb/CURRENT", APP "Library/Caches/ldb/MANIFEST-1", APP "Library/Caches/ldb/1.ldb",
    APP "Library/Caches/s/default.store", APP "Library/Caches/s/default.store-wal", APP "Library/Caches/s/x.realm",
    "mobile/Library/Application Support/FileProvider/u/tmp/up", "mobile/Library/Mobile Documents/c/tmp/a", "mobile/Library/SMS/tmp/a", "jb/usr/lib/cache/a", "jb/var/lib/a", "db/x/tmp/a"
  };
  strcpy(root, "/tmp/cleantestXXXXXX"); assert(mkdtemp(root)); cl_var_root = root; cl_private_docs = docs;
  char page[4096] = "SQLite format 3";
  for (int late = 0; late < 2; ++late) {
    cl_ahead = late ? 7200 : 0;
    for (unsigned i = 0; i < sizeof go / sizeof *go; ++i) put(go[i], "x", 1);
    for (unsigned i = 0; i < sizeof stay / sizeof *stay; ++i) put(stay[i], "x", 1);
    put(APP "Library/Caches/noname", page, sizeof page); page[0] = 'x'; put(APP "Library/Caches/big", page, sizeof page); page[0] = 'S';
    char l[700]; snprintf(l, sizeof l, "mkdir -p %s/elsewhere %s/tmp/empty; echo x > %s/elsewhere/a; ln -sfn %s/elsewhere %s/tmp/link; touch -d 2001-01-01 %s/tmp/a", root, root, root, root, root, root); assert(!system(l));
    sc_result r = { 0 }; cl_clean_all_apps(1, 1, 1, &r); cl_clean_system(1, 1, 1, &r);
    printf("-- %s\n", late ? "two hours on" : "just made");
    for (unsigned i = 0; i < sizeof go / sizeof *go; ++i) want(go[i], !late);
    for (unsigned i = 0; i < sizeof stay / sizeof *stay; ++i) want(stay[i], 1);
    want(APP "Library/Caches/noname", 1); want(APP "Library/Caches/big", !late); want("tmp/empty", !late); want("elsewhere/a", 1); want("tmp", 1); want(APP "tmp", 1);
    printf("failed %u, freed %ld\n", r.failed, r.freed);
  }
  // One app's cache, cleared by itself: everything in the usual places, and with care in what is only called so.
  cl_ahead = 0; put(ONE "tmp/new", "x", 1); put(ONE "Library/Caches/new.db", "x", 1); put(ONE "Library/App/logs/new", "x", 1); put(ONE "Library/App/cache/s.sqlite", "x", 1); put(ONE "Library/App/cache/old", "x", 1);
  sc_result q = { 0 }; char w[300]; snprintf(w, sizeof w, "/private/var/%.*s", (int)strlen(ONE) - 1, ONE); cl_scan_container(w, 7, cl_spare, &q); puts("-- one app");
  want(ONE "tmp/new", 0); want(ONE "Library/Caches/new.db", 0); want(ONE "Library/App/logs/new", 1); want(ONE "Library/App/cache/s.sqlite", 1); want(ONE "Library/App/cache/old", 1);
  cl_ahead = 7200; cl_scan_container(w, 7, cl_spare, &q); want(ONE "Library/App/cache/old", 0); want(ONE "Library/App/cache/s.sqlite", 1);
  if (cl_allowed("/private/var/mobile/Containers/Data/Application/u/Library/Caches/iDroidFileOpenBackups") || cl_allowed("/private/var/jb/tmp") || !cl_allowed("/private/var/idroid/android/Download/x")) { puts("FAIL cl_allowed"); bad = 1; }
  char c[300]; snprintf(c, sizeof c, "find %s -delete", root); if (system(c)) bad = 1;
  puts(bad ? "FAILED" : "all ok"); return bad;
}
