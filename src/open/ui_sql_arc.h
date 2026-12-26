// SPDX-License-Identifier: GPL-3.0-or-later
// Read-only SQLite browser (Tables -> Paginated Rows -> Cell/Nested-Plist detail + Read-Only SQL)
// and Archive / Package (.zip/.ipa/.tar.*/.deb) browser, single-file preview, safe extractor & Share.
#pragma once

// ===================== SQLite Read-Only Browser =====================
static Class fo_sql_tbl_cls, fo_sql_row_cls, fo_sql_det_cls;
static char fo_sql_tname_k, fo_sql_schema_k, fo_sql_off_k, fo_sql_rows_k, fo_sql_rowidx_k;

static void fo_sql_push_rows(id title, const char *table, const char *schema, int64_t off, const char *custom_sql);

struct fo_sql_edit {
  char table[256], column[256], value[8193];
  int64_t rowid;
  uint8_t *data;
  size_t len;
};
static void fo_sql_copy_done(void *x) {
  struct fo_sql_edit *e = x;
  fo_set_busy(0);
  if (e->data) fo_begin_save(e->data, e->len, 0, 0, 2);
  else fo_say(L("Cannot Edit", "无法编辑"), L("Use a closed database without a journal. Check the column constraints and available space.", "请使用已关闭且没有活动日志的数据库，并检查列约束和剩余空间。"));
  free(e->data); free(e);
}
static void fo_sql_copy_bg(void *x) {
  struct fo_sql_edit *e = x;
  char path[1100];
  const char *tmp = getenv("TMPDIR");
  int fd = -1;
  struct fo_stat64 st;
  size_t n = (size_t)FO.file.st.size;
  if (!tmp || strlen(tmp) > 950 || !n || n > 16 * FO_MB || fo_sql_live()) goto done;
  snprintf(path, sizeof path, "%s/fo-db-XXXXXX", tmp);
  fd = mkstemp(path);
  if (fd < 0) goto done;
  uint8_t buf[32768];
  for (size_t i = 0; i < n;) {
    size_t chunk = n - i > sizeof buf ? sizeof buf : n - i;
    if (pread(FO.file.fd, buf, chunk, i) != (long)chunk || !fo_write_all(fd, buf, chunk)) goto done;
    i += chunk;
  }
  if (!fo_sql_change_copy(path, e->table, e->column, e->rowid, e->value) ||
      fstat(fd, &st) || st.size < 100 || st.size > 16 * (long long)FO_MB) goto done;
  e->len = (size_t)st.size;
  e->data = malloc(e->len);
  if (e->data && pread(fd, e->data, e->len, 0) != (long)e->len) { free(e->data); e->data = 0; }
done:
  if (fd >= 0) { close(fd); unlink(path); }
  dispatch_async_f(dispatch_get_main_queue(), e, fo_sql_copy_done);
}
static struct fo_sql_edit fo_cell_pending;
static void fo_sql_value(const char *v, void *ctx) {
  (void)ctx;
  if (FO.busy || !v || strlen(v) >= sizeof fo_cell_pending.value) return;
  struct fo_sql_edit *e = malloc(sizeof *e);
  if (!e) return;
  *e = fo_cell_pending;
  snprintf(e->value, sizeof e->value, "%s", v);
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), e, fo_sql_copy_bg);
}
static void fo_sql_edit_act(struct fo_blk *b, id act) {
  (void)act;
  if (FO.busy) return;
  id vc = (id)b->ctx;
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(vc, &fo_sql_rows_k) longLongValue];
  long row = [objc_getAssociatedObject(vc, &fo_sql_rowidx_k) integerValue];
  long col = b->tag;
  const char *table = [objc_getAssociatedObject(vc, &fo_sql_tname_k) UTF8String];
  if (!table || !rows || !rows->editable || strlen(table) >= 255) return;
  fo_sql_cell *cell = &rows->cells[row * rows->ncols + col];
  snprintf(fo_cell_pending.table, sizeof fo_cell_pending.table, "%s", table);
  snprintf(fo_cell_pending.column, sizeof fo_cell_pending.column, "%s", rows->cols[col]);
  fo_cell_pending.rowid = rows->ids[row];
  fo_prompt(fo_str(rows->cols[col]), L("New value for this cell", "输入此单元格的新值"),
            cell->type == FO_SQL_NULL ? @"" : fo_str(cell->text), fo_sql_value, 0);
}

