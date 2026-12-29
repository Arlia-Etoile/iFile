// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Safe regular-file inspection (O_NONBLOCK|O_NOFOLLOW + fstat), atomic temp+fsync+fcopyfile save,
// first-save backup cache (<= 8 files / <= 64 MB), and explicit in-place confirmation for hardlinks / metadata failure.
#pragma once
#include "core_base.h"
#include "../fixed.h"

struct fo_stat64 {
  int dev;
  unsigned short mode, nlink;
  unsigned long ino;
  unsigned uid, gid;
  int rdev, pad;
  long t[8]; // atime(0,1), mtime(2,3), ctime(4,5), birthtime(6,7)
  long long size, blocks;
  int blksize, flags;
  char extra[40];
};

int open(const char *, int, ...);
int openat(int, const char *, int, ...);
int close(int);
int fstat(int, struct fo_stat64 *);
int lstat(const char *, struct fo_stat64 *);
int stat(const char *, struct fo_stat64 *);
int fsync(int);
int ftruncate(int, long long);
int fcopyfile(int, int, void *, unsigned);
int futimes(int, const void *);
int unlinkat(int, const char *, int);
int renameat(int, const char *, int, const char *);
int mkdir(const char *, unsigned short);
long pwrite(int, const void *, size_t, long long);
long pread(int, void *, size_t, long long);
long write(int, const void *, size_t);
long readlink(const char *, char *, size_t);
char *realpath(const char *, char *);
char *getenv(const char *);
unsigned geteuid(void);
unsigned arc4random(void);
void *opendir(const char *);
int closedir(void *);

struct fo_dirent {
  unsigned long ino, off;
  unsigned short reclen, namlen;
  unsigned char type;
  char name[1024];
};
struct fo_dirent *fo_readdir(void *) __asm("_readdir");

#define FO_O_RDONLY    0x0000
#define FO_O_WRONLY    0x0001
#define FO_O_RDWR      0x0002
#define FO_O_NONBLOCK  0x0004
#define FO_O_NOFOLLOW  0x0100
#define FO_O_CREAT     0x0200
#define FO_O_TRUNC     0x0400
#define FO_O_EXCL      0x0800
#define FO_O_DIRECTORY 0x100000
#define FO_O_CLOEXEC   0x1000000

typedef enum {
  FO_RO_NONE = 0,
  FO_RO_PROTECTED = 1,
  FO_RO_PERM = 2,
  FO_RO_BIG = 3
} fo_ro_why;

typedef enum {
  FO_INSPECT_OK = 0,
  FO_INSPECT_NOACCESS = 1,
  FO_INSPECT_DIR = 2,
  FO_INSPECT_SYMLINK = 3,
  FO_INSPECT_FIFO = 4,
  FO_INSPECT_SPECIAL = 5,
  FO_INSPECT_CHANGED = 6
} fo_inspect_rc;

typedef enum {
  FO_SAVE_OK = 0,
  FO_SAVE_READONLY = 1,
  FO_SAVE_CHANGED = 2,
  FO_SAVE_BACKUP_FAIL = 3,
  FO_SAVE_NEED_INPLACE_LINK = 4,
  FO_SAVE_NEED_INPLACE_META = 5,
  FO_SAVE_WRITE_FAIL = 6,
  FO_SAVE_RESTORED = 7,
  FO_SAVE_RESTORE_FAIL = 8,
  FO_SAVE_BUSY = 9,
  FO_SAVE_REFUSED = 10
} fo_save_rc;

typedef struct {
  int fd;
  int backed;
  struct fo_stat64 st;
  char orig_path[1024];
  char real_path[1024];
  fo_ro_why ro;
} fo_file;

static int fo_stat_same(const struct fo_stat64 *a, const struct fo_stat64 *b) {
  return a->dev == b->dev && a->ino == b->ino && a->size == b->size &&
         a->t[2] == b->t[2] && a->t[3] == b->t[3] &&
         a->t[4] == b->t[4] && a->t[5] == b->t[5] &&
         a->nlink == b->nlink && a->mode == b->mode;
}

