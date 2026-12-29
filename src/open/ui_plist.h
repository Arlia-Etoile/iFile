// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Interactive Property List tree viewer & editor (XML / bplist00 / OpenStep / .strings / read-only .mobileprovision).
#pragma once

static Class fo_plist_cls;
static char fo_pl_node_k, fo_pl_keys_k;

static int fo_pl_is_bool(id v) {
  if (!v || ![v isKindOfClass:objc_getClass("NSNumber")]) return 0;
  const char *cn = class_getName(object_getClass(v));
  return cn && (strstr(cn, "Boolean") != 0);
}

static id fo_pl_type_summary(id v) {
  if (!v) return @"nil";
  if ([v isKindOfClass:objc_getClass("NSDictionary")]) {
    char b[48]; snprintf(b, sizeof b, fo_zh ? "字典 (%lu 项)" : "Dictionary (%lu items)", (unsigned long)[v count]);
    return fo_str(b);
  }
  if ([v isKindOfClass:objc_getClass("NSArray")]) {
    char b[48]; snprintf(b, sizeof b, fo_zh ? "数组 (%lu 项)" : "Array (%lu items)", (unsigned long)[v count]);
    return fo_str(b);
  }
  if ([v isKindOfClass:objc_getClass("NSString")]) return v;
  if (fo_pl_is_bool(v)) return [v boolValue] ? @"YES (Bool)" : @"NO (Bool)";
  if ([v isKindOfClass:objc_getClass("NSNumber")]) return [[v stringValue] stringByAppendingString:@" (Number)"];
  if ([v isKindOfClass:objc_getClass("NSData")]) {
    char b[48]; snprintf(b, sizeof b, "Data (%lu B)", (unsigned long)[v length]);
    return fo_str(b);
  }
  if ([v isKindOfClass:objc_getClass("NSDate")]) return [v description];
  return [v description];
}

static id fo_pl_keys_for(id node) {
  if ([node isKindOfClass:objc_getClass("NSDictionary")]) {
    return [[node allKeys] sortedArrayUsingSelector:sel_registerName("compare:")];
  }
  return 0;
}

static id fo_make_plist_vc(id node, id title, int is_root);

static void fo_pl_save_act(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (FO.pl_ro || FO.file.ro != FO_RO_NONE || !FO.pl_root) {
    fo_say(L("Read Only", "只读"), FO.pl_ro ? L("This property list is read only.", "此属性列表只读。") : fo_ro_label(FO.file.ro));
    return;
  }
  unsigned long fmt = (FO.pl_fmt == 200) ? 200UL : 100UL;
  id err = 0;
  id data = [C(NSPropertyListSerialization) dataWithPropertyList:FO.pl_root format:fmt options:0 error:&err];
  if (!data) {
    fo_say(L("Serialize Failed", "序列化失败"), L("Could not encode property list in its original format.", "无法按原格式编码属性列表。"));
    return;
  }
  fo_begin_save((const uint8_t *)[data bytes], [data length], 0, 0, 1);
}

extern unsigned char CFNumberIsFloatType(id);
struct fo_pl_edit_ctx { id vc, node, key, shown; long idx; int adding; };
// Returns nil if a number is not one. real: a whole number is stored as a real too.
static id fo_pl_parse_val(const char *s, int type_tag, int real) {
  if (type_tag == 0) return fo_str(s);
  if (type_tag == 1) { // Integer / Float
    int64_t v; uint64_t u; double d;
    if (real || strpbrk(s, ".eE")) return fo_parse_real(s, &d) ? [C(NSNumber) numberWithDouble:d] : 0;
    int r = fo_parse_int(s, &v, &u);
    return r == 1 ? [C(NSNumber) numberWithLongLong:v] : r == 2 ? [C(NSNumber) numberWithUnsignedLongLong:u] : 0;
  }
  if (type_tag == 2) return [C(NSNumber) numberWithBool:(s[0] == '1' || s[0] == 't' || s[0] == 'T' || s[0] == 'y' || s[0] == 'Y')];
  if (type_tag == 3) return [C(NSMutableDictionary) dictionary];
  if (type_tag == 4) return [C(NSMutableArray) array];
  return fo_str(s);
}