static void fo_sql_cell_tap(id me, SEL c, id t, id ip) {
  (void)c;
  [t deselectRowAtIndexPath:ip animated:1];
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(me, &fo_sql_rows_k) longLongValue];
  long ridx = [objc_getAssociatedObject(me, &fo_sql_rowidx_k) integerValue];
  long col = [ip row];
  if (!rows || ridx < 0 || ridx >= rows->nrows || col < 0 || col >= rows->ncols) return;
  fo_sql_cell *cell = &rows->cells[(size_t)ridx * (size_t)rows->ncols + (size_t)col];
  id title = fo_str(rows->cols[col]);
  if (cell->type == FO_SQL_BLOB && cell->blob && cell->blob_len) {
    if (cell->is_plist && fo_plist_bounded(cell->blob, cell->blob_len) != FO_PL_INVALID) {
      id d = [C(NSData) dataWithBytes:cell->blob length:cell->blob_len];
      unsigned long fmt = 0; id err = 0;
      id obj = [C(NSPropertyListSerialization) propertyListWithData:d options:0 format:&fmt error:&err];
      if (obj) {
        id vc = [[[C(UIViewController) alloc] init] autorelease];
        id tv = [[[C(UITextView) alloc] init] autorelease];
        [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
        [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:13.0 weight:0]];
        [tv setText:[obj description]];
        [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
        [vc setView:tv];
        fo_style_nav(vc, title, L("Nested Property List · Read only", "嵌套属性列表 · 只读"), 0, 0);
        fo_set_toolbar(vc, 0);
        [FO.nav pushViewController:vc animated:1];
        return;
      }
    }
    fo_buf hx; fo_buf_init(&hx, 128 * 1024);
    size_t n = cell->blob_len > 4096 ? 4096 : cell->blob_len;
    fo_hex_format(cell->blob, n, 0, 8, &hx);
    id vc = [[[C(UIViewController) alloc] init] autorelease];
    id tv = [[[C(UITextView) alloc] init] autorelease];
    [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
    [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:12.0 weight:0]];
    [tv setText:fo_str(hx.data ? hx.data : "")];
    [tv setTextContainerInset:(fo_inset){12, 8, 72, 8}];
    fo_buf_free(&hx);
    [vc setView:tv];
    fo_style_nav(vc, title, L("BLOB · Read only", "二进制字段 · 只读"), 0, 0);
    fo_set_toolbar(vc, 0);
    [FO.nav pushViewController:vc animated:1];
    return;
  }
  id vc = [[[C(UIViewController) alloc] init] autorelease];
  id tv = [[[C(UITextView) alloc] init] autorelease];
  [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
  [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:14.0 weight:0]];
  [tv setText:fo_str(cell->text ? cell->text : "")];
  [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [vc setView:tv];
  id sub = !rows->editable ? L("No unique row identifier", "无唯一行标识") : 0;
  id acts = [C(NSMutableArray) array], left = [C(NSMutableArray) array];
  if (!FO.file.ro && rows->editable && cell->type != FO_SQL_BLOB && cell->text && strlen(cell->text) < 8191) {
    [acts addObject:fo_tool_act(L("Edit Cell", "编辑单元格"), @"pencil", (void *)fo_sql_edit_act, me, col)];
    [left addObject:fo_bar_btn(L("Edit", "编辑"), @"pencil", (void *)fo_sql_edit_act, me, col)];
  }
  fo_style_nav(vc, title, sub, 0, acts);
  fo_set_toolbar(vc, left);
  [FO.nav pushViewController:vc animated:1];
}
static long fo_sql_det_rows(id me, SEL c, id t, long s) {
  (void)c; (void)t; (void)s;
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(me, &fo_sql_rows_k) longLongValue];
  return rows ? rows->ncols : 0;
}
static id fo_sql_det_cell(id me, SEL c, id t, id ip) {
  (void)c; (void)t;
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(me, &fo_sql_rows_k) longLongValue];
  long ridx = [objc_getAssociatedObject(me, &fo_sql_rowidx_k) integerValue];
  long col = [ip row];
  id cell = [[[C(UITableViewCell) alloc] initWithStyle:3 reuseIdentifier:0] autorelease];
  if (rows && ridx < rows->nrows && col < rows->ncols) {
    fo_sql_cell *sc = &rows->cells[(size_t)ridx * (size_t)rows->ncols + (size_t)col];
    [[cell textLabel] setText:fo_str(rows->cols[col])];
    [[cell detailTextLabel] setText:fo_str(sc->text ? sc->text : "")];
    [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
    [[cell detailTextLabel] setNumberOfLines:3];
    [cell setAccessoryType:1];
  }
  return cell;
}