static int fo_dirfd_safe(const char *p) {
  if (!p || *p != '/') return -1;
  int d = open("/", FO_O_RDONLY | FO_O_DIRECTORY | FO_O_NOFOLLOW | FO_O_CLOEXEC);
  if (d < 0) return -1;
  const char *s = p + 1;
  while (*s) {
    while (*s == '/') s++;
    if (!*s) break;
    char seg[256];
    int n = 0;
    while (*s && *s != '/') {
      if (n >= 255) { close(d); return -1; }
      seg[n++] = *s++;
    }
    seg[n] = 0;
    if (!n || !strcmp(seg, ".") || !strcmp(seg, "..")) { close(d); return -1; }
    int next = openat(d, seg, FO_O_RDONLY | FO_O_DIRECTORY | FO_O_NOFOLLOW | FO_O_NONBLOCK | FO_O_CLOEXEC);
    close(d);
    if (next < 0) return -1;
    d = next;
  }
  return d;
}

static int fo_is_protected_path(const char *real_p) {
  if (!real_p || real_p[0] != '/') return 1;
  char low[1024];
  size_t n = strlen(real_p);
  if (n >= sizeof low) return 1;
  for (size_t i = 0; i <= n; ++i) low[i] = (char)fo_lower((unsigned char)real_p[i]);
  if (bootPath(real_p) || bootPath(low)) return 1;
  // Also protect system/sensitive areas outside /private/var/mobile, /private/var/containers, Android
  if (under(low, "/private/var/keychains") || under(low, "/private/var/keybags") ||
      under(low, "/private/var/db") || under(low, "/private/var/jb") ||
      under(low, "/private/var/preferences") || under(low, "/private/var/root") || strstr(low, "/.jbroot"))
    return 1;
  if (!(under(low, "/private/var/mobile") || under(low, "/private/var/containers") ||
        under(low, "/private/var/tmp") || under(low, ANDROID)))
    return 1;
  return 0;
}

static void fo_file_close(fo_file *f) {
  if (!f) return;
  if (f->fd >= 0) close(f->fd);
  memset(f, 0, sizeof *f);
  f->fd = -1;
}

static fo_inspect_rc fo_file_open(const char *path, fo_file *out) {
  memset(out, 0, sizeof *out);
  out->fd = -1;
  if (!path || !path[0] || strlen(path) >= sizeof out->orig_path) return FO_INSPECT_NOACCESS;
  struct fo_stat64 lst;
  if (lstat(path, &lst)) return FO_INSPECT_NOACCESS;
  switch (lst.mode & 0170000) {
    case 0040000: return FO_INSPECT_DIR;
    case 0120000: return FO_INSPECT_SYMLINK;
    case 0010000: return FO_INSPECT_FIFO;
    case 0100000: break;
    default: return FO_INSPECT_SPECIAL;
  }
  char rp[1024];
  if (!realpath(path, rp) || strlen(rp) >= sizeof out->real_path) return FO_INSPECT_NOACCESS;
  const char *sl = strrchr(rp, '/');
  if (!sl || !sl[1]) return FO_INSPECT_NOACCESS;
  char parent[1024];
  size_t plen = (size_t)(sl - rp);
  if (!plen) { parent[0] = '/'; parent[1] = 0; }
  else { memcpy(parent, rp, plen); parent[plen] = 0; }

  int dfd = fo_dirfd_safe(parent);
  if (dfd < 0) return FO_INSPECT_NOACCESS;
  int fd = openat(dfd, sl + 1, FO_O_RDONLY | FO_O_NONBLOCK | FO_O_NOFOLLOW | FO_O_CLOEXEC);
  close(dfd);
  if (fd < 0) return FO_INSPECT_NOACCESS;

  struct fo_stat64 fst;
  if (fstat(fd, &fst) || (fst.mode & 0170000) != 0100000 || !fo_stat_same(&lst, &fst) || fst.size < 0) {
    close(fd);
    return FO_INSPECT_CHANGED;
  }
  out->fd = fd;
  out->st = fst;
  snprintf(out->orig_path, sizeof out->orig_path, "%s", path);
  snprintf(out->real_path, sizeof out->real_path, "%s", rp);

  if (fo_is_protected_path(rp)) out->ro = FO_RO_PROTECTED;
  // UF_TRACKED records document identity, not write protection.
  else if (fst.uid != geteuid() || (fst.flags & ~0x40) || access(rp, 2)) out->ro = FO_RO_PERM;
  else if (fst.size > 32 * (long long)FO_MB) out->ro = FO_RO_BIG;
  else out->ro = FO_RO_NONE;
  return FO_INSPECT_OK;
}

static int fo_write_all(int fd, const uint8_t *p, size_t n) {
  size_t off = 0;
  while (off < n) {
    long w = write(fd, p + off, n - off);
    if (w <= 0) return 0;
    off += (size_t)w;
  }
  return 1;
}

