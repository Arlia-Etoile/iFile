// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Shared viewer state, unsaved/background draft guard, safe save dialogs,
// and Text / JSON / XML / Log / Hex / Mach-O / Font viewers.
#pragma once

struct fo_open_req {
  char path[1024];
  int kind;
};

static BOOL fo_zh;
static id fo_str(const char *c) {
  id r = [C(NSString) stringWithUTF8String:c ? c : ""];
  return r ? r : @"";
}
#define L(en, cn) fo_str(fo_zh ? (cn) : (en))

static id fo_top_vc(void) {
  id w = [[C(UIApplication) sharedApplication] windows], r = 0;
  for (unsigned long i = 0; i < [w count]; ++i)
    if (!r || [N(w, i) isKeyWindow]) r = [N(w, i) rootViewController];
  id p;
  while ((p = [r presentedViewController])) r = p;
  return r;
}

static void fo_say(id title, id msg) {
  id a = [C(UIAlertController) alertControllerWithTitle:title message:msg preferredStyle:1];
  [a addAction:[C(UIAlertAction) actionWithTitle:L("OK", "好") style:1 handler:0]];
  [fo_top_vc() presentViewController:a animated:1 completion:0];
}

typedef void (*fo_prompt_fn)(const char *text, void *ctx);
struct fo_prompt_ctx {
  id alert;
  fo_prompt_fn fn;
  void *ctx;
};
static void fo_prompt_ok(struct fo_blk *b, id act) {
  (void)act;
  struct fo_prompt_ctx *pc = (struct fo_prompt_ctx *)b->ctx;
  if (!pc) return;
  id tf = [[pc->alert textFields] firstObject];
  id s = tf ? [tf text] : @"";
  s = [[s copy] autorelease];
  const char *u = s ? [s UTF8String] : "";
  fo_prompt_fn fn = pc->fn;
  void *ctx = pc->ctx;
  [pc->alert release];
  free(pc);
  if (fn) fn(u ? u : "", ctx);
}
static void fo_prompt_cancel(struct fo_blk *b, id act) {
  (void)act;
  struct fo_prompt_ctx *pc = (struct fo_prompt_ctx *)b->ctx;
  if (!pc) return;
  [pc->alert release];
  free(pc);
}
static void fo_prompt(id title, id msg, id initial, fo_prompt_fn fn, void *ctx) {
  struct fo_prompt_ctx *pc = (struct fo_prompt_ctx *)calloc(1, sizeof *pc);
  if (!pc) return;
  id a = [C(UIAlertController) alertControllerWithTitle:title message:msg preferredStyle:1];
  [a addTextFieldWithConfigurationHandler:0];
  id tf = [[a textFields] firstObject];
  if (initial && tf) [tf setText:initial];
  pc->alert = [a retain];
  pc->fn = fn;
  pc->ctx = ctx;
  [a addAction:[C(UIAlertAction) actionWithTitle:L("Cancel", "取消") style:1 handler:(id)fo_blk_make((void *)fo_prompt_cancel, pc, 0)]];
  [a addAction:[C(UIAlertAction) actionWithTitle:L("OK", "确定") style:0 handler:(id)fo_blk_make((void *)fo_prompt_ok, pc, 0)]];
  [fo_top_vc() presentViewController:a animated:1 completion:0];
}

typedef void (*fo_confirm_fn)(void *ctx);
static void fo_confirm_go(struct fo_blk *b, id act) {
  (void)act;
  fo_confirm_fn fn = (fo_confirm_fn)b->tag;
  if (fn) fn(b->ctx);
}
static void fo_confirm(id title, id msg, id ok_title, int destructive, fo_confirm_fn fn, void *ctx) {
  id a = [C(UIAlertController) alertControllerWithTitle:title message:msg preferredStyle:1];
  [a addAction:[C(UIAlertAction) actionWithTitle:L("Cancel", "取消") style:1 handler:0]];
  [a addAction:[C(UIAlertAction) actionWithTitle:ok_title style:destructive ? 2 : 0 handler:(id)fo_blk_make((void *)fo_confirm_go, ctx, (long)fn)]];
  [fo_top_vc() presentViewController:a animated:1 completion:0];
}

static id fo_ro_label(fo_ro_why w) {
  switch (w) {
    case FO_RO_PROTECTED: return L("Protected path · read only", "受保护路径 · 只读");
    case FO_RO_PERM:      return L("No write permission · read only", "无写入权限 · 只读");
    case FO_RO_BIG:       return L("Large file · read only", "大文件 · 只读");
    default:              return 0;
  }
}

static id fo_inspect_err(fo_inspect_rc rc, const char *path) {
  if (rc == FO_INSPECT_DIR) return L("This is a folder, not a file.", "这是文件夹，不是普通文件。");
  if (rc == FO_INSPECT_SYMLINK) {
    char t[1024]; long n = readlink(path, t, sizeof t - 1);
    if (n > 0) { t[n] = 0; return [L("This is a symbolic link to:\n", "这是符号链接，指向：\n") stringByAppendingString:fo_str(t)]; }
    return L("This is a symbolic link.", "这是符号链接。");
  }
  if (rc == FO_INSPECT_FIFO) return L("This is a pipe (FIFO) and cannot be opened.", "这是命名管道（FIFO），不能直接打开。");
  if (rc == FO_INSPECT_SPECIAL) return L("This is a device or special file and cannot be opened.", "这是设备或特殊文件，不能打开。");
  if (rc == FO_INSPECT_CHANGED) return L("The file changed or is unreadable.", "文件已变动或无法读取。");
  return L("Cannot read this file (missing or no permission).", "无法读取这个文件（不存在或没有权限）。");
}

// --- Active modal viewer session ---
static struct {
  int open;
  int busy;
  char draft[160];
  int dirty;
  fo_kind kind;
  fo_file file;
  id nav;
  id root_vc;
  id tv;
  id spin;
  // Text editor state
  id original_text;
  id raw_text;     // unformatted original for JSON/XML pretty toggle
  int pretty_on;
  int enc;
  int nl_style;
  uint8_t bom[4];
  int bom_len;
  int text_big;
  int64_t text_off;
  size_t text_used;
  int wrap;
  double font_pt;
  // Hex viewer state
  uint64_t hex_off;
  // Mach-O state
  char *macho_ent;
  // Plist editor state
  id pl_root;
  unsigned long pl_fmt; // 1=OpenStep, 100=XML, 200=Binary
  int pl_ro;
  // SQLite state
  fo_sql_db *sql_db;
  fo_sql_table *sql_tables;
  size_t sql_ntables;
  // Archive state
  uint8_t *arc_raw;
  size_t arc_raw_len, member;
  fo_arc_list arc_list;
  volatile int arc_cancel;
  // Pending save buffer for in-place confirmation
  uint8_t *pend_data;
  size_t pend_len;
  int pend_is_patch;
  uint64_t pend_off;
  int pend_is_plist;
} FO;

static void fo_present_viewer(const char *path, int kind);
static void fo_open_plist_vc(void);
static void fo_open_sqlite_vc(void);
static void fo_open_archive_vc(void);
static void fo_load_text_chunk(int64_t off, int enc_hint, int aligned);
static void fo_load_hex_page(uint64_t off);
static void fo_load_macho_bg(void *x);
static void fo_load_font_bg(void *x);
static void fo_switch_viewer(fo_kind k);
static void fo_refresh_text_chrome(void);
static void md_buttons(void);

static int fo_is_dirty_now(void) {
  if (FO.dirty) return 1;
  if (FO.pretty_on && FO.original_text && FO.raw_text) return ![FO.raw_text isEqual:FO.original_text];
  if (FO.original_text && FO.tv && !FO.pretty_on && ![[FO.tv text] isEqual:FO.original_text]) return 1;
  return 0;
}

