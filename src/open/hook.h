// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Context menu ("Open As...") integration in Files app, load-order independent with iDroidFilePerm.
// Uses dlsym for ivar_getOffset (zero direct _ivar_ links) and chains UIDeferredMenuElement fulfilledElements.
#pragma once

struct fo_menu_rec {
  struct fo_blk make;
  id orig;
  char path[1024];
};
static struct fo_menu_rec *FO_Q[64];
static unsigned fo_qat;

static id fo_node_of_cell(id cell) {
  static long (*ivar_off)(Ivar);
  if (!ivar_off && !(ivar_off = (long (*)(Ivar))dlsym((void *)-2, "ivar_getOffset"))) return 0;
  Ivar v = cell ? class_getInstanceVariable(object_getClass(cell), "cellContent") : 0;
  id ct = v ? *(id *)((char *)cell + ivar_off(v)) : 0;
  v = ct ? class_getInstanceVariable(object_getClass(ct), "node") : 0;
  id n = v ? *(id *)((char *)ct + ivar_off(v)) : 0;
  Class k = objc_getClass("FINode");
  return n && k && [n isKindOfClass:k] ? n : 0;
}

static void fo_open_dispatch(void *x) {
  struct fo_open_req *req = (struct fo_open_req *)x;
  if (!req) return;
  fo_present_viewer(req->path, req->kind);
  free(req);
}

static void fo_menu_act(struct fo_blk *b, id act) {
  (void)act;
  struct fo_menu_rec *q = (struct fo_menu_rec *)b->ctx;
  if (!q) return;
  struct fo_open_req *req = (struct fo_open_req *)calloc(1, sizeof *req);
  if (!req) return;
  snprintf(req->path, sizeof req->path, "%s", q->path);
  req->kind = (int)b->tag;
  dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), req, fo_open_dispatch);
}

static const char *fo_kind_en(fo_kind k) {
  switch (k) {
    case FO_MD:      return "Markdown";
    case FO_TEXT:    return "Text Editor";
    case FO_PLIST:   return "Property List";
    case FO_HEX:     return "Hex Editor";
    case FO_SQLITE:  return "SQLite Viewer";
    case FO_JSON:    return "JSON Viewer";
    case FO_XML:     return "XML Viewer";
    case FO_LOG:     return "Log Viewer";
    case FO_ARCHIVE: return "Archive Browser";
    case FO_PKG:     return "Package Info";
    case FO_MACHO:   return "Mach-O Inspector";
    case FO_FONT:    return "Font Preview";
    default:         return "Auto";
  }
}
static const char *fo_kind_zh(fo_kind k) {
  switch (k) {
    case FO_MD:      return "Markdown 阅读与编辑";
    case FO_TEXT:    return "文本编辑器";
    case FO_PLIST:   return "属性列表";
    case FO_HEX:     return "十六进制";
    case FO_SQLITE:  return "SQLite 数据库";
    case FO_JSON:    return "JSON 查看器";
    case FO_XML:     return "XML 查看器";
    case FO_LOG:     return "日志查看器";
    case FO_ARCHIVE: return "压缩包浏览";
    case FO_PKG:     return "安装包信息";
    case FO_MACHO:   return "Mach-O 二进制";
    case FO_FONT:    return "字体预览";
    default:         return "自动识别";
  }
}
static id fo_kind_icon(fo_kind k) {
  switch (k) {
    case FO_MD:      return @"text.book.closed";
    case FO_TEXT:    return @"doc.text";
    case FO_PLIST:   return @"list.bullet.indent";
    case FO_HEX:     return @"number.square";
    case FO_SQLITE:  return @"cylinder.split.1x2";
    case FO_JSON:    return @"curlybraces";
    case FO_XML:     return @"chevron.left.forwardslash.chevron.right";
    case FO_LOG:     return @"text.alignleft";
    case FO_ARCHIVE: return @"doc.zipper";
    case FO_PKG:     return @"shippingbox";
    case FO_MACHO:   return @"cpu";
    case FO_FONT:    return @"textformat";
    default:         return @"doc.viewfinder";
  }
}

static fo_kind fo_quick_detect_path(const char *path) {
  struct fo_stat64 st;
  if (lstat(path, &st) || (st.mode & 0170000) != 0100000) return FO_NONE;
  int fd = open(path, FO_O_RDONLY | FO_O_NONBLOCK | FO_O_NOFOLLOW | FO_O_CLOEXEC);
  if (fd < 0) return FO_NONE;
  uint8_t hdr[4096];
  long n = pread(fd, hdr, sizeof hdr, 0);
  close(fd);
  const char *dot = strrchr(path, '.');
  const char *sl = strrchr(path, '/');
  const char *ext = (dot && (!sl || dot > sl)) ? dot + 1 : "";
  return fo_detect(n > 0 ? hdr : 0, n > 0 ? (size_t)n : 0, ext);
}