// First-save backup in $HOME/Library/Application Support/iDroidFileOpenBackups (max 8 files, max 64 MB; evicts oldest when full).
static int fo_ensure_backup(fo_file *f) {
  if (f->backed) return 1;
  if (f->st.size > 32 * (long long)FO_MB) return 0;
  const char *home = getenv("HOME");
  if (!home || strlen(home) > 700) return 0;
  char cdir[900], bdir[960], was[960];
  snprintf(cdir, sizeof cdir, "%s/Library/Application Support", home);
  mkdir(cdir, 0755);
  snprintf(bdir, sizeof bdir, "%s/iDroidFileOpenBackups", cdir);
  snprintf(was, sizeof was, "%s/Library/Caches/iDroidFileOpenBackups", home);
  renameat(-2, was, -2, bdir); // iOS may empty Caches
  mkdir(bdir, 0700);
  char rbdir[1024];
  if (!realpath(bdir, rbdir)) return 0;
  int dfd = fo_dirfd_safe(rbdir);
  if (dfd < 0) return 0;

  // Enforce <= 8 files and <= 64 MB by evicting oldest backups if needed
  for (int pass = 0; pass < 16; ++pass) {
    void *dp = opendir(rbdir);
    if (!dp) { close(dfd); return 0; }
    int count = 0;
    long long total = f->st.size;
    char oldest[256]; oldest[0] = 0;
    long oldest_t = 0x7fffffffffffffffL;
    struct fo_dirent *e;
    while ((e = fo_readdir(dp))) {
      if (e->name[0] == '.') continue;
      char fp[1200]; snprintf(fp, sizeof fp, "%s/%s", rbdir, e->name);
      struct fo_stat64 s;
      if (!lstat(fp, &s) && (s.mode & 0170000) == 0100000) {
        count++;
        total += s.size;
        if (s.t[2] < oldest_t) { oldest_t = s.t[2]; snprintf(oldest, sizeof oldest, "%s", e->name); }
      }
    }
    closedir(dp);
    if (count < 8 && total <= 64LL * (long long)FO_MB) break;
    if (!oldest[0]) { close(dfd); return 0; }
    if (pass == 15 || unlinkat(dfd, oldest, 0)) { close(dfd); return 0; }
  }

  char nm[64];
  snprintf(nm, sizeof nm, "%08x-%08x.bak", arc4random(), arc4random());
  int out = openat(dfd, nm, FO_O_WRONLY | FO_O_CREAT | FO_O_EXCL | FO_O_NOFOLLOW | FO_O_CLOEXEC, 0600);
  if (out < 0) { close(dfd); return 0; }
  uint8_t buf[32768];
  int ok = 1;
  for (long long off = 0; off < f->st.size && ok;) {
    size_t chunk = (size_t)(f->st.size - off > (long long)sizeof buf ? (long long)sizeof buf : f->st.size - off);
    ok = (pread(f->fd, buf, chunk, off) == (long)chunk) && fo_write_all(out, buf, chunk);
    off += (long long)chunk;
  }
  ok = ok && !fsync(out);
  close(out);
  if (!ok) unlinkat(dfd, nm, 0);
  else f->backed = 1;
  close(dfd);
  return f->backed;
}

// Keep the affected bytes until a confirmed in-place update reaches disk.
static int fo_pwrite_all(int fd, const uint8_t *p, size_t n, long long off) {
  while (n) {
    long w = pwrite(fd, p, n, off);
    if (w <= 0) return 0;
    p += w; off += w; n -= (size_t)w;
  }
  return 1;
}
static fo_save_rc fo_overwrite(fo_file *f, int fd, const uint8_t *data, size_t len, long long off, int resize) {
  struct fo_stat64 cur;
  size_t before = resize ? (size_t)f->st.size : len;
  uint8_t *undo = malloc(before ? before : 1);
  fo_save_rc result = FO_SAVE_WRITE_FAIL;
  if (!undo || pread(fd, undo, before, off) != (long)before) goto done;
  if (fstat(fd, &cur) || !fo_stat_same(&cur, &f->st)) { result = FO_SAVE_CHANGED; goto done; }
  if (fo_pwrite_all(fd, data, len, off) && (!resize || !ftruncate(fd, (long long)len)) &&
      !fsync(fd) && !fstat(fd, &cur)) {
    f->st = cur;
    result = FO_SAVE_OK;
  } else if (fo_pwrite_all(fd, undo, before, off) && (!resize || !ftruncate(fd, f->st.size)) &&
             !fsync(fd) && !fstat(fd, &cur)) {
    f->st = cur;
    result = FO_SAVE_RESTORED;
  } else {
    f->ro = FO_RO_PERM;
    result = FO_SAVE_RESTORE_FAIL;
  }
done:
  free(undo);
  return result;
}
static fo_save_rc fo_inplace(fo_file *f, int fd, const uint8_t *data, size_t len, long long off, int resize) {
  fo_save_rc rc = fo_overwrite(f, fd, data, len, off, resize);
  return close(fd) && rc == FO_SAVE_OK ? FO_SAVE_WRITE_FAIL : rc;
}