// Match drafts to the exact file revision. Never restore over a changed file.
static void fo_draft_key(void) {
  struct fo_stat64 *s = &FO.file.st;
  snprintf(FO.draft, sizeof FO.draft, "Open-%x-%lx-%lx-%lx-%lx-%lx-%d.draft",
           (unsigned)s->dev, s->ino, s->t[2], s->t[3], s->t[4], s->t[5], FO.member ? (int)FO.member + 1 : FO.kind == FO_PLIST);
}
static int fo_draft_dir(void) {
  const char *home = getenv("HOME");
  if (!home || strlen(home) > 800 || !FO.draft[0]) return -1;
  char dir[1024];
  snprintf(dir, sizeof dir, "%s/Library", home);
  int fd = fo_dirfd_safe(dir);
  if (fd < 0) return -1;
  mkdirat(fd, "iDroidFileOpenDrafts", 0700);
  int sub = openat(fd, "iDroidFileOpenDrafts", FO_O_RDONLY | FO_O_DIRECTORY | FO_O_NOFOLLOW | FO_O_CLOEXEC);
  close(fd);
  return sub;
}
static void fo_clear_draft(void) {
  int dir = fo_draft_dir();
  if (dir >= 0) { unlinkat(dir, FO.draft, 0); close(dir); }
}
static id fo_read_draft(int plist) {
  int dir = fo_draft_dir();
  if (dir < 0) return 0;
  int fd = openat(dir, FO.draft, FO_O_RDONLY | FO_O_NOFOLLOW | FO_O_NONBLOCK | FO_O_CLOEXEC);
  close(dir);
  if (fd < 0) return 0;
  struct fo_stat64 st;
  id result = 0;
  if (!fstat(fd, &st) && (st.mode & 0170000) == 0100000 && st.uid == geteuid() &&
      st.size >= 0 && st.size <= 8 * (long long)FO_MB) {
    size_t n = (size_t)st.size;
    uint8_t *p = malloc(n + 1);
    if (p && pread(fd, p, n, 0) == (long)n) {
      if (!plist) result = [[C(NSString) alloc] initWithBytes:p length:n encoding:4];
      else if (fo_plist_bounded(p, n) == FO_PL_BPLIST) {
        id data = [C(NSData) dataWithBytes:p length:n];
        id obj = [C(NSPropertyListSerialization) propertyListWithData:data options:2 format:0 error:0];
        if ([obj isKindOfClass:C(NSDictionary)] || [obj isKindOfClass:C(NSArray)]) result = [obj retain];
      }
    }
    free(p);
  }
  close(fd);
  return result;
}
static void fo_save_draft_if_dirty(void) {
  if (!FO.open || !fo_is_dirty_now() || FO.file.ro != FO_RO_NONE) return;
  id data = 0;
  if (FO.pl_root && !FO.pl_ro)
    data = [C(NSPropertyListSerialization) dataWithPropertyList:FO.pl_root format:200 options:0 error:0];
  else if (FO.original_text && FO.tv)
    data = [(FO.pretty_on ? FO.raw_text : [FO.tv text]) dataUsingEncoding:4];
  if (!data || [data length] > 8 * FO_MB) return;
  int dir = fo_draft_dir();
  if (dir < 0) return;
  char tmp[64];
  snprintf(tmp, sizeof tmp, ".draft-%08x%08x", arc4random(), arc4random());
  int fd = openat(dir, tmp, FO_O_WRONLY | FO_O_CREAT | FO_O_EXCL | FO_O_NOFOLLOW | FO_O_CLOEXEC, 0600);
  if (fd >= 0) {
    int ok = fo_write_all(fd, [data bytes], [data length]) && !fsync(fd);
    if (close(fd) || !ok || renameat(dir, tmp, dir, FO.draft)) unlinkat(dir, tmp, 0);
  }
  close(dir);
}

static void fo_reset_viewer_state(void) {
  FO.arc_cancel = 1;
  [FO.original_text release]; FO.original_text = 0;
  [FO.raw_text release]; FO.raw_text = 0;
  [FO.pl_root release]; FO.pl_root = 0;
  if (FO.sql_tables) { fo_sql_free_tables(FO.sql_tables, FO.sql_ntables); FO.sql_tables = 0; FO.sql_ntables = 0; }
  if (FO.sql_db) { fo_sql_close(FO.sql_db); FO.sql_db = 0; }
  fo_arc_free(&FO.arc_list);
  FO.member = 0; free(FO.arc_raw); FO.arc_raw = 0; FO.arc_raw_len = 0;
  free(FO.macho_ent); FO.macho_ent = 0;
  free(FO.pend_data); FO.pend_data = 0; FO.pend_len = 0;
  FO.dirty = 0; FO.pretty_on = 0;
}

static void fo_session_reset(void) {
  fo_reset_viewer_state();
  FO.draft[0] = 0;
  fo_file_close(&FO.file);
  [FO.spin release]; FO.spin = 0;
  [FO.nav release]; FO.nav = 0;
  FO.root_vc = 0; FO.tv = 0;
  FO.open = 0; FO.busy = 0;
}

static void fo_do_close(void *ctx) {
  (void)ctx;
  fo_clear_draft();
  id n = FO.nav;
  if (n) [n dismissViewControllerAnimated:1 completion:0];
  fo_session_reset();
}

static void fo_close_tapped(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (FO.busy) return;
  if (fo_is_dirty_now()) {
    fo_confirm(L("Unsaved Changes", "有未保存的修改"),
               L("Discard your changes and close?", "要放弃未保存的修改并关闭吗？"),
               L("Discard", "放弃"), 1, fo_do_close, 0);
  } else {
    fo_do_close(0);
  }
}

static id fo_close_btn(void) {
  id a = [C(UIAction) actionWithTitle:L("Back", "返回") image:[C(UIImage) systemImageNamed:@"chevron.left"] identifier:0 handler:(id)fo_blk_make((void *)fo_close_tapped, 0, 0)];
  return [[[C(UIBarButtonItem) alloc] initWithPrimaryAction:a] autorelease];
}

static id fo_tool_act(id title, id icon, void *fn, void *ctx, long tag) {
  return [C(UIAction) actionWithTitle:title image:icon ? [C(UIImage) systemImageNamed:icon] : 0 identifier:0 handler:(id)fo_blk_make(fn, ctx, tag)];
}

static id fo_bar_btn(id title, id icon, void *fn, void *ctx, long tag) {
  return [[[C(UIBarButtonItem) alloc] initWithPrimaryAction:fo_tool_act(title, icon, fn, ctx, tag)] autorelease];
}

static id fo_bar_menu_btn(id icon, id children) {
  id m = [C(UIMenu) menuWithTitle:@"" image:0 identifier:0 options:0 children:children];
  return [[[C(UIBarButtonItem) alloc] initWithImage:[C(UIImage) systemImageNamed:icon] menu:m] autorelease];
}

static void fo_act_share(struct fo_blk *b, id act) {
  (void)b; (void)act;
  const char *p = FO.file.real_path[0] ? FO.file.real_path : FO.file.orig_path;
  if (!p || !p[0]) return;
  id u = [C(NSURL) fileURLWithPath:fo_str(p)];
  if (!u) return;
  id avc = [[[C(UIActivityViewController) alloc] initWithActivityItems:[C(NSArray) arrayWithObject:u] applicationActivities:0] autorelease];
  id pop = [avc popoverPresentationController];
  if (pop && FO.root_vc) [pop setSourceView:[FO.root_vc view]];
  [fo_top_vc() presentViewController:avc animated:1 completion:0];
}

static void fo_act_copy_path(struct fo_blk *b, id act) {
  (void)b; (void)act;
  const char *p = FO.file.orig_path[0] ? FO.file.orig_path : FO.file.real_path;
  if (!p || !p[0]) return;
  [[C(UIPasteboard) generalPasteboard] setString:fo_str(p)];
  fo_say(L("Path Copied", "已复制路径"), fo_str(p));
}

static void fo_fmt_mode(unsigned short m, char out[10]) {
  static const char bits[9] = "rwxrwxrwx";
  for (int i = 0; i < 9; ++i) out[i] = (m & (1u << (8 - i))) ? bits[i] : '-';
  out[9] = 0;
}

static const char *fo_viewer_name(fo_kind k) {
  if (fo_zh) {
    switch (k) {
      case FO_MD:      return "Markdown";
      case FO_TEXT:    return "文本";
      case FO_PLIST:   return "属性列表";
      case FO_HEX:     return "十六进制";
      case FO_SQLITE:  return "SQLite 数据库";
      case FO_JSON:    return "JSON";
      case FO_XML:     return "XML";
      case FO_LOG:     return "日志";
      case FO_ARCHIVE: return "压缩包";
      case FO_PKG:     return "安装包";
      case FO_MACHO:   return "Mach-O 二进制";
      case FO_FONT:    return "字体预览";
      default:         return "文件";
    }
  }
  switch (k) {
    case FO_MD:      return "Markdown";
    case FO_TEXT:    return "Text";
    case FO_PLIST:   return "Property List";
    case FO_HEX:     return "Hex";
    case FO_SQLITE:  return "SQLite";
    case FO_JSON:    return "JSON";
    case FO_XML:     return "XML";
    case FO_LOG:     return "Log";
    case FO_ARCHIVE: return "Archive";
    case FO_PKG:     return "Package";
    case FO_MACHO:   return "Mach-O";
    case FO_FONT:    return "Font";
    default:         return "File";
  }
}

static void fo_act_file_info(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (FO.file.fd < 0 && !FO.file.orig_path[0]) {
    fo_say(L("File Info", "文件信息"), L("Loading file details…", "正在加载文件信息…"));
    return;
  }
  char perms[10]; fo_fmt_mode(FO.file.st.mode, perms);
  id sz = [C(NSByteCountFormatter) stringFromByteCount:FO.file.st.size countStyle:0];
  id dt = [C(NSDate) dateWithTimeIntervalSince1970:(double)FO.file.st.t[2]];
  id mtime = dt ? [C(NSDateFormatter) localizedStringFromDate:dt dateStyle:2 timeStyle:2] : @"";
  const char *ro = FO.file.ro == FO_RO_PROTECTED ? (fo_zh ? "只读（受保护路径）" : "Read only (protected path)")
                 : FO.file.ro == FO_RO_PERM ? (fo_zh ? "只读（无写入权限）" : "Read only (no write permission)")
                 : FO.file.ro == FO_RO_BIG ? (fo_zh ? "只读（超过 32 MB）" : "Read only (> 32 MB)")
                 : (fo_zh ? "可编辑（保存前自动备份）" : "Editable (backs up before saving)");
  char buf[2400];
  int n = snprintf(buf, sizeof buf,
                   fo_zh ? "类型：%s\n大小：%s（%lld 字节）\n权限：%04o (%s)\n属主：%u:%u · 硬链接：%u\n修改时间：%s\n状态：%s\n路径：%s"
                         : "Viewer: %s\nSize: %s (%lld bytes)\nMode: %04o (%s)\nOwner: %u:%u · Links: %u\nModified: %s\nStatus: %s\nPath: %s",
                   fo_viewer_name(FO.kind), sz ? [sz UTF8String] : "0 B", FO.file.st.size,
                   (unsigned)(FO.file.st.mode & 07777u), perms,
                   FO.file.st.uid, FO.file.st.gid, (unsigned)FO.file.st.nlink,
                   mtime ? [mtime UTF8String] : "", ro,
                   FO.file.orig_path[0] ? FO.file.orig_path : FO.file.real_path);
  if (n > 0 && (size_t)n < sizeof buf && FO.file.real_path[0] && strcmp(FO.file.orig_path, FO.file.real_path))
    snprintf(buf + n, sizeof buf - (size_t)n, fo_zh ? "\n真实路径：%s" : "\nReal Path: %s", FO.file.real_path);
  fo_say([fo_str(FO.file.orig_path) lastPathComponent], fo_str(buf));
}