static void fo_sql_rows_dealloc(id me, SEL c) {
  (void)c;
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(me, &fo_sql_rows_k) longLongValue];
  if (rows) { fo_sql_free_rows(rows); free(rows); objc_setAssociatedObject(me, &fo_sql_rows_k, 0, 0x301); }
  struct { id receiver; Class super_class; } sup = { me, objc_getClass("UITableViewController") };
  void (*msgSuper)(void *, SEL) = (void (*)(void *, SEL))dlsym((void *)-2, "objc_msgSendSuper");
  if (msgSuper) msgSuper(&sup, sel_registerName("dealloc"));
}
static long fo_sql_r_rows(id me, SEL c, id t, long s) {
  (void)c; (void)t; (void)s;
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(me, &fo_sql_rows_k) longLongValue];
  return rows ? rows->nrows : 0;
}
static id fo_sql_r_cell(id me, SEL c, id t, id ip) {
  (void)c; (void)t;
  fo_sql_rows *rows = (fo_sql_rows *)[objc_getAssociatedObject(me, &fo_sql_rows_k) longLongValue];
  long r = [ip row];
  id cell = [[[C(UITableViewCell) alloc] initWithStyle:3 reuseIdentifier:0] autorelease];
  if (rows && r < rows->nrows && rows->ncols > 0) {
    fo_buf line; fo_buf_init(&line, 512);
    for (int j = 0; j < rows->ncols && j < 4; ++j) {
      if (j) fo_buf_puts(&line, " | ");
      fo_buf_puts(&line, rows->cols[j]);
      fo_buf_puts(&line, "=");
      const char *tx = rows->cells[(size_t)r * (size_t)rows->ncols + (size_t)j].text;
      if (tx) { size_t l = strlen(tx); if (l > 48) l = 48; fo_buf_put(&line, tx, l); }
    }
    char rn[32]; snprintf(rn, sizeof rn, "#%lld", (long long)([objc_getAssociatedObject(me, &fo_sql_off_k) longLongValue] + r + 1));
    [[cell textLabel] setText:fo_str(rn)];
    [[cell detailTextLabel] setText:fo_str(line.data ? line.data : "")];
    [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
    [[cell detailTextLabel] setNumberOfLines:2];
    [cell setAccessoryType:1];
    fo_buf_free(&line);
  }
  return cell;
}
static void fo_sql_r_tap(id me, SEL c, id t, id ip) {
  (void)c;
  [t deselectRowAtIndexPath:ip animated:1];
  if (!fo_sql_det_cls) {
    fo_sql_det_cls = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidSqlDetVC", 0);
    if (fo_sql_det_cls) {
      class_addMethod(fo_sql_det_cls, sel_registerName("numberOfSectionsInTableView:"), (IMP)Sgn((void *)fo_pl_secs), "q@:@");
      class_addMethod(fo_sql_det_cls, sel_registerName("tableView:numberOfRowsInSection:"), (IMP)Sgn((void *)fo_sql_det_rows), "q@:@q");
      class_addMethod(fo_sql_det_cls, sel_registerName("tableView:cellForRowAtIndexPath:"), (IMP)Sgn((void *)fo_sql_det_cell), "@@:@@");
      class_addMethod(fo_sql_det_cls, sel_registerName("tableView:didSelectRowAtIndexPath:"), (IMP)Sgn((void *)fo_sql_cell_tap), "v@:@@");
      objc_registerClassPair(fo_sql_det_cls);
    }
  }
  id dvc = [[[(id)fo_sql_det_cls alloc] initWithStyle:2] autorelease];
  objc_setAssociatedObject(dvc, &fo_sql_tname_k, objc_getAssociatedObject(me, &fo_sql_tname_k), 0x301);
  objc_setAssociatedObject(dvc, &fo_sql_rows_k, objc_getAssociatedObject(me, &fo_sql_rows_k), 0x301);
  objc_setAssociatedObject(dvc, &fo_sql_rowidx_k, [C(NSNumber) numberWithInteger:[ip row]], 0x301);
  char tt[32]; snprintf(tt, sizeof tt, "Row #%lld", (long long)([objc_getAssociatedObject(me, &fo_sql_off_k) longLongValue] + [ip row] + 1));
  fo_style_nav(dvc, fo_str(tt), 0, 0, 0);
  fo_set_toolbar(dvc, 0);
  [FO.nav pushViewController:dvc animated:1];
}
static void fo_sql_schema_act(struct fo_blk *b, id act) {
  (void)act;
  id vc = (id)b->ctx;
  id sch = objc_getAssociatedObject(vc, &fo_sql_schema_k);
  fo_say(L("Schema", "表结构"), sch && [sch length] ? sch : L("(No SQL schema)", "（无建表语句）"));
}
static void fo_sql_page_act(struct fo_blk *b, id act) {
  (void)act;
  id vc = (id)b->ctx;
  id tn = objc_getAssociatedObject(vc, &fo_sql_tname_k);
  id sch = objc_getAssociatedObject(vc, &fo_sql_schema_k);
  int64_t off = [objc_getAssociatedObject(vc, &fo_sql_off_k) longLongValue];
  int64_t next = b->tag ? off + 100 : (off >= 100 ? off - 100 : 0);
  if (tn) fo_sql_push_rows(tn, [tn UTF8String], sch ? [sch UTF8String] : "", next, 0);
}

static void fo_sql_push_rows(id title, const char *table, const char *schema, int64_t off, const char *custom_sql) {
  if (!FO.sql_db) return;
  fo_sql_rows *rows = (fo_sql_rows *)calloc(1, sizeof *rows);
  if (!rows) return;
  char err[256] = {0};
  int ok = custom_sql ? fo_sql_exec_ro(FO.sql_db, custom_sql, 200, rows, err, sizeof err)
                      : fo_sql_read_page(FO.sql_db, table, off, 100, rows, err, sizeof err);
  if (!ok) {
    fo_sql_free_rows(rows); free(rows);
    fo_say(L("Query Error", "查询失败"), fo_str(err[0] ? err : "Failed"));
    return;
  }
  if (!fo_sql_row_cls) {
    fo_sql_row_cls = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidSqlRowsVC", 0);
    if (fo_sql_row_cls) {
      class_addMethod(fo_sql_row_cls, sel_registerName("numberOfSectionsInTableView:"), (IMP)Sgn((void *)fo_pl_secs), "q@:@");
      class_addMethod(fo_sql_row_cls, sel_registerName("tableView:numberOfRowsInSection:"), (IMP)Sgn((void *)fo_sql_r_rows), "q@:@q");
      class_addMethod(fo_sql_row_cls, sel_registerName("tableView:cellForRowAtIndexPath:"), (IMP)Sgn((void *)fo_sql_r_cell), "@@:@@");
      class_addMethod(fo_sql_row_cls, sel_registerName("tableView:didSelectRowAtIndexPath:"), (IMP)Sgn((void *)fo_sql_r_tap), "v@:@@");
      class_addMethod(fo_sql_row_cls, sel_registerName("dealloc"), (IMP)Sgn((void *)fo_sql_rows_dealloc), "v@:");
      objc_registerClassPair(fo_sql_row_cls);
    }
  }
  id vc = [[[(id)fo_sql_row_cls alloc] initWithStyle:2] autorelease];
  objc_setAssociatedObject(vc, &fo_sql_rows_k, [C(NSNumber) numberWithLongLong:(long long)(uintptr_t)rows], 0x301);
  objc_setAssociatedObject(vc, &fo_sql_off_k, [C(NSNumber) numberWithLongLong:off], 0x301);
  if (table) objc_setAssociatedObject(vc, &fo_sql_tname_k, fo_str(table), 0x301);
  if (schema) objc_setAssociatedObject(vc, &fo_sql_schema_k, fo_str(schema), 0x301);
  char pr[96]; snprintf(pr, sizeof pr, fo_zh ? "%d 行 · %d 列（偏移 %lld）" : "%d rows · %d cols (offset %lld)", rows->nrows, rows->ncols, (long long)off);

  id acts = [C(NSMutableArray) array], left = [C(NSMutableArray) array];
  if (schema && schema[0]) {
    [acts addObject:fo_tool_act(L("Schema", "查看结构"), @"doc.plaintext", (void *)fo_sql_schema_act, vc, 0)];
    [left addObject:fo_bar_btn(L("Schema", "查看结构"), @"doc.plaintext", (void *)fo_sql_schema_act, vc, 0)];
  }
  if (!custom_sql && off > 0) {
    [acts addObject:fo_tool_act(L("Previous 100", "上一页"), @"chevron.left", (void *)fo_sql_page_act, vc, 0)];
    [left addObject:fo_bar_btn(L("Prev", "上一页"), @"chevron.left", (void *)fo_sql_page_act, vc, 0)];
  }
  if (!custom_sql && rows->truncated) {
    [acts addObject:fo_tool_act(L("Next 100", "下一页"), @"chevron.right", (void *)fo_sql_page_act, vc, 1)];
    [left addObject:fo_bar_btn(L("Next", "下一页"), @"chevron.right", (void *)fo_sql_page_act, vc, 1)];
  }
  fo_style_nav(vc, title, fo_str(pr), 0, acts);
  fo_set_toolbar(vc, left);
  [FO.nav pushViewController:vc animated:1];
}

static void fo_sql_query_cb(const char *sql, void *ctx) {
  (void)ctx;
  if (!sql || !*sql) return;
  fo_sql_push_rows(L("Query Result", "查询结果"), 0, 0, 0, sql);
}
static void fo_sql_query_act(struct fo_blk *b, id act) {
  (void)b; (void)act;
  fo_prompt(L("Read-Only SQL", "只读 SQL 查询"), L("SELECT / WITH / EXPLAIN / safe PRAGMA", "仅支持只读 SELECT / EXPLAIN / 安全 PRAGMA"), @"SELECT * FROM ", fo_sql_query_cb, 0);
}

static long fo_sql_t_rows(id me, SEL c, id t, long s) { (void)me; (void)c; (void)t; (void)s; return (long)FO.sql_ntables; }
static id fo_sql_t_cell(id me, SEL c, id t, id ip) {
  (void)me; (void)c; (void)t;
  long row = [ip row];
  id cell = [[[C(UITableViewCell) alloc] initWithStyle:3 reuseIdentifier:0] autorelease];
  if ((size_t)row < FO.sql_ntables) {
    [[cell textLabel] setText:fo_str(FO.sql_tables[row].name)];
    [[cell detailTextLabel] setText:fo_str(FO.sql_tables[row].type)];
    [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
    [cell setAccessoryType:1];
  }
  return cell;
}
static void fo_sql_t_tap(id me, SEL c, id t, id ip) {
  (void)me; (void)c;
  [t deselectRowAtIndexPath:ip animated:1];
  long row = [ip row];
  if ((size_t)row >= FO.sql_ntables) return;
  fo_sql_push_rows(fo_str(FO.sql_tables[row].name), FO.sql_tables[row].name, FO.sql_tables[row].sql, 0, 0);
}

struct fo_sql_open_res { int ok; fo_sql_db *db; fo_sql_table *tbls; size_t nt; char err[256]; };
static void fo_sql_open_done(void *x) {
  struct fo_sql_open_res *r = (struct fo_sql_open_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.nav) {
    if (r->tbls) fo_sql_free_tables(r->tbls, r->nt);
    if (r->db) fo_sql_close(r->db);
    free(r); return;
  }
  if (!r->ok) {
    [FO.tv setEditable:0];
    [FO.tv setText:fo_str(r->err[0] ? r->err : "Cannot open SQLite database.")];
    free(r); return;
  }
  FO.sql_db = r->db; FO.sql_tables = r->tbls; FO.sql_ntables = r->nt;
  if (!fo_sql_tbl_cls) {
    fo_sql_tbl_cls = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidSqlTablesVC", 0);
    if (fo_sql_tbl_cls) {
      class_addMethod(fo_sql_tbl_cls, sel_registerName("numberOfSectionsInTableView:"), (IMP)Sgn((void *)fo_pl_secs), "q@:@");
      class_addMethod(fo_sql_tbl_cls, sel_registerName("tableView:numberOfRowsInSection:"), (IMP)Sgn((void *)fo_sql_t_rows), "q@:@q");
      class_addMethod(fo_sql_tbl_cls, sel_registerName("tableView:cellForRowAtIndexPath:"), (IMP)Sgn((void *)fo_sql_t_cell), "@@:@@");
      class_addMethod(fo_sql_tbl_cls, sel_registerName("tableView:didSelectRowAtIndexPath:"), (IMP)Sgn((void *)fo_sql_t_tap), "v@:@@");
      objc_registerClassPair(fo_sql_tbl_cls);
    }
  }
  id vc = [[[(id)fo_sql_tbl_cls alloc] initWithStyle:2] autorelease];
  id acts = [C(NSMutableArray) array], left = [C(NSMutableArray) array];
  [acts addObject:fo_tool_act(L("Read-Only SQL", "只读 SQL 查询"), @"terminal", (void *)fo_sql_query_act, 0, 0)];
  [left addObject:fo_bar_btn(@"SQL", @"terminal", (void *)fo_sql_query_act, 0, 0)];
  if (!FO.file.ro) {
    [acts addObject:fo_tool_act(L("Edit Bytes", "字节编辑"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
    [left addObject:fo_bar_btn(L("Edit Bytes", "字节编辑"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
  }
  fo_style_nav(vc, [fo_str(FO.file.orig_path) lastPathComponent], FO.file.ro ? fo_ro_label(FO.file.ro) : 0, 1, acts);
  fo_set_toolbar(vc, left);
  [FO.nav setViewControllers:[C(NSArray) arrayWithObject:vc] animated:0];
  FO.root_vc = vc; FO.tv = 0;
  free(r);
}
static void fo_sql_open_bg(void *x) {
  (void)x;
  struct fo_sql_open_res *r = (struct fo_sql_open_res *)calloc(1, sizeof *r);
  if (fo_sql_open(FO.file.real_path, &r->db, r->err, sizeof r->err)) {
    r->ok = fo_sql_list_tables(r->db, &r->tbls, &r->nt);
    if (!r->ok) { fo_sql_close(r->db); r->db = 0; snprintf(r->err, sizeof r->err, "Failed to read sqlite_master"); }
  }
  dispatch_async_f(dispatch_get_main_queue(), r, fo_sql_open_done);
}
static void fo_open_sqlite_vc(void) {
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_sql_open_bg);
}

// ===================== Archive & Package (.zip/.ipa/.tar.*/.deb) Browser =====================
static Class fo_arc_cls;

static void fo_arc_share_act(struct fo_blk *b, id act) {
  (void)b; (void)act;
  id u = [C(NSURL) fileURLWithPath:fo_str(FO.file.real_path)];
  if (!u) return;
  id avc = [[[C(UIActivityViewController) alloc] initWithActivityItems:[C(NSArray) arrayWithObject:u] applicationActivities:0] autorelease];
  [fo_top_vc() presentViewController:avc animated:1 completion:0];
}

struct fo_ext_req { char dest[1024]; int overwrite_all; };
struct fo_ext_res { fo_arc_status st; size_t ok, skip; };
static void fo_arc_progress_main(void *x) {
  char msg[64];
  snprintf(msg, sizeof msg, fo_zh ? "正在解压 %lu%%" : "Extracting %lu%%", (unsigned long)x);
  [[FO.root_vc navigationItem] setSubtitle:fo_str(msg)];
}
static int fo_arc_prog_cb(size_t done, size_t total, void *ctx) {
  (void)ctx;
  if (!done || done * 100 / total != (done - 1) * 100 / total)
    dispatch_async_f(dispatch_get_main_queue(), (void *)(done * 100 / total), fo_arc_progress_main);
  return __atomic_load_n(&FO.arc_cancel, __ATOMIC_RELAXED);
}
static int fo_arc_ow_cb(const char *rel, void *ctx) { (void)rel; struct fo_ext_req *rq = (struct fo_ext_req *)ctx; return rq->overwrite_all ? 1 : 0; }
static void fo_arc_ext_done(void *x) {
  struct fo_ext_res *r = (struct fo_ext_res *)x;
  FO.busy = 0;
  [[FO.root_vc navigationItem] setSubtitle:0];
  char msg[160];
  if (r->st == FO_ARC_OK)
    snprintf(msg, sizeof msg, fo_zh ? "已解压 %zu 个文件（跳过 %zu 个）。" : "Extracted %zu files (%zu skipped).", r->ok, r->skip);
  else if (r->st == FO_ARC_ENOSPC)
    snprintf(msg, sizeof msg, "%s", fo_zh ? "磁盘空间不足，已停止解压。" : "Out of disk space. Extraction stopped.");
  else if (r->st == FO_ARC_CANCELED)
    snprintf(msg, sizeof msg, "%s", fo_zh ? "已取消解压。" : "Extraction canceled.");
  else if (r->st == FO_ARC_UNSAFE_PATH)
    snprintf(msg, sizeof msg, "%s", fo_zh ? "压缩包含不安全路径，已拒绝解压。" : "Unsafe path in archive. Extraction aborted.");
  else
    snprintf(msg, sizeof msg, fo_zh ? "解压失败（已解压 %zu 个）。" : "Extraction failed (%zu files extracted).", r->ok);
  fo_say(r->st == FO_ARC_OK ? L("Extracted", "解压完成") : L("Extraction Stopped", "解压中止"), fo_str(msg));
  free(r);
}
static void fo_arc_ext_bg(void *x) {
  struct fo_ext_req *rq = (struct fo_ext_req *)x;
  struct fo_ext_res *r = (struct fo_ext_res *)calloc(1, sizeof *r);
  r->st = fo_arc_extract_to_dir(FO.arc_raw, FO.arc_raw_len, &FO.arc_list, rq->dest,
                                fo_arc_ow_cb, fo_arc_prog_cb, rq, &r->ok, &r->skip);
  free(rq);
  dispatch_async_f(dispatch_get_main_queue(), r, fo_arc_ext_done);
}
static void fo_arc_ext_go(const char *dest, void *ctx) {
  if (FO.busy) return;
  int ow = (ctx != 0);
  if (!dest || dest[0] != '/' || strlen(dest) >= 1024) { fo_say(L("Invalid Path", "无效路径"), L("Destination must start with /.", "目标目录必须以 / 开头。")); return; }
  if (fo_is_protected_path(dest)) { fo_say(L("Protected Path", "受保护路径"), L("Cannot extract into a protected system location.", "不能解压到受保护的系统位置。")); return; }
  struct fo_ext_req *rq = (struct fo_ext_req *)calloc(1, sizeof *rq);
  snprintf(rq->dest, sizeof rq->dest, "%s", dest);
  rq->overwrite_all = ow;
  __atomic_store_n(&FO.arc_cancel, 0, __ATOMIC_RELAXED);
  FO.busy = 1;
  dispatch_async_f(dispatch_get_global_queue(0, 0), rq, fo_arc_ext_bg);
}
static void fo_arc_ext_act(struct fo_blk *b, id act) {
  (void)act;
  char def[1024];
  snprintf(def, sizeof def, "%s_extracted", FO.file.real_path);
  fo_prompt(L("Extract To Folder", "解压到目录"),
            b->tag ? L("Existing files will be overwritten.", "将覆盖同名已有文件。") : L("Existing files will be skipped.", "已存在的同名文件将跳过。"),
            fo_str(def), fo_arc_ext_go, (void *)b->tag);
}
static void fo_arc_cancel_act(struct fo_blk *b, id act) { (void)b; (void)act; __atomic_store_n(&FO.arc_cancel, 1, __ATOMIC_RELAXED); }

static long fo_arc_secs(id me, SEL c, id t) {
  (void)me; (void)c; (void)t;
  return (FO.arc_list.pkg_meta ? 1 : 0) + (FO.arc_list.script_count ? 1 : 0) + 1;
}
static int fo_arc_sec_kind(long s) {
  int has_meta = FO.arc_list.pkg_meta != 0;
  int has_scr = FO.arc_list.script_count > 0;
  if (has_meta && s == 0) return 0; // Package Info
  if (has_scr && s == (has_meta ? 1 : 0)) return 1; // Maintainer scripts
  return 2; // Files
}
static id fo_arc_head(id me, SEL c, id t, long s) {
  (void)me; (void)c; (void)t;
  int k = fo_arc_sec_kind(s);
  if (k == 0) return L("Package Info · No Install", "安装包信息（只读 · 不执行安装）");
  if (k == 1) return L("Maintainer Scripts (View Only)", "维护脚本（仅查看，不运行）");
  char b[64]; snprintf(b, sizeof b, fo_zh ? "文件清单 (%zu 项)" : "Files (%zu items)", FO.arc_list.count);
  return fo_str(b);
}
static long fo_arc_rows(id me, SEL c, id t, long s) {
  (void)me; (void)c; (void)t;
  int k = fo_arc_sec_kind(s);
  if (k == 0) return 1;
  if (k == 1) return (long)FO.arc_list.script_count;
  return (long)FO.arc_list.count;
}
static id fo_arc_cell(id me, SEL c, id t, id ip) {
  (void)me; (void)c; (void)t;
  int k = fo_arc_sec_kind([ip section]);
  long row = [ip row];
  id cell = [[[C(UITableViewCell) alloc] initWithStyle:3 reuseIdentifier:0] autorelease];
  if (k == 0) {
    [[cell textLabel] setText:L("Metadata", "包信息")];
    [[cell detailTextLabel] setText:fo_str(FO.arc_list.pkg_meta)];
    [[cell detailTextLabel] setNumberOfLines:8];
    [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
    [cell setAccessoryType:1];
  } else if (k == 1 && (size_t)row < FO.arc_list.script_count) {
    [[cell textLabel] setText:fo_str(FO.arc_list.script_names[row])];
    [[cell detailTextLabel] setText:L("Tap to view script text", "点击查看脚本文本")];
    [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
    [cell setAccessoryType:1];
  } else if ((size_t)row < FO.arc_list.count) {
    const fo_arc_entry *e = &FO.arc_list.items[row];
    [[cell textLabel] setText:fo_str(e->path)];
    [[cell textLabel] setNumberOfLines:2];
    id sz = e->is_dir ? L("Folder", "文件夹") : e->is_link ? L("Symlink (not extracted)", "符号链接（不解压）")
          : [C(NSByteCountFormatter) stringFromByteCount:(long long)e->size countStyle:0];
    [[cell detailTextLabel] setText:sz];
    [[cell detailTextLabel] setTextColor:[C(UIColor) secondaryLabelColor]];
    [cell setAccessoryType:(e->is_dir || e->is_link) ? 0 : 1];
  }
  return cell;
}
static void fo_member_edit(struct fo_blk *b, id act) {
  (void)act;
  if (FO.busy || FO.file.ro || (size_t)b->tag >= FO.arc_list.count) return;
  id vc = (id)b->ctx;
  FO.member = (size_t)b->tag + 1;
  FO.tv = [vc view]; FO.root_vc = vc;
  fo_draft_key();
  [FO.nav setViewControllers:[C(NSArray) arrayWithObject:vc] animated:0];
  id acts = [C(NSMutableArray) array], left = [C(NSMutableArray) array];
  [acts addObject:fo_tool_act(L("Save", "保存"), @"square.and.arrow.down", (void *)fo_act_text_save, 0, 0)];
  [acts addObject:fo_tool_act(L("Hide Keyboard", "收起键盘"), @"keyboard.chevron.compact.down", (void *)fo_text_hide_kb, 0, 0)];
  [acts addObject:fo_tool_act(L("Find", "查找"), @"magnifyingglass", (void *)fo_act_find, 0, 0)];
  [acts addObject:fo_tool_act(L("Go to Line", "跳转行"), @"arrow.down.to.line", (void *)fo_act_goto_line, 0, 0)];
  [left addObject:fo_bar_btn(L("Save", "保存"), @"square.and.arrow.down", (void *)fo_act_text_save, 0, 0)];
  fo_style_nav(vc, [fo_str(FO.arc_list.items[FO.member - 1].path) lastPathComponent], [fo_str(FO.file.orig_path) lastPathComponent], 1, acts);
  fo_set_toolbar(vc, left);
  [FO.original_text release]; FO.original_text = [[FO.tv text] copy];
  id draft = fo_read_draft(0);
  if (draft) { [FO.tv setText:draft]; [draft release]; }
  [FO.tv setAutocorrectionType:1]; [FO.tv setSmartQuotesType:1]; [FO.tv setSmartDashesType:1];
  [FO.tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [FO.tv setEditable:1];
  [FO.tv becomeFirstResponder];
}

static void fo_arc_tap(id me, SEL c, id t, id ip) {
  (void)me; (void)c;
  [t deselectRowAtIndexPath:ip animated:1];
  int k = fo_arc_sec_kind([ip section]);
  long row = [ip row];
  if (k == 0) {
    id vc = [[[C(UIViewController) alloc] init] autorelease];
    id tv = [[[C(UITextView) alloc] init] autorelease];
    [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
    [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:13.0 weight:0]];
    [tv setText:fo_str(FO.arc_list.pkg_meta)];
    [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
    [vc setView:tv];
    fo_style_nav(vc, L("Package Info", "包信息"), 0, 0, 0);
    fo_set_toolbar(vc, 0);
    [FO.nav pushViewController:vc animated:1];
    return;
  }
  if (k == 1 && (size_t)row < FO.arc_list.script_count) {
    id vc = [[[C(UIViewController) alloc] init] autorelease];
    id tv = [[[C(UITextView) alloc] init] autorelease];
    [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
    [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:13.0 weight:0]];
    [tv setText:fo_str(FO.arc_list.script_texts[row])];
    [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
    [vc setView:tv];
    fo_style_nav(vc, fo_str(FO.arc_list.script_names[row]), L("Script · View only", "脚本 · 仅查看"), 0, 0);
    fo_set_toolbar(vc, 0);
    [FO.nav pushViewController:vc animated:1];
    return;
  }
  if ((size_t)row >= FO.arc_list.count) return;
  const fo_arc_entry *e = &FO.arc_list.items[row];
  if (e->is_dir || e->is_link) return;
  uint8_t *buf = 0; size_t blen = 0;
  fo_arc_status st = fo_arc_extract_entry(FO.arc_raw, FO.arc_raw_len, &FO.arc_list, (size_t)row, 2 * FO_MB, &buf, &blen);
  if (st != FO_ARC_OK) {
    fo_say(L("Preview Unavailable", "无法预览"), st == FO_ARC_TOO_LARGE ? L("Entry is larger than 2 MB.", "该条目超过 2 MB。") : L("Unsupported compression or corrupted entry.", "不支持的压缩方式或条目损坏。"));
    return;
  }
  id content = 0;
  int bom = 0, enc = fo_text_encoding(buf, blen, &bom);
  if (fo_plist_bounded(buf, blen) == FO_PL_BPLIST) {
    id d = [C(NSData) dataWithBytes:buf length:blen];
    unsigned long fmt = 0; id err = 0;
    id obj = [C(NSPropertyListSerialization) propertyListWithData:d options:0 format:&fmt error:&err];
    if (obj) content = [obj description];
  }
  int editable = 0;
  if (!content && enc != FO_ENC_BIN) {
    content = [[[C(NSString) alloc] initWithBytes:buf + bom length:blen - (size_t)bom encoding:fo_ns_enc(enc)] autorelease];
  }
  if (content && enc != FO_ENC_BIN && !FO.file.ro && !FO.arc_list.owned_buf &&
      FO.arc_raw_len <= 16 * FO_MB && (FO.arc_list.fmt == FO_ARC_ZIP || FO.arc_list.fmt == FO_ARC_IPA || FO.arc_list.fmt == FO_ARC_TAR)) {
    FO.enc = enc; FO.bom_len = bom;
    if (bom) memcpy(FO.bom, buf, (size_t)bom);
    const char *u = [content UTF8String];
    FO.nl_style = u ? fo_text_newline(u, strlen(u)) : FO_NL_LF;
    editable = 1;
  }
  if (!content) {
    fo_buf hx; fo_buf_init(&hx, 128 * 1024);
    fo_hex_format(buf, blen > 4096 ? 4096 : blen, 0, 8, &hx);
    content = fo_str(hx.data ? hx.data : "");
    fo_buf_free(&hx);
  }
  free(buf);
  id vc = [[[C(UIViewController) alloc] init] autorelease];
  id tv = [[[C(UITextView) alloc] init] autorelease];
  [tv setBackgroundColor:[C(UIColor) systemBackgroundColor]];
  [tv setEditable:0]; [tv setFont:[C(UIFont) monospacedSystemFontOfSize:13.0 weight:0]];
  [tv setText:content];
  [tv setTextContainerInset:(fo_inset){12, 10, 72, 10}];
  [vc setView:tv];
  id acts = [C(NSMutableArray) array], left = [C(NSMutableArray) array];
  if (editable) {
    [acts addObject:fo_tool_act(L("Edit Entry", "编辑此条目"), @"pencil", (void *)fo_member_edit, vc, row)];
    [left addObject:fo_bar_btn(L("Edit", "编辑"), @"pencil", (void *)fo_member_edit, vc, row)];
  }
  fo_style_nav(vc, [fo_str(e->path) lastPathComponent], 0, 0, acts);
  fo_set_toolbar(vc, left);
  [FO.nav pushViewController:vc animated:1];
}

struct fo_arc_open_res { fo_arc_status st; uint8_t *raw; size_t raw_len; fo_arc_list list; };
static void fo_arc_open_done(void *x) {
  struct fo_arc_open_res *r = (struct fo_arc_open_res *)x;
  fo_set_busy(0);
  if (!FO.open || !FO.nav) { fo_arc_free(&r->list); free(r->raw); free(r); return; }
  if (r->st != FO_ARC_OK) {
    fo_arc_free(&r->list); free(r->raw);
    [FO.tv setEditable:0];
    id m = r->st == FO_ARC_UNSUPPORTED ? L("This archive format (e.g. 7z / RAR / Zstd) is not supported by system libraries on this device.", "设备系统库不支持此压缩格式（如 7z / RAR / Zstd）。")
         : r->st == FO_ARC_TOO_LARGE ? L("Archive exceeds the 48 MB in-memory preview limit.", "压缩包超过 48 MB 内存预览上限。")
         : L("Could not open archive (invalid or corrupted).", "无法打开压缩包（格式无效或已损坏）。");
    [FO.tv setText:m];
    free(r); return;
  }
  FO.arc_raw = r->raw; FO.arc_raw_len = r->raw_len; FO.arc_list = r->list;
  // For IPA, extract Payload/*.app/Info.plist into pkg_meta if present
  if (FO.arc_list.fmt == FO_ARC_IPA && !FO.arc_list.pkg_meta) {
    for (size_t i = 0; i < FO.arc_list.count; ++i) {
      const char *p = FO.arc_list.items[i].path;
      if (!strncmp(p, "Payload/", 8) && strstr(p, ".app/Info.plist") && !strstr(strstr(p, ".app/Info.plist") + 15, "/")) {
        uint8_t *pb = 0; size_t pl = 0;
        if (fo_arc_extract_entry(FO.arc_raw, FO.arc_raw_len, &FO.arc_list, i, 512 * 1024, &pb, &pl) == FO_ARC_OK) {
          if (fo_plist_bounded(pb, pl) != FO_PL_INVALID) {
            id d = [C(NSData) dataWithBytes:pb length:pl];
            unsigned long fmt = 0; id err = 0;
            id dict = [C(NSPropertyListSerialization) propertyListWithData:d options:0 format:&fmt error:&err];
            if ([dict isKindOfClass:objc_getClass("NSDictionary")]) {
              fo_buf mb; fo_buf_init(&mb, 4096);
              static const char *const ks[] = { "CFBundleDisplayName", "CFBundleName", "CFBundleIdentifier", "CFBundleShortVersionString", "CFBundleVersion", "MinimumOSVersion" };
              for (unsigned j = 0; j < sizeof ks / sizeof *ks; ++j) {
                id v = [dict objectForKey:fo_str(ks[j])];
                if (v) fo_buf_printf(&mb, "%s: %s\n", ks[j], [[v description] UTF8String]);
              }
              FO.arc_list.pkg_meta = mb.data;
            }
          }
          free(pb);
        }
        break;
      }
    }
  }
  if (!fo_arc_cls) {
    fo_arc_cls = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidArcVC", 0);
    if (fo_arc_cls) {
      class_addMethod(fo_arc_cls, sel_registerName("numberOfSectionsInTableView:"), (IMP)Sgn((void *)fo_arc_secs), "q@:@");
      class_addMethod(fo_arc_cls, sel_registerName("tableView:numberOfRowsInSection:"), (IMP)Sgn((void *)fo_arc_rows), "q@:@q");
      class_addMethod(fo_arc_cls, sel_registerName("tableView:titleForHeaderInSection:"), (IMP)Sgn((void *)fo_arc_head), "@@:@q");
      class_addMethod(fo_arc_cls, sel_registerName("tableView:cellForRowAtIndexPath:"), (IMP)Sgn((void *)fo_arc_cell), "@@:@@");
      class_addMethod(fo_arc_cls, sel_registerName("tableView:didSelectRowAtIndexPath:"), (IMP)Sgn((void *)fo_arc_tap), "v@:@@");
      objc_registerClassPair(fo_arc_cls);
    }
  }
  id vc = [[[(id)fo_arc_cls alloc] initWithStyle:2] autorelease];
  id acts = [C(NSMutableArray) array], ext_m = [C(NSMutableArray) array], left = [C(NSMutableArray) array];
  [ext_m addObject:fo_tool_act(L("Extract (Skip Existing)…", "解压（跳过同名）…"), @"arrow.down.doc", (void *)fo_arc_ext_act, 0, 0)];
  [ext_m addObject:fo_tool_act(L("Extract (Overwrite)…", "解压（覆盖同名）…"), @"arrow.down.doc.fill", (void *)fo_arc_ext_act, 0, 1)];
  [ext_m addObject:fo_tool_act(L("Cancel Extraction", "取消解压"), @"xmark.circle", (void *)fo_arc_cancel_act, 0, 0)];
  for (unsigned long i = 0; i < [ext_m count]; ++i) [acts addObject:N(ext_m, i)];
  if (FO.arc_list.fmt == FO_ARC_DEB || FO.arc_list.fmt == FO_ARC_IPA)
    [acts addObject:fo_tool_act(L("Share / Open In…", "共享 / 用其他应用打开…"), @"square.and.arrow.up", (void *)fo_arc_share_act, 0, 0)];
  [left addObject:fo_bar_menu_btn(@"arrow.down.doc", ext_m)];
  if (!FO.file.ro) {
    [acts addObject:fo_tool_act(L("Edit Bytes", "字节编辑"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
    [left addObject:fo_bar_btn(L("Edit Bytes", "字节编辑"), @"number.square", (void *)fo_act_switch_hex, 0, 0)];
  }
  fo_style_nav(vc, [fo_str(FO.file.orig_path) lastPathComponent], FO.file.ro ? fo_ro_label(FO.file.ro) : 0, 1, acts);
  fo_set_toolbar(vc, left);
  [FO.nav setViewControllers:[C(NSArray) arrayWithObject:vc] animated:0];
  FO.root_vc = vc; FO.tv = 0;
  free(r);
}
static void fo_arc_open_bg(void *x) {
  (void)x;
  struct fo_arc_open_res *r = (struct fo_arc_open_res *)calloc(1, sizeof *r);
  if (FO.file.st.size <= 0 || FO.file.st.size > 48 * (long long)FO_MB) {
    r->st = FO.file.st.size > 48 * (long long)FO_MB ? FO_ARC_TOO_LARGE : FO_ARC_ERR;
  } else {
    size_t sz = (size_t)FO.file.st.size;
    r->raw = (uint8_t *)malloc(sz);
    if (!r->raw || pread(FO.file.fd, r->raw, sz, 0) != (long)sz) {
      free(r->raw); r->raw = 0; r->st = FO_ARC_ERR;
    } else {
      r->raw_len = sz;
      const char *dot = strrchr(FO.file.orig_path, '.'), *sl = strrchr(FO.file.orig_path, '/');
      const char *ext = (dot && (!sl || dot > sl)) ? dot + 1 : "";
      r->st = fo_arc_parse(r->raw, sz, ext, &r->list);
    }
  }
  dispatch_async_f(dispatch_get_main_queue(), r, fo_arc_open_done);
}
static void fo_open_archive_vc(void) {
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0, 0), 0, fo_arc_open_bg);
}