static int fo_file_same(void *x) {
  fo_file *f = x;
  struct fo_stat64 s;
  return !lstat(f->real_path, &s) && fo_stat_same(&s, &f->st);
}
static int fo_is_db(const fo_file *f) {
  char h[16];
  return pread(f->fd, h, 16, 0) == 16 && !memcmp(h, "SQLite format 3", 16);
}
static int fo_db_live(const fo_file *f) {
  static const char *const suffix[] = {"-wal", "-shm", "-journal"};
  char p[1100]; struct fo_stat64 st;
  for (int i = 0; i < 3; i++) {
    snprintf(p, sizeof p, "%s%s", f->real_path, suffix[i]);
    if (!lstat(p, &st)) return 1;
  }
  return 0;
}
// A database is never replaced: whoever has it open would keep the old file. It is written in place while SQLite's lock keeps others out.
static fo_save_rc fo_db_inplace(fo_file *f, int fd, const uint8_t *data, size_t len, long long off, int resize) {
  fo_sql_db *lock;
  if (!fo_sql_lock(f->real_path, &lock)) { close(fd); return FO_SAVE_BUSY; }
  fo_save_rc rc = fo_file_same(f) ? FO_SAVE_OK : FO_SAVE_CHANGED;
  uint8_t n[4];
  if (rc == FO_SAVE_OK && lock && !resize) {
    // The change counter tells connections that are open but idle to drop the pages they remember.
    if (pread(fd, n, 4, 24) != 4) rc = FO_SAVE_WRITE_FAIL;
    for (int i = 3; i >= 0 && !++n[i]; --i) {}
    if (rc == FO_SAVE_OK && (!fo_pwrite_all(fd, n, 4, 24) || fstat(fd, &f->st))) rc = FO_SAVE_WRITE_FAIL;
  }
  if (rc == FO_SAVE_OK) rc = fo_overwrite(f, fd, data, len, off, resize);
  fo_sql_unlock(lock);
  close(fd); // last: closing any descriptor of the file drops SQLite's locks
  return rc;
}

static fo_save_rc fo_save_cell(fo_file *f, const fo_sql_edit *e, int allow_inplace) {
  if (!f || f->fd < 0 || f->ro != FO_RO_NONE) return FO_SAVE_READONLY;
  if (!fo_file_same(f)) return FO_SAVE_CHANGED;
  if (fo_db_live(f)) return FO_SAVE_BUSY;
  if (f->st.nlink > 1 && !allow_inplace) return FO_SAVE_NEED_INPLACE_LINK;
  if (!fo_ensure_backup(f)) return FO_SAVE_BACKUP_FAIL;
  // f->fd stays open: closing any descriptor of the file would drop SQLite's locks.
  fo_sql_rc rc = fo_sql_change_cell(f->real_path, e, fo_file_same, f);
  if (rc != FO_SQL_DONE) return rc == FO_SQL_BUSY ? FO_SAVE_BUSY : rc == FO_SQL_CHANGED ? FO_SAVE_CHANGED : FO_SAVE_REFUSED;
  if (fstat(f->fd, &f->st)) f->ro = FO_RO_PERM;
  return FO_SAVE_OK;
}