static void fo_switch_viewer_act(struct fo_blk *b, id act) {
  (void)act;
  fo_switch_viewer((fo_kind)b->tag);
}

static id fo_title_menu(struct fo_blk *b, id sug) {
  (void)b; (void)sug;
  id items = [C(NSMutableArray) array];
  char hdr[160];
  if (FO.file.fd >= 0) {
    id sz = [C(NSByteCountFormatter) stringFromByteCount:FO.file.st.size countStyle:0];
    snprintf(hdr, sizeof hdr, "%s · %s%s", fo_viewer_name(FO.kind), sz ? [sz UTF8String] : "",
             FO.file.ro != FO_RO_NONE ? (fo_zh ? " · 只读" : " · Read Only") : "");
  } else {
    snprintf(hdr, sizeof hdr, "%s", fo_zh ? "正在加载…" : "Loading…");
  }
  if (FO.file.fd >= 0 && !FO.member) {
    id sw = [C(NSMutableArray) array];
    static const fo_kind kinds[] = { FO_TEXT, FO_MD, FO_PLIST, FO_HEX, FO_SQLITE, FO_ARCHIVE, FO_MACHO, FO_FONT };
    static const char *const icons[] = { "doc.text", "text.book.closed", "list.bullet.indent", "number.square", "cylinder.split.1x2", "doc.zipper", "cpu", "textformat" };
    for (unsigned i = 0; i < sizeof kinds / sizeof *kinds; ++i) {
      if (kinds[i] == FO.kind) continue;
      [sw addObject:fo_tool_act(fo_str(fo_viewer_name(kinds[i])), fo_str(icons[i]), (void *)fo_switch_viewer_act, 0, (long)kinds[i])];
    }
    [items addObject:[C(UIMenu) menuWithTitle:L("Open As…", "切换查看方式") image:[C(UIImage) systemImageNamed:@"doc.viewfinder"] identifier:0 options:0 children:sw]];
  }
  [items addObject:fo_tool_act(L("File Info", "文件信息"), @"info.circle", (void *)fo_act_file_info, 0, 0)];
  [items addObject:fo_tool_act(L("Copy Path", "复制路径"), @"doc.on.doc", (void *)fo_act_copy_path, 0, 0)];
  [items addObject:fo_tool_act(L("Share…", "共享…"), @"square.and.arrow.up", (void *)fo_act_share, 0, 0)];
  return [C(UIMenu) menuWithTitle:fo_str(hdr) image:0 identifier:0 options:0 children:items];
}

// Unified Preview-app style navigation bar: circular Back, left-aligned title with dropdown, circular `...` more menu.
static void fo_style_nav(id vc, id title, id subtitle, int is_root, id more_items) {
  if (!vc) return;
  [vc setTitle:title];
  id nav = [vc navigationItem];
  [nav setStyle:2]; // UINavigationItemStyleEditor: left-aligned title + dropdown chevron
  [nav setPrompt:0];
  [nav setSubtitle:subtitle];
  if (is_root) {
    [nav setLeftBarButtonItem:fo_close_btn()];
    [nav setTitleMenuProvider:(id)fo_blk_make((void *)fo_title_menu, 0, 0)];
  }
  id all = [C(NSMutableArray) array];
  if (more_items && [more_items count]) {
    for (unsigned long i = 0; i < [more_items count]; ++i) [all addObject:N(more_items, i)];
  }
  [all addObject:fo_tool_act(L("File Info", "文件信息"), @"info.circle", (void *)fo_act_file_info, 0, 0)];
  [all addObject:fo_tool_act(L("Copy Path", "复制路径"), @"doc.on.doc", (void *)fo_act_copy_path, 0, 0)];
  [nav setRightBarButtonItems:0];
  [nav setRightBarButtonItem:fo_bar_menu_btn(@"ellipsis", all)];
}

// Unified Preview-app style floating glass bottom toolbar: contextual left pill + flexible space + Info & Share right pill.
static void fo_set_toolbar(id vc, id left_items) {
  if (!vc) return;
  id tb = [C(NSMutableArray) array];
  if (left_items && [left_items count]) {
    for (unsigned long i = 0; i < [left_items count]; ++i) [tb addObject:N(left_items, i)];
  }
  [tb addObject:[C(UIBarButtonItem) flexibleSpaceItem]];
  [tb addObject:fo_bar_btn(L("File Info", "文件信息"), @"info.circle", (void *)fo_act_file_info, 0, 0)];
  [tb addObject:fo_bar_btn(L("Share", "共享"), @"square.and.arrow.up", (void *)fo_act_share, 0, 0)];
  [vc setToolbarItems:tb animated:0];
}

static void fo_set_busy(int b) {
  FO.busy = b;
  if (!FO.tv || !FO.spin) return;
  if (b) { [FO.tv addSubview:FO.spin]; [FO.spin startAnimating]; }
  else [FO.spin removeFromSuperview];
}

static void fo_dispatch_kind(fo_kind k) {
  switch (k) {
    case FO_PLIST:   fo_open_plist_vc(); break;
    case FO_HEX:     fo_load_hex_page(0); break;
    case FO_SQLITE:  fo_open_sqlite_vc(); break;
    case FO_ARCHIVE:
    case FO_PKG:     fo_open_archive_vc(); break;
    case FO_MACHO:   fo_set_busy(1); dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_load_macho_bg); break;
    case FO_FONT:    fo_set_busy(1); dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_load_font_bg); break;
    case FO_LOG:     fo_load_text_chunk(FO.file.st.size > 2 * FO_MB ? fo_tail_offset(FO.file.st.size, 65536) : 0, 0, 0); break;
    case FO_MD:
    case FO_JSON:
    case FO_XML:
    case FO_TEXT:
    default:         fo_load_text_chunk(0, 0, 0); break;
  }
}