static id fo_build_open_menu(struct fo_menu_rec *q) {
  struct fo_stat64 st;
  int is_reg = !lstat(q->path, &st) && (st.mode & 0170000) == 0100000;
  id items = [C(NSMutableArray) array];
  if (!is_reg) {
    // Directories / links / special files: single "Inspect" action that reports clear status without hanging
    struct fo_blk *b = fo_blk_make((void *)fo_menu_act, q, -1);
    [items addObject:[C(UIAction) actionWithTitle:L("Inspect", "查看状态") image:[C(UIImage) systemImageNamed:@"info.circle"] identifier:0 handler:(id)b]];
    return [C(UIMenu) menuWithTitle:L("Open As…", "打开为…") image:[C(UIImage) systemImageNamed:@"doc.viewfinder"] identifier:0 options:0 children:items];
  }

  fo_kind best = fo_quick_detect_path(q->path);
  fo_kind order[FO_MD + 1];
  int cnt = 0;
  if (best != FO_NONE) order[cnt++] = best;
  static const fo_kind all[] = {
    FO_TEXT, FO_MD, FO_PLIST, FO_HEX, FO_SQLITE, FO_JSON, FO_XML, FO_LOG, FO_ARCHIVE, FO_PKG, FO_MACHO, FO_FONT
  };
  for (unsigned i = 0; i < sizeof all / sizeof *all; ++i) {
    if (all[i] == best) continue;
    order[cnt++] = all[i];
  }
  for (int i = 0; i < cnt; ++i) {
    fo_kind k = order[i];
    id ttl = L(fo_kind_en(k), fo_kind_zh(k));
    if (i == 0 && best != FO_NONE) ttl = [ttl stringByAppendingString:L(" (Detected)", "（识别）")];
    struct fo_blk *b = fo_blk_make((void *)fo_menu_act, q, (long)k);
    [items addObject:[C(UIAction) actionWithTitle:ttl image:[C(UIImage) systemImageNamed:fo_kind_icon(k)] identifier:0 handler:(id)b]];
  }
  return [C(UIMenu) menuWithTitle:L("Open As…", "打开为…") image:[C(UIImage) systemImageNamed:@"doc.viewfinder"] identifier:0 options:0 children:items];
}

// Inserts item right after anchor icon (Permissions "lock", fallback Get Info "info.circle").
static id fo_insert_after(id m, id a, id icon, int deep) {
  Class M_ = objc_getClass("UIMenu");
  id all = [C(NSMutableArray) arrayWithArray:[m children]];
  for (unsigned long i = 0; i < [all count]; ++i) {
    id g = N(all, i), r;
    if ([g isKindOfClass:M_]) {
      if (deep && (r = fo_insert_after(g, a, icon, deep - 1))) {
        [all replaceObjectAtIndex:i withObject:r];
        return [m menuByReplacingChildren:all];
      }
    } else if ([[[g image] description] containsString:icon]) {
      [all insertObject:a atIndex:i + 1];
      return [m menuByReplacingChildren:all];
    }
  }
  return 0;
}

static int fo_has_open_menu(id list) {
  Class M_ = objc_getClass("UIMenu");
  for (unsigned long i = 0; i < [list count]; ++i) {
    id e = N(list, i);
    if ([[[e image] description] containsString:@"doc.viewfinder"]) return 1;
    if ([e isKindOfClass:M_] && fo_has_open_menu([e children])) return 1;
  }
  return 0;
}

static id fo_inject_into(id list, struct fo_menu_rec *q) {
  if (!list || fo_has_open_menu(list)) return list;
  id om = fo_build_open_menu(q);
  id box = [C(UIMenu) menuWithTitle:@"" image:0 identifier:0 options:1 children:list];
  id r = fo_insert_after(box, om, @"lock", 4);
  if (!r) r = fo_insert_after(box, om, @"info.circle", 4);
  if (r) return [r children];
  id all = [C(NSMutableArray) arrayWithArray:list];
  [all addObject:[C(UIMenu) menuWithTitle:@"" image:0 identifier:0 options:1 children:[C(NSArray) arrayWithObject:om]]];
  return all;
}