static void fo_pl_not_number(void) {
  fo_say(L("Not a Number", "不是数字"), L("Enter a valid number. Nothing was changed.", "请输入有效的数字，内容未改动。"));
}
static void fo_pl_apply_edit(const char *s, void *x) {
  struct fo_pl_edit_ctx *ec = (struct fo_pl_edit_ctx *)x;
  if (!ec) return;
  if (ec->adding) {
    // Format for Dict: "key=value" (or type prefix "int:", "bool:", "dict", "array")
    if ([ec->node isKindOfClass:objc_getClass("NSDictionary")]) {
      const char *eq = strchr(s, '=');
      char kbuf[256];
      const char *vstr = "";
      if (eq) {
        size_t kl = (size_t)(eq - s); if (kl >= sizeof kbuf) kl = sizeof kbuf - 1;
        memcpy(kbuf, s, kl); kbuf[kl] = 0; vstr = eq + 1;
      } else {
        snprintf(kbuf, sizeof kbuf, "%s", s);
      }
      if (kbuf[0] && [ec->node objectForKey:fo_str(kbuf)]) {
        fo_say(L("Duplicate Key", "键名重复"), L("Choose an unused key.", "请选择未使用的键名。"));
      } else if (kbuf[0]) {
        int tt = 0;
        if (!strncmp(vstr, "int:", 4)) { tt = 1; vstr += 4; }
        else if (!strncmp(vstr, "bool:", 5)) { tt = 2; vstr += 5; }
        else if (!strcmp(vstr, "dict")) { tt = 3; vstr = ""; }
        else if (!strcmp(vstr, "array")) { tt = 4; vstr = ""; }
        id nv = fo_pl_parse_val(vstr, tt, 0);
        if (nv) { [ec->node setObject:nv forKey:fo_str(kbuf)]; FO.dirty = 1; }
        else fo_pl_not_number();
      }
    } else if ([ec->node isKindOfClass:objc_getClass("NSArray")]) {
      int tt = 0; const char *vstr = s;
      if (!strncmp(vstr, "int:", 4)) { tt = 1; vstr += 4; }
      else if (!strncmp(vstr, "bool:", 5)) { tt = 2; vstr += 5; }
      else if (!strcmp(vstr, "dict")) { tt = 3; vstr = ""; }
      else if (!strcmp(vstr, "array")) { tt = 4; vstr = ""; }
      id nv = fo_pl_parse_val(vstr, tt, 0);
      if (nv) { [ec->node addObject:nv]; FO.dirty = 1; }
      else fo_pl_not_number();
    }
  } else if (!fo_field_same(s, [ec->shown UTF8String])) {
    int tt = 0, real = 0; const char *vstr = s;
    if (!strncmp(vstr, "int:", 4)) { tt = 1; vstr += 4; }
    else if (!strncmp(vstr, "bool:", 5)) { tt = 2; vstr += 5; }
    else if (!strncmp(vstr, "str:", 4)) { tt = 0; vstr += 4; }
    else if (!strcmp(vstr, "dict")) { tt = 3; vstr = ""; }
    else if (!strcmp(vstr, "array")) { tt = 4; vstr = ""; }
    else {
      id cur = ec->key ? [ec->node objectForKey:ec->key] : [ec->node objectAtIndex:(unsigned long)ec->idx];
      if (fo_pl_is_bool(cur)) tt = 2;
      else if ([cur isKindOfClass:objc_getClass("NSNumber")]) { tt = 1; real = CFNumberIsFloatType(cur); }
    }
    id nv = fo_pl_parse_val(vstr, tt, real);
    if (!nv) fo_pl_not_number();
    else if (ec->key) [ec->node setObject:nv forKey:ec->key];
    else [ec->node replaceObjectAtIndex:(unsigned long)ec->idx withObject:nv];
    if (nv) FO.dirty = 1;
  }
  objc_setAssociatedObject(ec->vc, &fo_pl_keys_k, fo_pl_keys_for(ec->node), 0x301);
  [[ec->vc tableView] reloadData];
  [ec->key release]; [ec->shown release];
  free(ec);
}