static fo_save_rc fo_save_bytes(fo_file *f, const uint8_t *data, size_t len, int allow_inplace) {
  if (!f || f->fd < 0 || f->ro != FO_RO_NONE) return FO_SAVE_READONLY;
  // Re-verify file hasn't changed since opened
  fo_file fresh;
  if (fo_file_open(f->real_path, &fresh) != FO_INSPECT_OK) return FO_SAVE_CHANGED;
  int same = (fresh.ro == FO_RO_NONE) && fo_stat_same(&f->st, &fresh.st) && !strcmp(f->real_path, fresh.real_path);
  fo_file_close(&fresh);
  if (!same) return FO_SAVE_CHANGED;
  int db = fo_is_db(f);
  if (db && fo_db_live(f)) return FO_SAVE_BUSY;

  if (f->st.nlink > 1 && !allow_inplace) return FO_SAVE_NEED_INPLACE_LINK;
  if (!fo_ensure_backup(f)) return FO_SAVE_BACKUP_FAIL;

  const char *sl = strrchr(f->real_path, '/');
  if (!sl || !sl[1]) return FO_SAVE_CHANGED;
  char parent[1024];
  size_t plen = (size_t)(sl - f->real_path);
  if (!plen) { parent[0] = '/'; parent[1] = 0; }
  else { memcpy(parent, f->real_path, plen); parent[plen] = 0; }
  int dfd = fo_dirfd_safe(parent);
  if (dfd < 0) return FO_SAVE_WRITE_FAIL;

  // In-place path (a database, or the user confirmed after a hard-link or metadata-copy warning)
  if (allow_inplace || db) {
    int wfd = openat(dfd, sl + 1, FO_O_RDWR | FO_O_NOFOLLOW | FO_O_NONBLOCK | FO_O_CLOEXEC);
    close(dfd);
    if (wfd < 0) return FO_SAVE_WRITE_FAIL;
    return db ? fo_db_inplace(f, wfd, data, len, 0, 1) : fo_inplace(f, wfd, data, len, 0, 1);
  }

  // Atomic temp file + fcopyfile(metadata: stat|xattr|acl = 7) + fsync + renameat
  char tmp[64];
  snprintf(tmp, sizeof tmp, ".fo-%08x%08x", arc4random(), arc4random());
  int tfd = openat(dfd, tmp, FO_O_RDWR | FO_O_CREAT | FO_O_EXCL | FO_O_NOFOLLOW | FO_O_CLOEXEC, 0600);
  if (tfd < 0) { close(dfd); return FO_SAVE_WRITE_FAIL; }
  if (!fo_write_all(tfd, data, len)) {
    close(tfd); unlinkat(dfd, tmp, 0); close(dfd);
    return FO_SAVE_WRITE_FAIL;
  }
  struct fo_stat64 ts;
  // COPYFILE_ACL(1) | COPYFILE_STAT(2) | COPYFILE_XATTR(4) = 7
  if (fcopyfile(f->fd, tfd, 0, 7) || (futimes(tfd, 0), fsync(tfd)) || fstat(tfd, &ts) ||
      ts.uid != f->st.uid || ts.gid != f->st.gid || ts.mode != f->st.mode || ts.size != (long long)len) {
    close(tfd); unlinkat(dfd, tmp, 0); close(dfd);
    return FO_SAVE_NEED_INPLACE_META;
  }
  // Final pre-rename check on original
  int chk = openat(dfd, sl + 1, FO_O_RDONLY | FO_O_NOFOLLOW | FO_O_NONBLOCK | FO_O_CLOEXEC);
  struct fo_stat64 cs;
  int ok = (chk >= 0 && !fstat(chk, &cs) && fo_stat_same(&cs, &f->st) && !renameat(dfd, tmp, dfd, sl + 1));
  if (chk >= 0) close(chk);
  if (!ok) { close(tfd); unlinkat(dfd, tmp, 0); close(dfd); return FO_SAVE_CHANGED; }
  close(dfd);
  close(f->fd);
  f->fd = tfd;
  f->st = ts;
  if (fstat(f->fd, &f->st)) f->ro = FO_RO_PERM;
  return FO_SAVE_OK;
}