// Own static keys (never collide with iDroidFilePerm!).
static char fo_mark_k, fo_done_k, fo_from_k;
static id (*fo_o_full)(id, SEL);
static id fo_h_full(id me, SEL c) {
  id r = fo_o_full(me, c);
  id q = (r && [r count]) ? objc_getAssociatedObject(me, &fo_mark_k) : 0;
  if (!r || !q) return r;
  if (objc_getAssociatedObject(me, &fo_from_k) == r) return objc_getAssociatedObject(me, &fo_done_k);
  id n = fo_inject_into(r, (struct fo_menu_rec *)[q integerValue]);
  objc_setAssociatedObject(me, &fo_done_k, n, 0x301);
  objc_setAssociatedObject(me, &fo_from_k, r, 0x301);
  return n;
}

static id fo_menu_made(struct fo_blk *b, id sug) {
  struct fo_menu_rec *q = (struct fo_menu_rec *)b->ctx;
  id m = q->orig ? fo_call_blk1(q->orig, sug) : 0;
  if (!m) return m;
  id l = [m children];
  id e = [l count] == 1 ? N(l, 0) : 0;
  if (e && fo_o_full && [e isKindOfClass:objc_getClass("UIDeferredMenuElement")]) {
    objc_setAssociatedObject(e, &fo_from_k, 0, 0x301);
    objc_setAssociatedObject(e, &fo_done_k, 0, 0x301);
    objc_setAssociatedObject(e, &fo_mark_k, [C(NSNumber) numberWithInteger:(long)q], 0x301);
    return m;
  }
  return [m menuByReplacingChildren:fo_inject_into(l, q)];
}

typedef struct { double x, y; } fo_pt;
static id (*fo_o_menu)(id, SEL, id, id, fo_pt);
static id fo_h_menu(id me, SEL c, id v, id a, fo_pt p) {
  id r = fo_o_menu(me, c, v, a, p);
  if (!r || [a count] != 1) return r;
  id n = fo_node_of_cell([v cellForItemAtIndexPath:[a firstObject]]);
  id u = n ? [n fileURL] : 0;
  const char *f = u ? [[u path] UTF8String] : 0;
  id o = [r actionProvider];
  if (!f || strlen(f) > 1000 || !o) return r;
  struct fo_menu_rec *q = (struct fo_menu_rec *)calloc(1, sizeof *q);
  if (!q) return r;
  struct fo_menu_rec **slot = &FO_Q[fo_qat++ & 63];
  if (*slot) { [(*slot)->orig release]; (*slot)->orig = 0; }
  *slot = q;
  q->orig = [o retain];
  snprintf(q->path, sizeof q->path, "%s", f);
  fo_fill_blk(&q->make, (void *)fo_menu_made, q, 0);
  [r setActionProvider:(id)&q->make];
  return r;
}

// Optional tap-to-open for Preview-unsupported files (compile-time switch FO_ENABLE_TAP, set to 0 for menu only).
#ifndef FO_ENABLE_TAP
#define FO_ENABLE_TAP 1
#endif
#if FO_ENABLE_TAP
static void (*fo_o_did_select)(id, SEL, id, id);
static void fo_h_did_select(id me, SEL c, id cv, id ip) {
  if (FO.open || [cv isEditing]) { fo_o_did_select(me, c, cv, ip); return; }
  id n = fo_node_of_cell([cv cellForItemAtIndexPath:ip]);
  id u = n ? [n fileURL] : 0;
  const char *f = u ? [[u path] UTF8String] : 0;
  if (f && strlen(f) < 1000) {
    struct fo_stat64 st;
    if (!lstat(f, &st) && (st.mode & 0170000) == 0100000) {
      int fd = open(f, FO_O_RDONLY | FO_O_NONBLOCK | FO_O_NOFOLLOW | FO_O_CLOEXEC);
      if (fd >= 0) {
        uint8_t hdr[4096];
        struct fo_stat64 cur;
        long nr = !fstat(fd, &cur) && fo_stat_same(&st, &cur) ? pread(fd, hdr, sizeof hdr, 0) : -1;
        close(fd);
        const char *dot = strrchr(f, '.'), *sl = strrchr(f, '/');
        const char *ext = (dot && (!sl || dot > sl)) ? dot + 1 : "";
        if (nr >= 0 && fo_should_intercept_tap(nr > 0 ? hdr : 0, nr > 0 ? (size_t)nr : 0, ext)) {
          fo_kind k = fo_detect(nr > 0 ? hdr : 0, nr > 0 ? (size_t)nr : 0, ext);
          [cv deselectItemAtIndexPath:ip animated:1];
          fo_present_viewer(f, (int)k);
          return;
        }
      }
    }
  }
  fo_o_did_select(me, c, cv, ip);
}
#endif