static void fo_pl_add_act(struct fo_blk *b, id act) {
  (void)act;
  id vc = (id)b->ctx;
  id node = objc_getAssociatedObject(vc, &fo_pl_node_k);
  if (!node || FO.pl_ro || FO.file.ro != FO_RO_NONE) return;
  struct fo_pl_edit_ctx *ec = (struct fo_pl_edit_ctx *)calloc(1, sizeof *ec);
  ec->vc = vc; ec->node = node; ec->adding = 1;
  int is_dict = [node isKindOfClass:objc_getClass("NSDictionary")];
  fo_prompt(L("Add Entry", "添加项"),
            is_dict ? L("key=value (prefix value with int: / bool: / dict / array)", "键=值（值可用 int: / bool: / dict / array 前缀）")
                    : L("value (or int: / bool: / dict / array)", "值（可用 int: / bool: / dict / array 前缀）"),
            is_dict ? @"Key=Value" : @"", fo_pl_apply_edit, ec);
}

static void fo_pl_rename(const char *s, void *ctx) {
  id vc = (id)ctx, node = objc_getAssociatedObject(vc, &fo_pl_node_k);
  const char *eq = strchr(s, '=');
  if (!eq || eq == s || !eq[1] || !node || FO.pl_ro || FO.file.ro != FO_RO_NONE) {
    fo_say(L("Rename Key", "重命名键"), L("Enter currentKey=newKey.", "请填写 原键名=新键名。"));
    return;
  }
  id old = [[[C(NSString) alloc] initWithBytes:s length:(size_t)(eq - s) encoding:4] autorelease];
  id key = fo_str(eq + 1), value = [node objectForKey:old];
  if (!value || [node objectForKey:key]) {
    fo_say(L("Cannot Rename", "无法重命名"), L("Check the original key and choose an unused name.", "请检查原键名并选择未使用的新名称。"));
    return;
  }
  [node setObject:value forKey:key];
  [node removeObjectForKey:old];
  FO.dirty = 1;
  objc_setAssociatedObject(vc, &fo_pl_keys_k, fo_pl_keys_for(node), 0x301);
  [[vc tableView] reloadData];
}
static void fo_pl_rename_act(struct fo_blk *b, id act) {
  (void)act;
  fo_prompt(L("Rename Key", "重命名键"), L("currentKey=newKey", "原键名=新键名"), @"", fo_pl_rename, b->ctx);
}