// Streams a fixed-length byte patch into an atomic temp copy (works on large files with 32 KB buffer!).
static fo_save_rc fo_save_patch(fo_file *f, uint64_t off, const uint8_t *patch, size_t plen_bytes, int allow_inplace) {
  if (!f || f->fd < 0 || f->ro != FO_RO_NONE) return FO_SAVE_READONLY;
  if (!patch || !plen_bytes || off > (uint64_t)f->st.size || plen_bytes > (uint64_t)f->st.size - off) return FO_SAVE_WRITE_FAIL;
  int db = fo_is_db(f);
  if (!db && !allow_inplace && f->st.size <= 4 * (long long)FO_MB) {
    uint8_t *buf = (uint8_t *)malloc((size_t)f->st.size);
    if (!buf) return FO_SAVE_WRITE_FAIL;
    if (pread(f->fd, buf, (size_t)f->st.size, 0) != f->st.size) { free(buf); return FO_SAVE_WRITE_FAIL; }
    memcpy(buf + off, patch, plen_bytes);
    fo_save_rc rc = fo_save_bytes(f, buf, (size_t)f->st.size, allow_inplace);
    free(buf);
    return rc;
  }
  // Recheck before a streamed copy or a confirmed in-place patch.
  fo_file fresh;
  if (fo_file_open(f->real_path, &fresh) != FO_INSPECT_OK) return FO_SAVE_CHANGED;
  int same = (fresh.ro == FO_RO_NONE) && fo_stat_same(&f->st, &fresh.st) && !strcmp(f->real_path, fresh.real_path);
  fo_file_close(&fresh);
  if (!same) return FO_SAVE_CHANGED;
  if (db && fo_db_live(f)) return FO_SAVE_BUSY;
  if (f->st.nlink > 1 && !allow_inplace) return FO_SAVE_NEED_INPLACE_LINK;
  if (!fo_ensure_backup(f)) return FO_SAVE_BACKUP_FAIL;

  const char *sl = strrchr(f->real_path, '/');
  char parent[1024];
  size_t pl = (size_t)(sl - f->real_path);
  memcpy(parent, f->real_path, pl); parent[pl] = 0;
  int dfd = fo_dirfd_safe(parent);
  if (dfd < 0) return FO_SAVE_WRITE_FAIL;
  if (allow_inplace || db) {
    int wfd = openat(dfd, sl + 1, FO_O_RDWR | FO_O_NOFOLLOW | FO_O_NONBLOCK | FO_O_CLOEXEC);
    close(dfd);
    if (wfd < 0) return FO_SAVE_WRITE_FAIL;
    return db ? fo_db_inplace(f, wfd, patch, plen_bytes, (long long)off, 0) : fo_inplace(f, wfd, patch, plen_bytes, (long long)off, 0);
  }
  char tmp[64]; snprintf(tmp, sizeof tmp, ".fo-%08x%08x", arc4random(), arc4random());
  int tfd = openat(dfd, tmp, FO_O_RDWR | FO_O_CREAT | FO_O_EXCL | FO_O_NOFOLLOW | FO_O_CLOEXEC, 0600);
  if (tfd < 0) { close(dfd); return FO_SAVE_WRITE_FAIL; }
  uint8_t buf[32768];
  int ok = 1;
  for (uint64_t pos = 0; pos < (uint64_t)f->st.size && ok;) {
    size_t chunk = (size_t)((uint64_t)f->st.size - pos > sizeof buf ? sizeof buf : (uint64_t)f->st.size - pos);
    if (pread(f->fd, buf, chunk, (long long)pos) != (long)chunk) { ok = 0; break; }
    // Apply overlap with [off, off + plen_bytes)
    uint64_t a = pos > off ? pos : off;
    uint64_t b = (pos + chunk) < (off + plen_bytes) ? (pos + chunk) : (off + plen_bytes);
    if (a < b) memcpy(buf + (a - pos), patch + (a - off), (size_t)(b - a));
    if (!fo_write_all(tfd, buf, chunk)) { ok = 0; break; }
    pos += chunk;
  }
  struct fo_stat64 ts;
  if (!ok || fcopyfile(f->fd, tfd, 0, 7) || (futimes(tfd, 0), fsync(tfd)) || fstat(tfd, &ts) || ts.size != f->st.size ||
      ts.uid != f->st.uid || ts.gid != f->st.gid || ts.mode != f->st.mode) {
    close(tfd); unlinkat(dfd, tmp, 0); close(dfd);
    return ok ? FO_SAVE_NEED_INPLACE_META : FO_SAVE_WRITE_FAIL;
  }
  int chk = openat(dfd, sl + 1, FO_O_RDONLY | FO_O_NOFOLLOW | FO_O_NONBLOCK | FO_O_CLOEXEC);
  struct fo_stat64 cs;
  int ren = (chk >= 0 && !fstat(chk, &cs) && fo_stat_same(&cs, &f->st) && !renameat(dfd, tmp, dfd, sl + 1));
  if (chk >= 0) close(chk);
  if (!ren) { close(tfd); unlinkat(dfd, tmp, 0); close(dfd); return FO_SAVE_CHANGED; }
  close(dfd);
  close(f->fd); f->fd = tfd; f->st = ts;
  if (fstat(tfd, &f->st)) f->ro = FO_RO_PERM;
  return FO_SAVE_OK;
}