static void fo_switch_viewer(fo_kind k) {
  if (FO.busy || FO.file.fd < 0) return;
  if (fo_is_dirty_now()) {
    fo_say(L("Unsaved Changes", "有未保存的修改"), L("Save or discard changes before switching viewers.", "切换查看方式前请先保存或放弃修改。"));
    return;
  }
  fo_reset_viewer_state();
  id vc = [[[C(UIViewController) alloc] init] autorelease];
  id tv = [[[C(UITextView) alloc] init] autorelease];
  [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
  [tv setTextColor:[C(UIColor) labelColor]];
  [tv setEditable:0];
  [tv setAutocorrectionType:1];
  [tv setSmartQuotesType:1];
  [tv setSmartDashesType:1];
  [tv setAdjustsFontForContentSizeCategory:1];
  [vc setView:tv];
  fo_style_nav(vc, [fo_str(FO.file.orig_path) lastPathComponent], 0, 1, 0);
  fo_set_toolbar(vc, 0);
  [FO.nav setViewControllers:[C(NSArray) arrayWithObject:vc] animated:0];
  FO.root_vc = vc; FO.tv = tv;
  FO.kind = k;
  fo_draft_key();
  fo_dispatch_kind(k);
}

// --- Common save result handler with hard-link / metadata-failure confirmation ---
static void fo_load_hex_page(uint64_t off);
struct fo_save_res { fo_save_rc rc; };
static void fo_run_save_bg(void *x);
static void fo_confirm_inplace(void *ctx) {
  (void)ctx;
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), (void *)1L, fo_run_save_bg);
}
static void fo_save_done_main(void *x) {
  struct fo_save_res *sr = (struct fo_save_res *)x;
  fo_save_rc rc = sr->rc;
  free(sr);
  fo_set_busy(0);
  if (rc == FO_SAVE_OK) {
    FO.dirty = 0;
    fo_clear_draft();
    fo_draft_key();
    if (!FO.pend_is_patch && !FO.pend_is_plist && FO.tv && !FO.pretty_on) {
      [FO.original_text release];
      FO.original_text = [[FO.tv text] copy];
    }
    free(FO.pend_data); FO.pend_data = 0; FO.pend_len = 0;
    if (FO.member) {
      FO.member = 0;
      [FO.original_text release]; FO.original_text = 0;
      [FO.raw_text release]; FO.raw_text = 0;
      fo_arc_free(&FO.arc_list);
      free(FO.arc_raw); FO.arc_raw = 0; FO.arc_raw_len = 0;
      fo_draft_key();
      fo_open_archive_vc();
      return;
    }
    if (FO.pend_is_plist == 2) {
      fo_sql_close(FO.sql_db); FO.sql_db = 0;
      fo_sql_free_tables(FO.sql_tables, FO.sql_ntables); FO.sql_tables = 0; FO.sql_ntables = 0;
      fo_open_sqlite_vc();
      return;
    }
    if (!FO.pend_is_patch) {
      if (FO.kind == FO_MD) md_buttons();
      else [[FO.root_vc navigationItem] setSubtitle:L("Saved", "已保存")];
    }
    if (FO.pend_is_patch) fo_load_hex_page(FO.pend_off & ~7ULL);
    fo_say(L("Saved", "已保存"), L("Saved. The previous version was backed up.", "已保存，上一版本已备份。"));
    return;
  }
  if (rc == FO_SAVE_NEED_INPLACE_LINK) {
    fo_confirm(L("Hard-Linked File", "硬链接文件"),
               L("This file has multiple hard links. Atomic replacement would break them. Write in place? All links will change. An interrupted write may leave partial data.",
                 "此文件有多个硬链接，原子替换会断开链接。就地写入会更改全部链接的内容，中断时可能只写入一部分。继续吗？"),
               L("Write In Place", "就地写入"), 1, fo_confirm_inplace, 0);
    return;
  }
  if (rc == FO_SAVE_NEED_INPLACE_META) {
    fo_confirm(L("Metadata Could Not Be Preserved", "无法保留全部属性"),
               L("Permissions, xattrs, or ACL could not be copied to the temporary file. An interrupted in-place write may leave partial data. Continue?",
                 "权限、扩展属性或 ACL 无法复制到临时文件，就地写入中断时可能只写入一部分。继续吗？"),
               L("Write In Place", "就地写入"), 1, fo_confirm_inplace, 0);
    return;
  }
  free(FO.pend_data); FO.pend_data = 0; FO.pend_len = 0;
  id msg = rc == FO_SAVE_RESTORED ? L("Write failed. The previous bytes were restored.", "写入失败，已恢复写入前的内容。")
         : rc == FO_SAVE_RESTORE_FAIL ? L("Write and recovery failed. Check the first-save backup before proceeding.", "写入及恢复均失败。请先检查首次保存时的备份。")
         : rc == FO_SAVE_CHANGED ? L("The file changed on disk since you opened it. Not overwritten.", "打开后文件已被改动，为避免覆盖已取消保存。")
         : rc == FO_SAVE_BACKUP_FAIL ? L("Could not create first-save backup copy. Original untouched.", "首次保存前创建备份失败，原文件未改动。")
         : rc == FO_SAVE_BUSY ? L("An app is using this database. Close it and try again.", "有应用正在使用此数据库，请关闭后重试。")
         : rc == FO_SAVE_REFUSED ? L("The database did not accept this value. Nothing was changed.", "数据库未接受此值，内容未改动。")
         : rc == FO_SAVE_READONLY ? L("This file is read only.", "此文件只读。")
         : L("Write failed. If you chose Write In Place, check the file before retrying.", "写入失败。如果选择了就地写入，请先检查文件内容再重试。");
  fo_say(L("Not Saved", "未保存"), msg);
}
static void fo_run_save_bg(void *x) {
  int allow_inplace = (x != 0);
  fo_save_rc rc;
  if (FO.member) {
    size_t n = 0;
    uint8_t *archive = fo_arc_replace(FO.arc_raw, FO.arc_raw_len, &FO.arc_list, FO.member - 1, FO.pend_data, FO.pend_len, &n);
    rc = archive ? fo_save_bytes(&FO.file, archive, n, allow_inplace) : FO_SAVE_WRITE_FAIL;
    free(archive);
  } else if (FO.pend_is_plist == 2) rc = fo_save_cell(&FO.file, (const fo_sql_edit *)FO.pend_data, allow_inplace);
  else if (FO.pend_is_patch) rc = fo_save_patch(&FO.file, FO.pend_off, FO.pend_data, FO.pend_len, allow_inplace);
  else rc = fo_save_bytes(&FO.file, FO.pend_data, FO.pend_len, allow_inplace);
  struct fo_save_res *sr = (struct fo_save_res *)calloc(1, sizeof *sr);
  if (sr) { sr->rc = rc; dispatch_async_f(dispatch_get_main_queue(), sr, fo_save_done_main); }
}
static void fo_save_authorized(void *ctx) {
  (void)ctx;
  FO.file.backed = 0;
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_run_save_bg);
}
static void fo_save_prompt(void *ctx) {
  (void)ctx;
  if (!FO.open || !FO.pend_data) return;
  fo_set_busy(0);
  id warning = FO.pend_is_patch ?
    L("Back up the current version and change these bytes? This may invalidate signatures or damage the file.", "备份当前版本并修改这些字节？这可能使签名失效或损坏文件。") :
    L("Back up the current version and replace the original? If backup fails, nothing will be written.", "备份当前版本并覆盖原件？备份失败时不会写入。");
  if (FO.pend_is_plist == 2) warning = L("Back up the database and change this cell? If backup fails, nothing will be written.", "备份数据库并修改此单元格？备份失败时不会写入。");
  if (FO.member) warning = L("Replace this text entry in the original archive after backup? Editing a signed package may invalidate its signature.", "备份后替换原压缩包中的文本条目？修改已签名的安装包可能使签名失效。");
  fo_confirm([fo_str(FO.file.orig_path) lastPathComponent], warning, L("Back Up & Save", "备份并保存"), 0, fo_save_authorized, 0);
}
static void fo_begin_save(const uint8_t *bytes, size_t len, int is_patch, uint64_t off, int is_plist) {
  if (FO.busy) return;
  free(FO.pend_data);
  FO.pend_data = (uint8_t *)malloc(len ? len : 1);
  if (!FO.pend_data) { fo_say(L("Not Saved", "未保存"), L("Out of memory.", "内存不足。")); return; }
  if (len) memcpy(FO.pend_data, bytes, len);
  FO.pend_len = len;
  FO.pend_is_patch = is_patch;
  FO.pend_off = off;
  FO.pend_is_plist = is_plist;
  [FO.tv resignFirstResponder];
  fo_set_busy(1);
  dispatch_after_f(dispatch_time(0, 350000000), dispatch_get_main_queue(), 0, fo_save_prompt);
}

// --- Text / JSON / XML / Log Viewer & Editor ---
static unsigned long fo_ns_enc(int e) {
  return e == FO_ENC_UTF8 ? 4UL : e == FO_ENC_UTF16LE ? 0x94000100UL : e == FO_ENC_UTF16BE ? 0x90000100UL : 0x80000632UL;
}
static const char *fo_enc_name(int e) {
  return e == FO_ENC_UTF8 ? "UTF-8" : e == FO_ENC_UTF16LE ? "UTF-16LE" : e == FO_ENC_UTF16BE ? "UTF-16BE" : e == FO_ENC_GB18030 ? "GB18030" : "Binary";
}
static void fo_text_apply_layout(void) {
  if (!FO.tv) return;
  [FO.tv setFont:[C(UIFont) monospacedSystemFontOfSize:FO.font_pt weight:0]];
  [[FO.tv textContainer] setWidthTracksTextView:FO.wrap];
  fo_rect b = [FO.tv bounds];
  [[FO.tv textContainer] setSize:(fo_size){ FO.wrap ? (b.size.x > 100 ? b.size.x : 360) : 1000000.0, 10000000.0 }];
}

static void fo_load_text_chunk(int64_t off, int enc_hint, int aligned);


