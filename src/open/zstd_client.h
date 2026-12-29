// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include "../jbroot.h"
int posix_spawn_file_actions_init(void **);
int posix_spawn_file_actions_destroy(void **);
int posix_spawn_file_actions_adddup2(void **, int, int);
int posix_spawn(int *, const char *, void **, void **, char *const *, char *const *);
int waitpid(int, int *, int);
char *getenv(const char *);
int mkstemp(char *);
int unlink(const char *);
long long lseek(int, long long, int);
long pread(int, void *, size_t, long long);
static int fo_z_temp(void) {
  char name[1024];
  const char *dir = getenv("TMPDIR");
  if (!dir || strlen(dir) > 950) return -1;
  snprintf(name, sizeof name, "%s/fo-z-XXXXXX", dir);
  int fd = mkstemp(name);
  if (fd < 0) return -1;
  if (unlink(name) || fd < 3) { close(fd); return -1; }
  return fd;
}
static fo_arc_status fo_zstd_child(const uint8_t *in, size_t n, size_t limit, uint8_t **out, size_t *len) {
  char tool[1100], lib[1100];
  char *args[] = {(char *)jb_path("/usr/libexec/iDroidFileZstd", tool, sizeof tool), (char *)jb_path("/usr/lib/libzstd.1.dylib", lib, sizeof lib), 0}, *env[] = {0};
  void *actions = 0;
  int src = fo_z_temp(), dst = fo_z_temp(), pid = -1, status = 0;
  fo_arc_status rc = FO_ARC_ERR;
  size_t hdr[] = {n, limit}, size = 0;
  if (src < 0 || dst < 0 || write(src, hdr, sizeof hdr) != sizeof hdr ||
      write(src, in, n) != (long)n || lseek(src, 0, 0) || posix_spawn_file_actions_init(&actions)) goto done;
  if (posix_spawn_file_actions_adddup2(&actions, src, 0) ||
      posix_spawn_file_actions_adddup2(&actions, dst, 1) ||
      posix_spawn(&pid, args[0], &actions, 0, args, env)) { rc = FO_ARC_UNSUPPORTED; goto done; }
  int r;
  do { r = waitpid(pid, &status, 0); } while (r < 0 && errno == 4);
  if (r != pid || (status & 127)) goto done;
  if (status) { rc = status == 768 ? FO_ARC_TOO_LARGE : status == 512 ? FO_ARC_UNSUPPORTED : FO_ARC_ERR; goto done; }
  if (pread(dst, &size, sizeof size, 0) != sizeof size || size > limit) goto done;
  uint8_t *buf = malloc(size ? size : 1);
  if (!buf || pread(dst, buf, size, sizeof size) != (long)size) { free(buf); goto done; }
  *out = buf; *len = size; rc = FO_ARC_OK;
done:
  if (actions) posix_spawn_file_actions_destroy(&actions);
  if (src >= 0) close(src);
  if (dst >= 0) close(dst);
  return rc;
}