static long fo_pl_secs(id me, SEL c, id t) { (void)me; (void)c; (void)t; return 1; }
static long fo_pl_rows(id me, SEL c, id t, long s) {
  (void)c; (void)t; (void)s;
  id node = objc_getAssociatedObject(me, &fo_pl_node_k);
  return node ? (long)[node count] : 0;
}
static id fo_pl_cell(id me, SEL c, id t, id ip) {
  (void)c; (void)t;
  id node = objc_getAssociatedObject(me, &fo_pl_node_k);
  long row = [ip row];
  id cell = [[[C(UITableViewCell) alloc] initWithStyle:3 reuseIdentifier:0] autorelease];
  id k = 0, v = 0;
  if ([node isKindOfClass:objc_getClass("NSDictionary")]) {
    id keys = objc_getAssociatedObject(me, &fo_pl_keys_k);
    if (!keys) { keys = fo_pl_keys_for(node); objc_setAssociatedObject(me, &fo_pl_keys_k, keys, 0x301); }
    if ((unsigned long)row < [keys count]) { k = N(keys, (unsigned long)row); v = [node objectForKey:k]; }
    [[cell textLabel] setText:[k description]];
  } else if ([node isKindOfClass:objc_getClass("NSArray")]) {
    if ((unsigned long)row < [node count]) v = N(node, (unsigned long)row);
    char b[24]; snprintf(b, sizeof b, "[%ld]", row);
    [[cell textLabel] setText:fo_str(b)];
  }
  [[cell detailTextLabel] setText:fo_pl_type_summary(v)];
  [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
  [[cell detailTextLabel] setNumberOfLines:2];
  int cont = [v isKindOfClass:objc_getClass("NSDictionary")] || [v isKindOfClass:objc_getClass("NSArray")];
  [cell setAccessoryType:cont ? 1 : 0];
  return cell;
}
static void fo_pl_tap(id me, SEL c, id t, id ip) {
  (void)c;
  [t deselectRowAtIndexPath:ip animated:1];
  id node = objc_getAssociatedObject(me, &fo_pl_node_k);
  long row = [ip row];
  id k = 0, v = 0, title = 0;
  if ([node isKindOfClass:objc_getClass("NSDictionary")]) {
    id keys = objc_getAssociatedObject(me, &fo_pl_keys_k);
    if ((unsigned long)row >= [keys count]) return;
    k = N(keys, (unsigned long)row); v = [node objectForKey:k]; title = [k description];
  } else if ([node isKindOfClass:objc_getClass("NSArray")]) {
    if ((unsigned long)row >= [node count]) return;
    v = N(node, (unsigned long)row);
    char b[24]; snprintf(b, sizeof b, "[%ld]", row); title = fo_str(b);
  }
  if ([v isKindOfClass:objc_getClass("NSDictionary")] || [v isKindOfClass:objc_getClass("NSArray")]) {
    [FO.nav pushViewController:fo_make_plist_vc(v, title, 0) animated:1];
    return;
  }
  if ([v isKindOfClass:objc_getClass("NSData")]) {
    fo_buf hx; fo_buf_init(&hx, 128 * 1024);
    size_t n = [v length]; if (n > 4096) n = 4096;
    fo_hex_format((const uint8_t *)[v bytes], n, 0, 8, &hx);
    id dvc = [[[C(UIViewController) alloc] init] autorelease];
    id tv = [[[C(UITextView) alloc] init] autorelease];
    [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
    [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:12.0 weight:0]];
    [tv setText:fo_str(hx.data ? hx.data : "")];
    [tv setTextContainerInset:(fo_inset){12, 8, 72, 8}];
    fo_buf_free(&hx);
    [dvc setView:tv];
    fo_style_nav(dvc, title, L("Data · Read only", "二进制数据 · 只读"), 0, 0);
    fo_set_toolbar(dvc, 0);
    [FO.nav pushViewController:dvc animated:1];
    return;
  }
  int is_str = [v isKindOfClass:objc_getClass("NSString")];
  // Dates, other types and strings that a C string can't hold have no text form that could be stored back.
  if (FO.pl_ro || FO.file.ro != FO_RO_NONE || (is_str ? ![fo_str([v UTF8String]) isEqual:v] : ![v isKindOfClass:objc_getClass("NSNumber")])) {
    fo_say(title, fo_pl_type_summary(v));
    return;
  }
  // Toggle Bool immediately or edit scalar
  if (fo_pl_is_bool(v)) {
    id nv = [C(NSNumber) numberWithBool:![v boolValue]];
    if (k) [node setObject:nv forKey:k];
    else [node replaceObjectAtIndex:(unsigned long)row withObject:nv];
    FO.dirty = 1;
    [t reloadData];
    return;
  }
  struct fo_pl_edit_ctx *ec = (struct fo_pl_edit_ctx *)calloc(1, sizeof *ec);
  ec->vc = me; ec->node = node; ec->key = [k retain]; ec->idx = row; ec->adding = 0;
  id init = is_str ? v : [v stringValue];
  ec->shown = [init copy];
  fo_prompt(title, L("Edit value (prefix str:/int:/bool:/dict/array to switch type)", "编辑值（可用 str:/int:/bool:/dict/array 切换类型）"), init, fo_pl_apply_edit, ec);
}
static BOOL fo_pl_can_edit(id me, SEL c, id t, id ip) {
  (void)me; (void)c; (void)t; (void)ip;
  return !(FO.pl_ro || FO.file.ro != FO_RO_NONE);
}
static void fo_pl_commit(id me, SEL c, id t, long style, id ip) {
  (void)c;
  if (style != 1 || FO.pl_ro || FO.file.ro != FO_RO_NONE) return;
  id node = objc_getAssociatedObject(me, &fo_pl_node_k);
  long row = [ip row];
  if ([node isKindOfClass:objc_getClass("NSDictionary")]) {
    id keys = objc_getAssociatedObject(me, &fo_pl_keys_k);
    if ((unsigned long)row < [keys count]) [node removeObjectForKey:N(keys, (unsigned long)row)];
    objc_setAssociatedObject(me, &fo_pl_keys_k, fo_pl_keys_for(node), 0x301);
  } else if ([node isKindOfClass:objc_getClass("NSArray")]) {
    if ((unsigned long)row < [node count]) [node removeObjectAtIndex:(unsigned long)row];
  }
  FO.dirty = 1;
  [t reloadData];
}

static void fo_pl_as_text(struct fo_blk *b, id act) {
  (void)b; (void)act;
  fo_switch_viewer(FO_TEXT);
}

static id fo_make_plist_vc(id node, id title, int is_root) {
  if (!fo_plist_cls) {
    fo_plist_cls = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidPlistVC", 0);
    if (fo_plist_cls) {
#define PM(n, f, t) class_addMethod(fo_plist_cls, sel_registerName(n), (IMP)Sgn((void *)(f)), t)
      PM("numberOfSectionsInTableView:", fo_pl_secs, "q@:@");
      PM("tableView:numberOfRowsInSection:", fo_pl_rows, "q@:@q");
      PM("tableView:cellForRowAtIndexPath:", fo_pl_cell, "@@:@@");
      PM("tableView:didSelectRowAtIndexPath:", fo_pl_tap, "v@:@@");
      PM("tableView:canEditRowAtIndexPath:", fo_pl_can_edit, "B@:@@");
      PM("tableView:commitEditingStyle:forRowAtIndexPath:", fo_pl_commit, "v@:@q@");
#undef PM
      objc_registerClassPair(fo_plist_cls);
    }
  }
  id vc = [[(id)fo_plist_cls alloc] initWithStyle:2];
  objc_setAssociatedObject(vc, &fo_pl_node_k, node, 0x301);
  objc_setAssociatedObject(vc, &fo_pl_keys_k, fo_pl_keys_for(node), 0x301);
  id sub = 0;
  if (is_root && (FO.pl_ro || FO.file.ro != FO_RO_NONE)) {
    sub = FO.pl_ro && FO.pl_fmt == 1 ? L("Text format · Read only", "文本格式 · 只读") : FO.pl_ro ? L("Provisioning · Read only", "描述文件 · 只读") : fo_ro_label(FO.file.ro);
  }
  id acts = [C(NSMutableArray) array];
  id left = [C(NSMutableArray) array];
  if (!FO.pl_ro && FO.file.ro == FO_RO_NONE) {
    [acts addObject:fo_tool_act(L("Add Entry", "添加项"), @"plus", (void *)fo_pl_add_act, vc, 0)];
    if ([node isKindOfClass:C(NSDictionary)])
      [acts addObject:fo_tool_act(L("Rename Key…", "重命名键…"), @"pencil", (void *)fo_pl_rename_act, vc, 0)];
    [acts addObject:fo_tool_act(L("Save Plist", "保存属性列表"), @"square.and.arrow.down", (void *)fo_pl_save_act, 0, 0)];
    [left addObject:fo_bar_btn(L("Add Entry", "添加项"), @"plus", (void *)fo_pl_add_act, vc, 0)];
    if ([node isKindOfClass:C(NSDictionary)])
      [left addObject:fo_bar_btn(L("Rename Key", "重命名键"), @"pencil", (void *)fo_pl_rename_act, vc, 0)];
    [left addObject:fo_bar_btn(L("Save", "保存"), @"square.and.arrow.down", (void *)fo_pl_save_act, 0, 0)];
  }
  if (is_root && !FO.member && FO.pl_fmt == 1) {
    [acts addObject:fo_tool_act(L("Edit as Text", "以文本编辑"), @"doc.text", (void *)fo_pl_as_text, 0, 0)];
    [left addObject:fo_bar_btn(L("Edit as Text", "以文本编辑"), @"doc.text", (void *)fo_pl_as_text, 0, 0)];
  }
  if (is_root && !FO.member) {
    [acts addObject:fo_tool_act(L("Hex View", "十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
    if (![left count]) [left addObject:fo_bar_btn(L("Hex View", "十六进制"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
  }
  fo_style_nav(vc, title, sub, is_root, acts);
  fo_set_toolbar(vc, left);
  return [vc autorelease];
}

struct fo_pl_load_res { int ok, ro, recovered; unsigned long fmt; id root, err; };
static void fo_plist_done_main(void *x) {
  struct fo_pl_load_res *r = (struct fo_pl_load_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.nav) { [r->root release]; [r->err release]; free(r); return; }
  if (!r->ok || !r->root) {
    [FO.tv setEditable:0];
    [FO.tv setText:r->err ? r->err : L("Invalid or unsafe property list.", "无效或不安全的属性列表。")];
    [r->root release]; [r->err release]; free(r);
    return;
  }
  [FO.pl_root release]; FO.pl_root = r->root;
  FO.dirty = r->recovered;
  FO.pl_fmt = r->fmt; FO.pl_ro = r->ro;
  if ([FO.pl_root isKindOfClass:objc_getClass("NSDictionary")] || [FO.pl_root isKindOfClass:objc_getClass("NSArray")]) {
    id pvc = fo_make_plist_vc(FO.pl_root, [fo_str(FO.file.orig_path) lastPathComponent], 1);
    [FO.nav setViewControllers:[C(NSArray) arrayWithObject:pvc] animated:0];
    FO.root_vc = pvc; FO.tv = 0;
    if (r->recovered) [[pvc navigationItem] setSubtitle:L("Recovered draft · Not saved", "已恢复草稿 · 未保存")];
  } else {
    [FO.tv setEditable:0];
    [FO.tv setText:[FO.pl_root description]];
    fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], L("Scalar Property List · Read only", "单值属性列表 · 只读"), 1, 0);
    fo_set_toolbar(FO.root_vc, 0);
  }
  [r->err release]; free(r);
}
static void fo_load_plist_bg(void *x) {
  (void)x;
  id pool = [C(NSAutoreleasePool) new];
  struct fo_pl_load_res *r = (struct fo_pl_load_res *)calloc(1, sizeof *r);
  if (FO.file.st.size <= 0 || FO.file.st.size > 4 * (long long)FO_MB) {
    r->err = [L("Property list too large (> 4 MB) or empty.", "属性列表过大（> 4 MB）或为空。") retain];
  } else {
    size_t sz = (size_t)FO.file.st.size;
    uint8_t *buf = (uint8_t *)malloc(sz);
    if (buf && pread(FO.file.fd, buf, sz, 0) == (long)sz) {
      int pk = fo_plist_bounded(buf, sz);
      const uint8_t *use = buf; size_t ulen = sz;
      if (pk == FO_PL_PROVISION) {
        size_t off = 0, pl = 0;
        if (fo_provision_extract(buf, sz, &off, &pl)) { use = buf + off; ulen = pl; r->ro = 1; }
        else pk = FO_PL_INVALID;
      }
      if (pk == FO_PL_INVALID) {
        r->err = [L("Property list rejected by safety check (cycle, deep nesting, or malformed).", "属性列表未通过安全检查（循环引用、超深嵌套或格式错误）。") retain];
      } else {
        id data = [C(NSData) dataWithBytes:use length:ulen];
        unsigned long fmt = 0; id err = 0;
        // NSPropertyListMutableContainersAndLeaves = 2
        id obj = [C(NSPropertyListSerialization) propertyListWithData:data options:2 format:&fmt error:&err];
        if (obj) {
          r->ok = 1; r->fmt = fmt; r->root = [obj retain];
          // Writing the OpenStep format back would lose its comments, order and layout.
          if (fmt == 1) r->ro = 1;
        } else r->err = [L("Could not parse property list.", "无法解析属性列表。") retain];
      }
    }
    free(buf);
  }
  if (r->ok && !r->ro && FO.file.ro == FO_RO_NONE) {
    id draft = fo_read_draft(1);
    if (draft) { [r->root release]; r->root = draft; r->recovered = 1; }
  }
  [pool release];
  dispatch_async_f(dispatch_get_main_queue(), r, fo_plist_done_main);
}
static void fo_open_plist_vc(void) {
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_load_plist_bg);
}