static void fo_act_find_cb(const char *q, void *ctx) {
  (void)ctx;
  if (!q || !*q || !FO.tv) return;
  id s = [FO.tv text], qs = fo_str(q);
  unsigned long sl = [s length];
  fo_range sel = [FO.tv selectedRange];
  unsigned long start = sel.location + sel.length;
  if (start > sl) start = 0;
  // Case-insensitive search (options = 1)
  fo_range hit = [s rangeOfString:qs options:1 range:(fo_range){ start, sl - start }];
  if (hit.location > sl) hit = [s rangeOfString:qs options:1 range:(fo_range){ 0, sl }];
  if (hit.location > sl) fo_say(L("Not Found", "未找到"), qs);
  else { [FO.tv setSelectedRange:hit]; [FO.tv scrollRangeToVisible:hit]; }
}
static void fo_act_find(struct fo_blk *b, id act) {
  (void)b; (void)act;
  fo_prompt(L("Find", "查找"), 0, @"", fo_act_find_cb, 0);
}
static void fo_act_goto_line_cb(const char *s, void *ctx) {
  (void)ctx;
  if (!s || !*s || !FO.tv) return;
  uint64_t ln = 0;
  if (!fo_parse_offset(s, strlen(s), &ln) || !ln) return;
  id txt = [FO.tv text];
  const char *u = [txt UTF8String];
  if (!u) return;
  size_t off = fo_line_offset(u, strlen(u), (size_t)ln);
  if (off == (size_t)-1) { fo_say(L("Line Out of Range", "行号超出范围"), fo_str(s)); return; }
  // Convert UTF-8 byte offset to UTF-16 index for UITextView
  id pre = [[[C(NSString) alloc] initWithBytes:u length:off encoding:4] autorelease];
  unsigned long pos = pre ? [pre length] : 0;
  fo_range r = { pos, 0 };
  [FO.tv setSelectedRange:r];
  [FO.tv scrollRangeToVisible:r];
}
static void fo_act_goto_line(struct fo_blk *b, id act) {
  (void)b; (void)act;
  fo_prompt(L("Go to Line", "跳转行"), L("Enter 1-based line number", "输入行号（从 1 开始）"), @"1", fo_act_goto_line_cb, 0);
}
static void fo_act_wrap(struct fo_blk *b, id act) {
  (void)b; (void)act;
  FO.wrap = !FO.wrap;
  fo_text_apply_layout();
}
static void fo_act_font_cb(const char *s, void *ctx) {
  (void)ctx;
  long v = 0;
  for (const char *p = s; *p >= '0' && *p <= '9'; ++p) v = v * 10 + (*p - '0');
  if (v >= 9 && v <= 40) { FO.font_pt = (double)v; fo_text_apply_layout(); }
}
static void fo_act_font(struct fo_blk *b, id act) {
  (void)b; (void)act;
  char buf[16]; snprintf(buf, sizeof buf, "%.0f", FO.font_pt);
  fo_prompt(L("Font Size (9–40)", "字号（9–40）"), 0, fo_str(buf), fo_act_font_cb, 0);
}
static void fo_act_pretty(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (!FO.tv) return;
  if (FO.pretty_on) {
    FO.pretty_on = 0;
    if (FO.raw_text) [FO.tv setText:FO.raw_text];
    [FO.tv setEditable:FO.original_text != 0];
    fo_refresh_text_chrome();
    return;
  }
  id cur = [FO.tv text];
  const char *u = cur ? [cur UTF8String] : 0;
  if (!u) return;
  fo_buf out; fo_buf_init(&out, 2 * FO_MB);
  int ok = (FO.kind == FO_JSON) ? fo_json_pretty(u, strlen(u), &out)
         : (FO.kind == FO_XML)  ? fo_xml_pretty(u, strlen(u), &out)
         : (fo_json_pretty(u, strlen(u), &out) || (fo_buf_free(&out), fo_buf_init(&out, 2 * FO_MB), fo_xml_pretty(u, strlen(u), &out)));
  if (!ok || !out.data) {
    fo_buf_free(&out);
    fo_say(L("Format Failed", "格式化失败"), L("Not valid JSON or XML.", "不是有效的 JSON 或 XML。"));
    return;
  }
  [FO.raw_text release]; FO.raw_text = [cur copy];
  FO.pretty_on = 1;
  [FO.tv setEditable:0]; // formatting is view-only and never auto-writes back!
  [FO.tv setText:fo_str(out.data)];
  fo_buf_free(&out);
  fo_refresh_text_chrome();
}
static void fo_act_text_save(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (!FO.tv || !FO.original_text || FO.pretty_on) {
    fo_say(L("Read Only", "只读"), FO.pretty_on ? L("Turn off Pretty View before saving.", "请先切回原始文本再保存。") : L("Cannot save.", "无法保存。"));
    return;
  }
  id txt = [FO.tv text];
  id utf8 = [txt dataUsingEncoding:4];
  if (!utf8) { fo_say(L("Encoding Error", "编码错误"), @"UTF-8"); return; }
  const char *u = [utf8 length] ? [utf8 bytes] : "";
  // Restore original newline style (CRLF / CR / LF)
  fo_buf nlbuf; fo_buf_init(&nlbuf, 4 * FO_MB);
  id base = [FO.original_text dataUsingEncoding:4];
  if (!fo_text_preserve_breaks(u, [utf8 length], [base length] ? [base bytes] : "", [base length], FO.nl_style, &nlbuf)) {
    fo_buf_free(&nlbuf);
    fo_say(L("Not Saved", "未保存"), L("Text too large to save.", "文本超出保存上限。"));
    return;
  }
  id nls = [[[C(NSString) alloc] initWithBytes:nlbuf.data ? nlbuf.data : "" length:nlbuf.len encoding:4] autorelease];
  fo_buf_free(&nlbuf);
  id enc_data = [nls dataUsingEncoding:fo_ns_enc(FO.enc)];
  if (!enc_data) {
    fo_say(L("Encoding Error", "编码错误"), L("Text contains characters unsupported by original encoding.", "文本包含原编码无法表示的字符。"));
    return;
  }
  size_t el = [enc_data length], total = (size_t)FO.bom_len + el;
  uint8_t *all = (uint8_t *)malloc(total ? total : 1);
  if (!all) return;
  if (FO.bom_len) memcpy(all, FO.bom, (size_t)FO.bom_len);
  if (el) memcpy(all + FO.bom_len, [enc_data bytes], el);
  fo_begin_save(all, total, 0, 0, 0);
  free(all);
}
static void fo_act_text_page(struct fo_blk *b, id act) {
  (void)act;
  int64_t next = 0;
  if (b->tag == 0) next = 0;
  else if (b->tag == 1) next = FO.text_off > 65536 ? FO.text_off - 65536 : 0;
  else if (b->tag == 2) next = FO.text_off + (int64_t)FO.text_used;
  else next = fo_tail_offset(FO.file.st.size, 65536);
  fo_load_text_chunk(next, FO.enc, b->tag == 2);
}
static void fo_act_switch_hex(struct fo_blk *b, id act) {
  (void)b; (void)act;
  fo_switch_viewer(FO_HEX);
}

static void fo_text_hide_kb(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (FO.tv) [FO.tv resignFirstResponder];
}

static void fo_text_edit(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (FO.busy || !FO.original_text) return;
  if (FO.pretty_on) {
    FO.pretty_on = 0;
    if (FO.raw_text) [FO.tv setText:FO.raw_text];
    [FO.tv setEditable:1];
    fo_refresh_text_chrome();
  }
  [FO.tv becomeFirstResponder];
}

static void fo_refresh_text_chrome(void) {
  if (!FO.root_vc) return;
  int editable = FO.original_text != 0;
  id sub = 0;
  char pr[160];
  if (FO.text_big) {
    snprintf(pr, sizeof pr, fo_zh ? "分段只读 · %lld / %lld B" : "Chunked · %lld / %lld B", (long long)FO.text_off, FO.file.st.size);
    sub = fo_str(pr);
  } else if (FO.pretty_on) {
    sub = L("Formatted · View only", "格式化预览 · 只读");
  } else if (FO.file.ro != FO_RO_NONE) {
    sub = fo_ro_label(FO.file.ro);
  }

  id more = [C(NSMutableArray) array];
  if (editable && !FO.pretty_on) {
    [more addObject:fo_tool_act(L("Save", "保存"), @"square.and.arrow.down", (void *)fo_act_text_save, 0, 0)];
    [more addObject:fo_tool_act(L("Hide Keyboard", "收起键盘"), @"keyboard.chevron.compact.down", (void *)fo_text_hide_kb, 0, 0)];
  }
  [more addObject:fo_tool_act(L("Find", "查找"), @"magnifyingglass", (void *)fo_act_find, 0, 0)];
  [more addObject:fo_tool_act(L("Go to Line", "跳转行"), @"arrow.down.to.line", (void *)fo_act_goto_line, 0, 0)];
  if (!FO.text_big && (FO.kind == FO_JSON || FO.kind == FO_XML || FO.kind == FO_TEXT))
    [more addObject:fo_tool_act(FO.pretty_on ? L("Raw Text", "原始文本") : L("Pretty Format", "格式化查看"), @"text.alignleft", (void *)fo_act_pretty, 0, 0)];
  if (FO.text_big) {
    if (FO.text_off > 0) {
      [more addObject:fo_tool_act(L("First Chunk", "首页"), @"backward.end", (void *)fo_act_text_page, 0, 0)];
      [more addObject:fo_tool_act(L("Previous Chunk", "上一段"), @"chevron.left", (void *)fo_act_text_page, 0, 1)];
    }
    if (FO.text_off + (int64_t)FO.text_used < FO.file.st.size) {
      [more addObject:fo_tool_act(L("Next Chunk", "下一段"), @"chevron.right", (void *)fo_act_text_page, 0, 2)];
      [more addObject:fo_tool_act(L("Tail (End)", "末尾"), @"forward.end", (void *)fo_act_text_page, 0, 3)];
    }
  }
  [more addObject:fo_tool_act(L("Toggle Wrap", "切换自动换行"), @"arrow.turn.down.left", (void *)fo_act_wrap, 0, 0)];
  [more addObject:fo_tool_act(L("Font Size", "字号"), @"textformat.size", (void *)fo_act_font, 0, 0)];
  if (!FO.member) [more addObject:fo_tool_act(L("Hex View", "十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
  fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], sub, 1, more);

  id left = [C(NSMutableArray) array];
  if (editable) {
    [left addObject:fo_bar_btn(L("Edit", "编辑"), @"pencil", (void *)fo_text_edit, 0, 0)];
    if (!FO.pretty_on)
      [left addObject:fo_bar_btn(L("Save", "保存"), @"square.and.arrow.down", (void *)fo_act_text_save, 0, 0)];
  }
  if (!FO.text_big && (FO.kind == FO_JSON || FO.kind == FO_XML)) {
    [left addObject:fo_bar_btn(FO.pretty_on ? L("Raw", "原始") : L("Format", "格式化"), @"text.alignleft", (void *)fo_act_pretty, 0, 0)];
  } else if (FO.text_big) {
    if (FO.text_off > 0) [left addObject:fo_bar_btn(L("Prev", "上一段"), @"chevron.left", (void *)fo_act_text_page, 0, 1)];
    if (FO.text_off + (int64_t)FO.text_used < FO.file.st.size) [left addObject:fo_bar_btn(L("Next", "下一段"), @"chevron.right", (void *)fo_act_text_page, 0, 2)];
    [left addObject:fo_bar_btn(L("Find", "查找"), @"magnifyingglass", (void *)fo_act_find, 0, 0)];
  } else if (!editable) {
    [left addObject:fo_bar_btn(L("Find", "查找"), @"magnifyingglass", (void *)fo_act_find, 0, 0)];
  }
  fo_set_toolbar(FO.root_vc, left);
}

#include "ui_md.h"

struct fo_text_res {
  int ok, enc, bom_len, nl, big, editable;
  uint8_t bom[4];
  int64_t off;
  size_t used;
  id text, draft;
};
static void fo_text_done_main(void *x) {
  struct fo_text_res *r = (struct fo_text_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.tv) { [r->text release]; [r->draft release]; free(r); return; }
  if (!r->ok) {
    [FO.tv setEditable:0];
    [FO.tv setText:L("Cannot decode as text. Switch to Hex Editor.", "无法按文本解码，请改用十六进制查看。")];
    id a = [C(NSMutableArray) array];
    [a addObject:fo_tool_act(L("Open in Hex", "改用十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
    fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], L("Binary", "二进制"), 1, a);
    id left = [C(NSMutableArray) array];
    [left addObject:fo_bar_btn(L("Hex View", "十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
    fo_set_toolbar(FO.root_vc, left);
    [r->text release]; free(r);
    return;
  }
  FO.enc = r->enc; FO.bom_len = r->bom_len; memcpy(FO.bom, r->bom, 4);
  FO.nl_style = r->nl; FO.text_big = r->big; FO.text_off = r->off; FO.text_used = r->used;
  FO.pretty_on = 0;
  [FO.original_text release]; FO.original_text = r->editable ? [r->text copy] : 0;
  [FO.tv setEditable:r->editable];
  [FO.tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [FO.tv setText:r->draft ? r->draft : r->text];
  int recovered = r->draft != 0;
  [r->draft release];
  unsigned long end = FO.kind == FO_LOG && r->off + (int64_t)r->used == FO.file.st.size ? [r->text length] : 0;
  [FO.tv scrollRangeToVisible:(fo_range){ end, 0 }];
  [r->text release];

  if (FO.kind == FO_MD && !r->big) {
    md_render();
  } else {
    fo_refresh_text_chrome();
    if (recovered) [[FO.root_vc navigationItem] setSubtitle:L("Recovered draft · Not saved", "已恢复草稿 · 未保存")];
  }
  free(r);
}

struct fo_text_req { int64_t off; int enc_hint, aligned; }; // aligned: off is known to be the start of a character
static void fo_text_bg(void *x) {
  struct fo_text_req *req = (struct fo_text_req *)x;
  int64_t off = req->off; int enc_hint = req->enc_hint, aligned = req->aligned;
  free(req);
  id pool = [C(NSAutoreleasePool) new];
  struct fo_text_res *r = (struct fo_text_res *)calloc(1, sizeof *r);
  int64_t sz = FO.file.st.size;
  int big = (sz > 2 * (int64_t)FO_MB);
  if (!big || off < 0) off = 0;
  if (off > sz) off = sz;
  size_t len = (big && sz - off > 65536) ? 65536 : (size_t)(sz - off);
  uint8_t *buf = (uint8_t *)malloc(len ? len : 1);
  if (buf && (!len || pread(FO.file.fd, buf, len, off) == (long)len)) {
    int bom = 0, enc = enc_hint, more = sz - off > (int64_t)len;
    size_t lead = 0, used = len;
    id s = len ? 0 : [@"" retain];
    if (off == 0) {
      int e = fo_text_encoding(buf, len, more, &bom);
      if (!enc) enc = e;
    } else if (!enc) {
      uint8_t head[4096];
      long hn = pread(FO.file.fd, head, sizeof head, 0);
      int e = hn > 0 ? fo_text_encoding(head, (size_t)hn, 1, 0) : FO_ENC_BIN;
      if (e == FO_ENC_UTF16LE || e == FO_ENC_UTF16BE) enc = e;
    }
    // If the known encoding does not fit this part, detect it again.
    for (int pass = 0; pass < 2 && !s && len; ++pass) {
      if (pass) enc = FO_ENC_BIN;
      if (off && !aligned) enc = fo_text_chunk(buf, len, off, enc, more, &lead);
      else if (pass) enc = fo_text_encoding(buf, len, more, &bom);
      if (enc == FO_ENC_BIN) continue;
      size_t skip = lead + (size_t)bom;
      for (size_t trim = 0; trim <= (more ? 3 : 0) && trim + skip <= len && !s; ++trim) {
        used = len - trim;
        s = [[C(NSString) alloc] initWithBytes:buf + skip length:used - skip encoding:fo_ns_enc(enc)];
      }
    }
    off += (int64_t)lead;
    used -= lead;
    if (s) {
      r->ok = 1; r->enc = enc; r->bom_len = bom; r->big = big; r->off = off; r->used = used;
      if (bom > 0 && bom <= 4) memcpy(r->bom, buf, (size_t)bom);
      const char *u = [s UTF8String];
      r->nl = u ? fo_text_newline(u, strlen(u)) : FO_NL_LF;
      // Only editable when small, writable, and round-trip encodable
      r->editable = (!big && off == 0 && used == (size_t)sz && FO.file.ro == FO_RO_NONE);
      r->text = s;
      if (r->editable) r->draft = fo_read_draft(0);
      // Auto-pretty JSON/XML view-only if small and user opened specifically as JSON/XML? Keep editable text first and offer Pretty View toggle!
    }
  }
  free(buf);
  [pool release];
  dispatch_async_f(dispatch_get_main_queue(), r, fo_text_done_main);
}
static void fo_load_text_chunk(int64_t off, int enc_hint, int aligned) {
  fo_set_busy(1);
  struct fo_text_req *req = (struct fo_text_req *)calloc(1, sizeof *req);
  if (!req) return;
  req->off = off; req->enc_hint = enc_hint; req->aligned = aligned;
  dispatch_async_f(dispatch_get_global_queue(0, 0), req, fo_text_bg);
}

// --- Hex Viewer & Editor (4 KB on-demand paging, Go to Offset, Find Hex/Text, Edit Bytes) ---
#define FO_HEX_PAGE 4096U

static void fo_hex_goto_cb(const char *s, void *ctx) {
  (void)ctx;
  if (!s || !*s) return;
  uint64_t v = 0;
  if (!fo_parse_offset(s, strlen(s), &v)) {
    fo_say(L("Invalid Offset", "无效偏移"), fo_str(s)); return;
  }
  if (v >= (uint64_t)FO.file.st.size && FO.file.st.size > 0) v = (uint64_t)FO.file.st.size - 1;
  fo_load_hex_page(v & ~7ULL);
}
static void fo_hex_goto(struct fo_blk *b, id act) {
  (void)b; (void)act;
  char buf[32]; snprintf(buf, sizeof buf, "0x%llx", (unsigned long long)FO.hex_off);
  fo_prompt(L("Go to Offset", "跳转偏移"), L("Hex (0x...) or decimal", "十六进制（0x…）或十进制"), fo_str(buf), fo_hex_goto_cb, 0);
}

struct fo_hex_search_req { uint8_t pat[128]; size_t len; int ci_text; uint64_t start; };
struct fo_hex_search_res { int64_t found; };
static void fo_hex_search_done(void *x) {
  struct fo_hex_search_res *r = (struct fo_hex_search_res *)x;
  fo_set_busy(0);
  if (r->found < 0) fo_say(L("Not Found", "未找到"), L("Pattern not found in file.", "文件中未找到匹配内容。"));
  else fo_load_hex_page((uint64_t)r->found & ~7ULL);
  free(r);
}
static void fo_hex_search_bg(void *x) {
  struct fo_hex_search_req *req = (struct fo_hex_search_req *)x;
  int64_t found = -1;
  uint8_t buf[65536 + 128];
  uint64_t pos = req->start;
  uint64_t sz = (uint64_t)FO.file.st.size;
  while (pos < sz) {
    size_t n = (size_t)(sz - pos > 65536 ? 65536 : sz - pos);
    if (pread(FO.file.fd, buf, n, (long long)pos) != (long)n) break;
    int64_t hit = req->ci_text ? fo_find_text_ci(buf, n, (const char *)req->pat, req->len)
                               : fo_find_bytes(buf, n, req->pat, req->len);
    if (hit >= 0) { found = (int64_t)pos + hit; break; }
    if (pos + n >= sz) break;
    pos += (n > req->len ? n - req->len + 1 : n);
  }
  free(req);
  struct fo_hex_search_res *res = (struct fo_hex_search_res *)calloc(1, sizeof *res);
  if (res) { res->found = found; dispatch_async_f(dispatch_get_main_queue(), res, fo_hex_search_done); }
}
static void fo_hex_find_cb(const char *s, void *ctx) {
  int is_text = (ctx != 0);
  if (!s || !*s) return;
  struct fo_hex_search_req *req = (struct fo_hex_search_req *)calloc(1, sizeof *req);
  if (!req) return;
  if (is_text) {
    size_t l = strlen(s); if (l > 128) l = 128;
    memcpy(req->pat, s, l); req->len = l; req->ci_text = 1;
  } else {
    int m = fo_unhex(s, strlen(s), req->pat, sizeof req->pat);
    if (m <= 0) { free(req); fo_say(L("Invalid Hex", "无效十六进制"), L("Enter even number of hex digits (e.g. 62 70 6c 69).", "请输入偶数位十六进制（如 62 70 6c 69）。")); return; }
    req->len = (size_t)m;
  }
  req->start = FO.hex_off;
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), req, fo_hex_search_bg);
}
static void fo_hex_find(struct fo_blk *b, id act) {
  (void)act;
  int is_text = (b->tag != 0);
  fo_prompt(is_text ? L("Find Text in Bytes", "查找文本") : L("Find Hex Bytes", "查找十六进制"),
            is_text ? L("ASCII text (case-insensitive)", "ASCII 文本（不区分大小写）") : L("Hex bytes (e.g. 89 50 4E 47)", "十六进制字节（如 89 50 4E 47）"),
            @"", fo_hex_find_cb, (void *)(long)is_text);
}

static void fo_hex_edit_cb(const char *s, void *ctx) {
  (void)ctx;
  if (!s || !*s) return;
  // Format: "OFFSET=HEXBYTES", e.g. "0x10=41 42"
  const char *eq = strchr(s, '=');
  if (!eq || eq == s || !eq[1]) {
    fo_say(L("Format Error", "格式错误"), L("Use: OFFSET=HEXBYTES (e.g. 0x0=41 42)", "格式：偏移=十六进制字节（如 0x0=41 42）"));
    return;
  }
  uint64_t off = 0;
  if (!fo_parse_offset(s, (size_t)(eq - s), &off)) {
    fo_say(L("Invalid Offset", "无效偏移"), fo_str(s)); return;
  }
  uint8_t patch[256];
  int m = fo_unhex(eq + 1, strlen(eq + 1), patch, sizeof patch);
  if (m <= 0) { fo_say(L("Invalid Hex Bytes", "无效十六进制字节"), fo_str(eq + 1)); return; }
  if (off > (uint64_t)FO.file.st.size || (uint64_t)m > (uint64_t)FO.file.st.size - off) {
    fo_say(L("Out of Bounds", "超出文件长度"), L("Hex edit keeps file length fixed.", "十六进制修改不能改变文件长度。"));
    return;
  }
  fo_begin_save(patch, (size_t)m, 1, off, 0);
}
static void fo_hex_edit(struct fo_blk *b, id act) {
  (void)b; (void)act;
  char buf[32]; snprintf(buf, sizeof buf, "0x%llx=", (unsigned long long)FO.hex_off);
  fo_prompt(L("Edit Bytes (Fixed Length)", "修改字节（不改长度）"),
            L("OFFSET=HEXBYTES (e.g. 0x0=41 42)", "偏移=字节（如 0x0=41 42）"),
            fo_str(buf), fo_hex_edit_cb, 0);
}
static void fo_hex_nav(struct fo_blk *b, id act) {
  (void)act;
  uint64_t next = 0;
  if (b->tag == 0) next = FO.hex_off > FO_HEX_PAGE ? FO.hex_off - FO_HEX_PAGE : 0;
  else next = FO.hex_off + FO_HEX_PAGE;
  if (next < (uint64_t)FO.file.st.size || next == 0) fo_load_hex_page(next);
}

struct fo_hex_res { uint64_t off; size_t len; char *dump; };
static void fo_hex_done_main(void *x) {
  struct fo_hex_res *r = (struct fo_hex_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.tv) { free(r->dump); free(r); return; }
  FO.hex_off = r->off;
  [FO.original_text release]; FO.original_text = 0;
  [FO.tv setEditable:0];
  [FO.tv setFont:[C(UIFont) monospacedSystemFontOfSize:FO.font_pt < 12 ? FO.font_pt : 12.0 weight:0]];
  [[FO.tv textContainer] setWidthTracksTextView:0];
  [[FO.tv textContainer] setSize:(fo_size){ 1000000.0, 10000000.0 }];
  [FO.tv setTextContainerInset:(fo_inset){12, 8, 72, 8}];
  [FO.tv setText:fo_str(r->dump ? r->dump : "")];
  [FO.tv scrollRangeToVisible:(fo_range){ 0, 0 }];
  char pr[160];
  snprintf(pr, sizeof pr, "0x%llx – 0x%llx / %lld B%s",
           (unsigned long long)r->off, (unsigned long long)(r->off + r->len), FO.file.st.size,
           FO.file.ro != FO_RO_NONE ? (fo_zh ? " · 只读" : " · read only") : "");

  id a = [C(NSMutableArray) array];
  if (r->off > 0) [a addObject:fo_tool_act(L("Previous Page", "上一页"), @"chevron.left", (void *)fo_hex_nav, 0, 0)];
  if (r->off + r->len < (uint64_t)FO.file.st.size) [a addObject:fo_tool_act(L("Next Page", "下一页"), @"chevron.right", (void *)fo_hex_nav, 0, 1)];
  [a addObject:fo_tool_act(L("Go to Offset", "跳转偏移"), @"arrow.down.to.line", (void *)fo_hex_goto, 0, 0)];
  [a addObject:fo_tool_act(L("Find Hex", "查找字节"), @"magnifyingglass", (void *)fo_hex_find, 0, 0)];
  [a addObject:fo_tool_act(L("Find Text", "查找文本"), @"text.magnifyingglass", (void *)fo_hex_find, 0, 1)];
  if (FO.file.ro == FO_RO_NONE && FO.file.st.size > 0)
    [a addObject:fo_tool_act(L("Edit Bytes…", "修改字节…"), @"pencil", (void *)fo_hex_edit, 0, 0)];
  fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], fo_str(pr), 1, a);

  id left = [C(NSMutableArray) array];
  if (FO.file.ro == FO_RO_NONE && FO.file.st.size > 0)
    [left addObject:fo_bar_btn(L("Edit Bytes", "修改字节"), @"pencil", (void *)fo_hex_edit, 0, 0)];
  id find_m = [C(NSMutableArray) array];
  [find_m addObject:fo_tool_act(L("Go to Offset", "跳转偏移"), @"arrow.down.to.line", (void *)fo_hex_goto, 0, 0)];
  [find_m addObject:fo_tool_act(L("Find Hex", "查找字节"), @"magnifyingglass", (void *)fo_hex_find, 0, 0)];
  [find_m addObject:fo_tool_act(L("Find Text", "查找文本"), @"text.magnifyingglass", (void *)fo_hex_find, 0, 1)];
  [left addObject:fo_bar_menu_btn(@"magnifyingglass", find_m)];
  if (r->off > 0) [left addObject:fo_bar_btn(L("Prev", "上一页"), @"chevron.left", (void *)fo_hex_nav, 0, 0)];
  if (r->off + r->len < (uint64_t)FO.file.st.size) [left addObject:fo_bar_btn(L("Next", "下一页"), @"chevron.right", (void *)fo_hex_nav, 0, 1)];
  fo_set_toolbar(FO.root_vc, left);
  free(r->dump); free(r);
}
static void fo_hex_bg(void *x) {
  uint64_t off = (uint64_t)(uintptr_t)x;
  uint64_t sz = (uint64_t)FO.file.st.size;
  if (off > sz) off = sz;
  size_t len = (sz - off > FO_HEX_PAGE) ? FO_HEX_PAGE : (size_t)(sz - off);
  uint8_t *buf = (uint8_t *)malloc(len ? len : 1);
  fo_buf out; fo_buf_init(&out, 256 * 1024);
  if (buf && (!len || pread(FO.file.fd, buf, len, (long long)off) == (long)len))
    fo_hex_format(buf, len, off, 8, &out);
  free(buf);
  struct fo_hex_res *r = (struct fo_hex_res *)calloc(1, sizeof *r);
  if (r) { r->off = off; r->len = len; r->dump = out.data; dispatch_async_f(dispatch_get_main_queue(), r, fo_hex_done_main); }
  else fo_buf_free(&out);
}
static void fo_load_hex_page(uint64_t off) {
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), (void *)(uintptr_t)off, fo_hex_bg);
}

// --- Mach-O Read-Only Inspector ---
static void fo_macho_show_ent(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (!FO.macho_ent || !FO.macho_ent[0]) { fo_say(L("Entitlements", "权限声明"), L("No embedded XML entitlements found.", "未发现内嵌 XML 权限声明。")); return; }
  id vc = [[[C(UIViewController) alloc] init] autorelease];
  id tv = [[[C(UITextView) alloc] init] autorelease];
  [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
  [tv setEditable:0];
  [tv setFont:[C(UIFont) monospacedSystemFontOfSize:13.0 weight:0]];
  [tv setText:fo_str(FO.macho_ent)];
  [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [vc setView:tv];
  fo_style_nav(vc, L("Entitlements", "权限声明"), 0, 0, 0);
  fo_set_toolbar(vc, 0);
  [FO.nav pushViewController:vc animated:1];
}
static void fo_macho_strings_done(void *x) {
  char *s = (char *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.nav) { free(s); return; }
  id vc = [[[C(UIViewController) alloc] init] autorelease];
  id tv = [[[C(UITextView) alloc] init] autorelease];
  [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
  [tv setEditable:0];
  [tv setFont:[C(UIFont) monospacedSystemFontOfSize:13.0 weight:0]];
  [tv setText:fo_str(s ? s : "")];
  [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [vc setView:tv];
  fo_style_nav(vc, L("Strings", "字符串"), 0, 0, 0);
  fo_set_toolbar(vc, 0);
  [FO.nav pushViewController:vc animated:1];
  free(s);
}
static void fo_macho_strings_bg(void *x) {
  (void)x;
  size_t lim = FO.file.st.size > 4 * (long long)FO_MB ? 4 * FO_MB : (size_t)FO.file.st.size;
  uint8_t *buf = (uint8_t *)malloc(lim ? lim : 1);
  fo_buf out; fo_buf_init(&out, 512 * 1024);
  if (buf && pread(FO.file.fd, buf, lim, 0) == (long)lim) fo_macho_strings(buf, lim, 5, 2000, &out);
  free(buf);
  dispatch_async_f(dispatch_get_main_queue(), out.data, fo_macho_strings_done);
}
static void fo_macho_show_strings(struct fo_blk *b, id act) {
  (void)b; (void)act;
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_macho_strings_bg);
}

struct fo_macho_res { int ok; char *sum, *ent; };
static void fo_macho_done_main(void *x) {
  struct fo_macho_res *r = (struct fo_macho_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.tv) { free(r->sum); free(r->ent); free(r); return; }
  free(FO.macho_ent); FO.macho_ent = r->ent;
  [FO.tv setEditable:0];
  [FO.tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [FO.tv setText:r->ok && r->sum ? fo_str(r->sum) : L("Not a valid Mach-O binary.", "不是有效的 Mach-O 二进制文件。")];
  id a = [C(NSMutableArray) array];
  if (r->ok) {
    [a addObject:fo_tool_act(L("Entitlements", "权限声明"), @"checkmark.shield", (void *)fo_macho_show_ent, 0, 0)];
    [a addObject:fo_tool_act(L("Strings", "提取字符串"), @"text.quote", (void *)fo_macho_show_strings, 0, 0)];
  }
  if (!FO.member) [a addObject:fo_tool_act(L("Hex View", "十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
  fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], FO.file.ro ? fo_ro_label(FO.file.ro) : 0, 1, a);
  id left = [C(NSMutableArray) array];
  if (r->ok) {
    [left addObject:fo_bar_btn(L("Entitlements", "权限声明"), @"checkmark.shield", (void *)fo_macho_show_ent, 0, 0)];
    [left addObject:fo_bar_btn(L("Strings", "字符串"), @"text.quote", (void *)fo_macho_show_strings, 0, 0)];
  }
  if (FO.file.ro == FO_RO_NONE)
    [left addObject:fo_bar_btn(L("Edit Bytes", "字节编辑"), @"pencil", (void *)fo_act_switch_hex, 0, 0)];
  fo_set_toolbar(FO.root_vc, left);
  free(r->sum); free(r);
}
static void fo_load_macho_bg(void *x) {
  (void)x;
  size_t lim = FO.file.st.size > 32 * (long long)FO_MB ? 32 * FO_MB : (size_t)FO.file.st.size;
  uint8_t *buf = (uint8_t *)malloc(lim ? lim : 1);
  fo_buf sum, ent; fo_buf_init(&sum, 512 * 1024); fo_buf_init(&ent, 256 * 1024);
  int ok = 0;
  if (buf && pread(FO.file.fd, buf, lim, 0) == (long)lim) ok = fo_macho_summary(buf, lim, &sum, &ent);
  free(buf);
  struct fo_macho_res *r = (struct fo_macho_res *)calloc(1, sizeof *r);
  if (r) { r->ok = ok; r->sum = sum.data; r->ent = ent.data; dispatch_async_f(dispatch_get_main_queue(), r, fo_macho_done_main); }
  else { fo_buf_free(&sum); fo_buf_free(&ent); }
}

// --- Font Previewer (via dlopen CoreGraphics + CoreText, toll-free CTFont -> UIFont) ---
struct fo_font_res { int ok; id nsdata; };
static void fo_font_done_main(void *x) {
  struct fo_font_res *r = (struct fo_font_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.root_vc) { [r->nsdata release]; free(r); return; }
  void *cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", 1);
  void *ct = dlopen("/System/Library/Frameworks/CoreText.framework/CoreText", 1);
  void *(*dp_cf)(void *) = cg ? (void *(*)(void *))dlsym(cg, "CGDataProviderCreateWithCFData") : 0;
  void (*dp_rel)(void *) = cg ? (void (*)(void *))dlsym(cg, "CGDataProviderRelease") : 0;
  void *(*gf_mk)(void *) = cg ? (void *(*)(void *))dlsym(cg, "CGFontCreateWithDataProvider") : 0;
  id (*gf_full)(void *) = cg ? (id (*)(void *))dlsym(cg, "CGFontCopyFullName") : 0;
  id (*gf_ps)(void *) = cg ? (id (*)(void *))dlsym(cg, "CGFontCopyPostScriptName") : 0;
  void (*gf_rel)(void *) = cg ? (void (*)(void *))dlsym(cg, "CGFontRelease") : 0;
  id (*ct_mk)(void *, double, void *, void *) = ct ? (id (*)(void *, double, void *, void *))dlsym(ct, "CTFontCreateWithGraphicsFont") : 0;

  void *dp = (r->ok && r->nsdata && dp_cf && gf_mk && ct_mk) ? dp_cf((void *)r->nsdata) : 0;
  void *gf = dp ? gf_mk(dp) : 0;
  if (dp && dp_rel) dp_rel(dp);
  if (!gf) {
    [FO.tv setEditable:0];
    [FO.tv setText:L("Cannot decode font file.", "无法解析此字体文件。")];
    [r->nsdata release]; free(r);
    return;
  }
  id full = gf_full ? [gf_full(gf) autorelease] : 0;
  id ps = gf_ps ? [gf_ps(gf) autorelease] : 0;

  id sc = [[[C(UIScrollView) alloc] initWithFrame:[FO.tv bounds]] autorelease];
  [sc setBackgroundColor:[C(UIColor) systemBackgroundColor]];
  [sc setAutoresizingMask:18];
  double y = 20.0, w = [FO.tv bounds].size.x > 120 ? [FO.tv bounds].size.x - 32.0 : 340.0;

  id hdr = [[[C(UILabel) alloc] initWithFrame:(fo_rect){{16, y}, {w, 60}}] autorelease];
  [hdr setNumberOfLines:0];
  [hdr setTextColor:[C(UIColor) secondaryLabelColor]];
  [hdr setFont:[C(UIFont) systemFontOfSize:14.0 weight:0]];
  id info = full ? full : (ps ? ps : L("Font", "字体"));
  if (ps && full && ![ps isEqual:full]) info = [[info stringByAppendingString:@"\n"] stringByAppendingString:ps];
  [hdr setText:info]; [hdr sizeToFit];
  [sc addSubview:hdr]; y += [hdr frame].size.y + 20.0;

  static const double sizes[] = { 34.0, 24.0, 18.0, 14.0 };
  const char *samples[] = {
    "AaBbCc 0123",
    "The quick brown fox jumps over the lazy dog.",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ\nabcdefghijklmnopqrstuvwxyz\n0123456789 !@#$%^&*()",
    "天地玄黄 宇宙洪荒 永和九年 岁在癸丑 1234567890"
  };
  for (int i = 0; i < 4; ++i) {
    id fnt = [ct_mk(gf, sizes[i], 0, 0) autorelease];
    id lb = [[[C(UILabel) alloc] initWithFrame:(fo_rect){{16, y}, {w, 400}}] autorelease];
    [lb setNumberOfLines:0];
    [lb setTextColor:[C(UIColor) labelColor]];
    if (fnt) [lb setFont:fnt];
    [lb setText:fo_str(samples[i])];
    [lb sizeToFit];
    [sc addSubview:lb];
    y += [lb frame].size.y + 18.0;
  }
  if (gf_rel) gf_rel(gf);
  [sc setContentSize:(fo_size){ w + 32.0, y + 80.0 }];
  [FO.root_vc setView:sc];
  id more = [C(NSMutableArray) array];
  if (!FO.member) [more addObject:fo_tool_act(L("Hex View", "十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
  fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], FO.file.ro ? fo_ro_label(FO.file.ro) : 0, 1, more);
  id left = [C(NSMutableArray) array];
  if (!FO.file.ro) [left addObject:fo_bar_btn(L("Edit Bytes", "字节编辑"), @"pencil", (void *)fo_act_switch_hex, 0, 0)];
  fo_set_toolbar(FO.root_vc, left);
  [r->nsdata release]; free(r);
}
static void fo_load_font_bg(void *x) {
  (void)x;
  struct fo_font_res *r = (struct fo_font_res *)calloc(1, sizeof *r);
  if (FO.file.st.size > 0 && FO.file.st.size <= 32 * (long long)FO_MB) {
    size_t sz = (size_t)FO.file.st.size;
    uint8_t *buf = (uint8_t *)malloc(sz);
    if (buf && pread(FO.file.fd, buf, sz, 0) == (long)sz) {
      r->nsdata = [[C(NSData) alloc] initWithBytesNoCopy:buf length:sz freeWhenDone:1];
      r->ok = (r->nsdata != 0);
    } else free(buf);
  }
  dispatch_async_f(dispatch_get_main_queue(), r, fo_font_done_main);
}
