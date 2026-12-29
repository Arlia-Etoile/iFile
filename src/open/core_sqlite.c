// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "core_sqlite.h"
#include "core_text.h"
#ifdef FO_HOST_LIBC
#include <dlfcn.h>
#else
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
#endif

int fo_sqlite_header_ok(const uint8_t *p, size_t n) {
  if (!p || n < 18 || memcmp(p, "SQLite format 3\0", 16)) return 0;
  uint16_t ps = fo_be16(p + 16);
  if (ps == 1) return 1; // 65536
  return ps >= 512 && (ps & (ps - 1)) == 0;
}

int fo_sqlite_uri(const char *path, char *out, size_t cap) {
  static const char hx[] = "0123456789ABCDEF";
  if (!path || path[0] != '/' || !out || cap < 32) return 0;
  const char *pfx = "file:", *sfx = "?mode=ro&immutable=1";
  size_t pos = 0, pl = strlen(pfx), sl = strlen(sfx);
  if (pl + sl + 2 > cap) return 0;
  memcpy(out, pfx, pl);
  pos = pl;
  for (const unsigned char *s = (const unsigned char *)path; *s; ++s) {
    unsigned char c = *s;
    int safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
               c == '/' || c == '-' || c == '_' || c == '.' || c == '~';
    if (safe) {
      if (pos + 1 + sl + 1 > cap) return 0;
      out[pos++] = (char)c;
    } else {
      if (pos + 3 + sl + 1 > cap) return 0;
      out[pos++] = '%';
      out[pos++] = hx[c >> 4];
      out[pos++] = hx[c & 15];
    }
  }
  memcpy(out + pos, sfx, sl + 1);
  return 1;
}

int fo_sqlite_quote_ident(const char *name, char *out, size_t cap) {
  if (!name || !*name || !out || cap < 4) return 0;
  size_t pos = 0;
  out[pos++] = '"';
  for (const char *s = name; *s; ++s) {
    if (*s == '"') {
      if (pos + 3 >= cap) return 0;
      out[pos++] = '"'; out[pos++] = '"';
    } else {
      if (pos + 2 >= cap) return 0;
      out[pos++] = *s;
    }
  }
  out[pos++] = '"';
  out[pos] = 0;
  return 1;
}

static const char *skip_sql_ws(const char *s) {
  while (*s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    if (s[0] == '-' && s[1] == '-') {
      s += 2;
      while (*s && *s != '\n') s++;
      continue;
    }
    if (s[0] == '/' && s[1] == '*') {
      s += 2;
      while (*s && !(s[0] == '*' && s[1] == '/')) s++;
      if (!*s) return 0;
      s += 2;
      continue;
    }
    break;
  }
  return s;
}

static int kw_match(const char *s, const char *kw) {
  size_t l = strlen(kw);
  for (size_t i = 0; i < l; ++i)
    if (fo_lower((unsigned char)s[i]) != fo_lower((unsigned char)kw[i])) return 0;
  unsigned char next = (unsigned char)s[l];
  return !next || next == ' ' || next == '\t' || next == '\r' || next == '\n' || next == '(' || next == ';' || next == '-';
}

int fo_sqlite_query_is_readonly(const char *sql) {
  if (!sql) return 0;
  const char *s = skip_sql_ws(sql);
  if (!s || !*s) return 0;
  int ok_head = 0, is_pragma = 0;
  if (kw_match(s, "SELECT") || kw_match(s, "WITH") || kw_match(s, "EXPLAIN")) ok_head = 1;
  else if (kw_match(s, "PRAGMA")) { ok_head = 1; is_pragma = 1; }
  if (!ok_head) return 0;

  // Reject multiple statements (anything non-ws/comment after a ';' outside quotes/comments).
  char quote = 0;
  int seen_semi = 0;
  for (const char *p = s; *p; ++p) {
    if (quote) {
      if (*p == quote) {
        if (p[1] == quote) p++;
        else quote = 0;
      }
      continue;
    }
    if (*p == '\'' || *p == '"') { quote = *p; continue; }
    if (*p == '-' && p[1] == '-') { while (*p && *p != '\n') p++; if (!*p) break; continue; }
    if (*p == '/' && p[1] == '*') {
      p += 2;
      while (*p && !(p[0] == '*' && p[1] == '/')) p++;
      if (!*p) return 0;
      p++;
      continue;
    }
    if (*p == ';') {
      if (seen_semi) return 0;
      seen_semi = 1;
      const char *rest = skip_sql_ws(p + 1);
      if (!rest || *rest) return 0;
      break;
    }
    if (is_pragma && *p == '=') return 0; // PRAGMA x = y mutates state
  }
  if (quote) return 0;

  if (is_pragma) {
    const char *a = skip_sql_ws(s + 6);
    if (!a || !*a) return 0;
    static const char *const safe_pragmas[] = {
      "table_info", "table_xinfo", "table_list", "index_list", "index_info",
      "foreign_key_list", "database_list", "page_count", "page_size",
      "encoding", "user_version", "schema_version", "application_id",
      "integrity_check", "quick_check", "compile_options", "collation_list"
    };
    int allowed = 0;
    for (unsigned i = 0; i < sizeof safe_pragmas / sizeof *safe_pragmas; ++i)
      if (kw_match(a, safe_pragmas[i])) { allowed = 1; break; }
    if (!allowed) return 0;
  }
  return 1;
}

// --- Dynamic SQLite3 loader ---
typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;

static struct {
  int tried, ok;
  int (*bind_text)(sqlite3_stmt *, int, const char *, int, void (*)(void *));
  int (*bind_int64)(sqlite3_stmt *, int, int64_t);
  int (*bind_double)(sqlite3_stmt *, int, double);
  int (*bind_null)(sqlite3_stmt *, int);
  int (*file_control)(sqlite3 *, const char *, int, void *);
  int (*changes)(sqlite3 *);
  int (*open_v2)(const char *, sqlite3 **, int, const char *);
  int (*close_v2)(sqlite3 *);
  int (*exec)(sqlite3 *, const char *, int (*)(void *, int, char **, char **), void *, char **);
  int (*prepare_v2)(sqlite3 *, const char *, int, sqlite3_stmt **, const char **);
  int (*step)(sqlite3_stmt *);
  int (*finalize)(sqlite3_stmt *);
  int (*column_count)(sqlite3_stmt *);
  const char *(*column_name)(sqlite3_stmt *, int);
  int (*column_type)(sqlite3_stmt *, int);
  int64_t (*column_int64)(sqlite3_stmt *, int);
  double (*column_double)(sqlite3_stmt *, int);
  const unsigned char *(*column_text)(sqlite3_stmt *, int);
  const void *(*column_blob)(sqlite3_stmt *, int);
  int (*column_bytes)(sqlite3_stmt *, int);
  const char *(*errmsg)(sqlite3 *);
  int (*stmt_readonly)(sqlite3_stmt *);
} SQ;

static int sq_load(void) {
  if (SQ.tried) return SQ.ok;
  SQ.tried = 1;
#ifdef __APPLE__
  void *h = dlopen("/usr/lib/libsqlite3.dylib", 1);
#else
  void *h = dlopen("libsqlite3.so.0", 1);
  if (!h) h = dlopen("libsqlite3.so", 1);
#endif
  if (!h) return 0;
  SQ.bind_text = dlsym(h, "sqlite3_bind_text");
  SQ.bind_int64 = dlsym(h, "sqlite3_bind_int64");
  SQ.bind_double = dlsym(h, "sqlite3_bind_double");
  SQ.bind_null = dlsym(h, "sqlite3_bind_null");
  SQ.file_control = dlsym(h, "sqlite3_file_control");
  SQ.changes = dlsym(h, "sqlite3_changes");
  SQ.open_v2 = (int (*)(const char *, sqlite3 **, int, const char *))dlsym(h, "sqlite3_open_v2");
  SQ.close_v2 = (int (*)(sqlite3 *))dlsym(h, "sqlite3_close_v2");
  SQ.exec = (int (*)(sqlite3 *, const char *, int (*)(void *, int, char **, char **), void *, char **))dlsym(h, "sqlite3_exec");
  SQ.prepare_v2 = (int (*)(sqlite3 *, const char *, int, sqlite3_stmt **, const char **))dlsym(h, "sqlite3_prepare_v2");
  SQ.step = (int (*)(sqlite3_stmt *))dlsym(h, "sqlite3_step");
  SQ.finalize = (int (*)(sqlite3_stmt *))dlsym(h, "sqlite3_finalize");
  SQ.column_count = (int (*)(sqlite3_stmt *))dlsym(h, "sqlite3_column_count");
  SQ.column_name = (const char *(*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_name");
  SQ.column_type = (int (*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_type");
  SQ.column_int64 = (int64_t (*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_int64");
  SQ.column_double = (double (*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_double");
  SQ.column_text = (const unsigned char *(*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_text");
  SQ.column_blob = (const void *(*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_blob");
  SQ.column_bytes = (int (*)(sqlite3_stmt *, int))dlsym(h, "sqlite3_column_bytes");
  SQ.errmsg = (const char *(*)(sqlite3 *))dlsym(h, "sqlite3_errmsg");
  SQ.stmt_readonly = (int (*)(sqlite3_stmt *))dlsym(h, "sqlite3_stmt_readonly");
  SQ.ok = SQ.open_v2 && SQ.close_v2 && SQ.prepare_v2 && SQ.step && SQ.finalize &&
          SQ.column_count && SQ.column_name && SQ.column_type && SQ.column_int64 &&
          SQ.column_double && SQ.column_text && SQ.column_blob && SQ.column_bytes && SQ.errmsg;
  return SQ.ok;
}

struct fo_sql_db { sqlite3 *h; };

static char *dup_str(const char *s, size_t max_len) {
  if (!s) s = "";
  size_t n = strlen(s);
  if (max_len && n > max_len) n = max_len;
  char *r = (char *)malloc(n + 1);
  if (!r) return 0;
  memcpy(r, s, n);
  r[n] = 0;
  return r;
}

int fo_sql_open(const char *path, fo_sql_db **out, char *err, size_t errcap) {
  if (out) *out = 0;
  if (!sq_load()) {
    if (err && errcap) snprintf(err, errcap, "libsqlite3 unavailable");
    return 0;
  }
  char uri[3200];
  if (!fo_sqlite_uri(path, uri, sizeof uri)) {
    if (err && errcap) snprintf(err, errcap, "Invalid database path");
    return 0;
  }
  sqlite3 *h = 0;
  // SQLITE_OPEN_READONLY (0x1) | SQLITE_OPEN_URI (0x40)
  int rc = SQ.open_v2(uri, &h, 0x00000041, 0);
  if (rc != 0 || !h) {
    if (err && errcap) snprintf(err, errcap, "%s", h ? SQ.errmsg(h) : "Cannot open SQLite database");
    if (h) SQ.close_v2(h);
    return 0;
  }
  if (SQ.exec) SQ.exec(h, "PRAGMA query_only = ON;", 0, 0, 0);
  fo_sql_db *db = (fo_sql_db *)calloc(1, sizeof *db);
  if (!db) { SQ.close_v2(h); return 0; }
  db->h = h;
  *out = db;
  return 1;
}

void fo_sql_close(fo_sql_db *db) {
  if (!db) return;
  if (db->h && SQ.close_v2) SQ.close_v2(db->h);
  free(db);
}

int fo_sql_list_tables(fo_sql_db *db, fo_sql_table **out, size_t *count) {
  if (out) *out = 0;
  if (count) *count = 0;
  if (!db || !db->h || !out || !count) return 0;
  sqlite3_stmt *st = 0;
  const char *q = "SELECT name, type, COALESCE(sql, '') FROM sqlite_master WHERE type IN ('table','view') ORDER BY type, name LIMIT 1000;";
  if (SQ.prepare_v2(db->h, q, -1, &st, 0) != 0) return 0;
  size_t cap = 16, n = 0;
  fo_sql_table *arr = (fo_sql_table *)calloc(cap, sizeof *arr);
  if (!arr) { SQ.finalize(st); return 0; }
  while (SQ.step(st) == 100) { // SQLITE_ROW
    if (n >= cap) {
      size_t nc = cap * 2;
      fo_sql_table *na = (fo_sql_table *)realloc(arr, nc * sizeof *arr);
      if (!na) break;
      arr = na; cap = nc;
    }
    const char *nm = (const char *)SQ.column_text(st, 0);
    const char *ty = (const char *)SQ.column_text(st, 1);
    const char *sq = (const char *)SQ.column_text(st, 2);
    arr[n].name = dup_str(nm, 512);
    arr[n].type = dup_str(ty, 32);
    arr[n].sql = dup_str(sq, 16384);
    n++;
  }
  SQ.finalize(st);
  *out = arr;
  *count = n;
  return 1;
}

void fo_sql_free_tables(fo_sql_table *t, size_t count) {
  if (!t) return;
  for (size_t i = 0; i < count; ++i) {
    free(t[i].name); free(t[i].type); free(t[i].sql);
  }
  free(t);
}

static int run_stmt(int rowids, fo_sql_db *db, const char *sql, int max_rows, fo_sql_rows *out, char *err, size_t errcap) {
  memset(out, 0, sizeof *out);
  if (max_rows <= 0 || max_rows > 200) max_rows = 100;
  sqlite3_stmt *st = 0;
  const char *tail = 0;
  if (SQ.prepare_v2(db->h, sql, -1, &st, &tail) != 0 || !st) {
    if (err && errcap) snprintf(err, errcap, "%s", SQ.errmsg(db->h));
    if (st) SQ.finalize(st);
    return 0;
  }
  if (SQ.stmt_readonly && !SQ.stmt_readonly(st)) {
    SQ.finalize(st);
    if (err && errcap) snprintf(err, errcap, "Query is not read-only");
    return 0;
  }
  int nc = SQ.column_count(st) - rowids;
  out->editable = rowids && nc > 0 && nc <= 128;
  if (out->editable) {
    for (int i = 0; i < nc; ++i) {
      const char *name = SQ.column_name(st, i);
      if (!name || strlen(name) >= 255 || fo_ieq(name, "_rowid_")) out->editable = 0;
    }
  }
  if (nc < 0) nc = 0;
  if (nc > 128) nc = 128;
  out->ncols = nc;
  if (nc > 0) {
    out->cols = (char **)calloc((size_t)nc, sizeof(char *));
    for (int i = 0; i < nc; ++i) out->cols[i] = dup_str(SQ.column_name(st, i), 256);
  }
  int rcap = 32, nr = 0;
  fo_sql_cell *cells = nc > 0 ? (fo_sql_cell *)calloc((size_t)rcap * (size_t)nc, sizeof *cells) : 0;
  int rc;
  while ((rc = SQ.step(st)) == 100) {
    if (out->editable) {
      if (SQ.column_type(st, nc) != 1) out->editable = 0;
      else if (nr < 200) out->ids[nr] = SQ.column_int64(st, nc);
    }
    if (nr >= max_rows) { out->truncated = 1; break; }
    if (nc > 0 && nr >= rcap) {
      int nrc = rcap * 2;
      fo_sql_cell *ncells = (fo_sql_cell *)realloc(cells, (size_t)nrc * (size_t)nc * sizeof *cells);
      if (!ncells) { out->truncated = 1; break; }
      cells = ncells; rcap = nrc;
    }
    for (int i = 0; i < nc; ++i) {
      fo_sql_cell *c = &cells[(size_t)nr * (size_t)nc + (size_t)i];
      memset(c, 0, sizeof *c);
      int t = SQ.column_type(st, i);
      if (t == 5) { // SQLITE_NULL
        c->type = FO_SQL_NULL;
        c->text = dup_str("NULL", 8);
      } else if (t == 1) { // SQLITE_INTEGER
        c->type = FO_SQL_INT;
        char b[64]; snprintf(b, sizeof b, "%lld", (long long)SQ.column_int64(st, i));
        c->text = dup_str(b, 64);
      } else if (t == 2) { // SQLITE_FLOAT
        c->type = FO_SQL_FLOAT;
        char b[64]; snprintf(b, sizeof b, "%.15g", SQ.column_double(st, i));
        c->text = dup_str(b, 64);
      } else if (t == 3) { // SQLITE_TEXT
        c->type = FO_SQL_TEXT;
        const char *tx = (const char *)SQ.column_text(st, i);
        c->text = dup_str(tx, 8192);
        c->partial = !c->text || strlen(c->text) != (size_t)SQ.column_bytes(st, i);
      } else if (t == 4) { // SQLITE_BLOB
        c->type = FO_SQL_BLOB;
        int bl = SQ.column_bytes(st, i);
        const uint8_t *bp = (const uint8_t *)SQ.column_blob(st, i);
        if (bl > 0 && bp) {
          size_t keep = (size_t)bl > 262144 ? 262144 : (size_t)bl;
          c->blob = (uint8_t *)malloc(keep);
          if (c->blob) { memcpy(c->blob, bp, keep); c->blob_len = keep; }
          if (keep >= 8 && !memcmp(bp, "bplist00", 8)) c->is_plist = 1;
          else if (keep >= 6 && !memcmp(bp, "<?xml", 5)) {
            for (size_t j = 5; j + 6 <= keep; ++j) if (!memcmp(bp + j, "<plist", 6)) { c->is_plist = 1; break; }
          }
        }
        char b[64];
        snprintf(b, sizeof b, c->is_plist ? "<plist BLOB, %d B>" : "<BLOB, %d B>", bl);
        c->text = dup_str(b, 64);
      }
    }
    nr++;
  }
  SQ.finalize(st);
  if (rc != 101 && rc != 100 && err && errcap) snprintf(err, errcap, "%s", SQ.errmsg(db->h));
  out->nrows = nr;
  out->cells = cells;
  return 1;
}

int fo_sql_read_page(fo_sql_db *db, const char *table, int64_t offset, int limit, fo_sql_rows *out, char *err, size_t errcap) {
  if (!db || !db->h || !table || !out) return 0;
  if (offset < 0) offset = 0;
  if (limit <= 0 || limit > 200) limit = 100;
  char qname[1024], sql[1200];
  if (!fo_sqlite_quote_ident(table, qname, sizeof qname)) return 0;
  snprintf(sql, sizeof sql, "SELECT *, _rowid_ FROM %s ORDER BY _rowid_ LIMIT %d OFFSET %lld;", qname, limit + 1, (long long)offset);
  if (run_stmt(1, db, sql, limit, out, 0, 0)) return 1;
  snprintf(sql, sizeof sql, "SELECT * FROM %s LIMIT %d OFFSET %lld;", qname, limit + 1, (long long)offset);
  if (!run_stmt(0, db, sql, limit, out, err, errcap)) return 0;
  return 1;
}

int fo_sql_exec_ro(fo_sql_db *db, const char *sql, int max_rows, fo_sql_rows *out, char *err, size_t errcap) {
  if (!db || !db->h || !sql || !out) return 0;
  if (!fo_sqlite_query_is_readonly(sql)) {
    if (err && errcap) snprintf(err, errcap, "Only single read-only SELECT / EXPLAIN / safe PRAGMA queries are allowed");
    return 0;
  }
  return run_stmt(0, db, sql, max_rows, out, err, errcap);
}

void fo_sql_free_rows(fo_sql_rows *r) {
  if (!r) return;
  if (r->cols) {
    for (int i = 0; i < r->ncols; ++i) free(r->cols[i]);
    free(r->cols);
  }
  if (r->cells) {
    size_t total = (size_t)r->nrows * (size_t)r->ncols;
    for (size_t i = 0; i < total; ++i) {
      free(r->cells[i].text);
      free(r->cells[i].blob);
    }
    free(r->cells);
  }
  memset(r, 0, sizeof *r);
}

int fo_sql_type_for(fo_sql_type old, const char *value, fo_sql_type *out) {
  int64_t i; uint64_t u; double d;
  *out = old == FO_SQL_NULL ? FO_SQL_TEXT : old; // the column's declared type still turns text into a number
  if (*out == FO_SQL_TEXT) return 1;
  if (old == FO_SQL_INT && fo_parse_int(value, &i, &u) == 1) return 1;
  *out = FO_SQL_FLOAT;
  return old != FO_SQL_BLOB && fo_parse_real(value, &d) && (old == FO_SQL_FLOAT || strpbrk(value, ".eE"));
}

static fo_sql_rc sq_exec(sqlite3 *h, const char *sql) {
  int rc = SQ.exec(h, sql, 0, 0, 0) & 255;
  return !rc ? FO_SQL_DONE : rc == 5 || rc == 6 ? FO_SQL_BUSY : FO_SQL_FAILED; // SQLITE_BUSY, SQLITE_LOCKED
}

static sqlite3 *sq_open_exclusive(const char *path, fo_sql_rc *rc) {
  sqlite3 *h = 0;
  *rc = FO_SQL_FAILED;
  if (!path || !sq_load() || !SQ.exec) return 0;
  if (!SQ.open_v2(path, &h, 2, 0)) {
    int keep = 0;
    *rc = sq_exec(h, "PRAGMA busy_timeout=800; PRAGMA locking_mode=EXCLUSIVE; PRAGMA trusted_schema=OFF; PRAGMA foreign_keys=ON;");
    if (SQ.file_control) SQ.file_control(h, 0, 10, &keep); // SQLITE_FCNTL_PERSIST_WAL: leave no -wal behind
    if (*rc == FO_SQL_DONE) *rc = sq_exec(h, "BEGIN EXCLUSIVE");
    if (*rc == FO_SQL_DONE) return h;
  }
  if (h) SQ.close_v2(h);
  return 0;
}

int fo_sql_lock(const char *path, fo_sql_db **out) {
  fo_sql_rc rc;
  *out = 0;
  sqlite3 *h = sq_open_exclusive(path, &rc);
  if (!h) return rc != FO_SQL_BUSY;
  if (!(*out = calloc(1, sizeof **out))) { SQ.close_v2(h); return 0; }
  (*out)->h = h;
  return 1;
}

void fo_sql_unlock(fo_sql_db *db) {
  if (!db) return;
  sq_exec(db->h, "ROLLBACK");
  fo_sql_close(db);
}

fo_sql_rc fo_sql_change_cell(const char *path, const fo_sql_edit *e, int (*same)(void *), void *ctx) {
  char t[1024], col[1024], sql[2304];
  int64_t i = 0; uint64_t u; double d = 0;
  fo_sql_rc rc;
  if (!sq_load() || !SQ.changes || !SQ.bind_text || !SQ.bind_int64 || !SQ.bind_double || !SQ.bind_null ||
      !fo_sqlite_quote_ident(e->table, t, sizeof t) || !fo_sqlite_quote_ident(e->column, col, sizeof col)) return FO_SQL_FAILED;
  if ((e->type == FO_SQL_INT && fo_parse_int(e->value, &i, &u) != 1) ||
      (e->type == FO_SQL_FLOAT && !fo_parse_real(e->value, &d)) || e->type == FO_SQL_BLOB) return FO_SQL_FAILED;
  sqlite3 *h = sq_open_exclusive(path, &rc);
  if (!h) return rc;
  sqlite3_stmt *st = 0;
  if (same && !same(ctx)) { rc = FO_SQL_CHANGED; goto done; }
  rc = FO_SQL_FAILED;
  snprintf(sql, sizeof sql, "UPDATE %s SET %s=?1 WHERE _rowid_=%lld", t, col, (long long)e->rowid);
  if (SQ.prepare_v2(h, sql, -1, &st, 0) || !st) goto done;
  if (e->type == FO_SQL_INT ? SQ.bind_int64(st, 1, i) : e->type == FO_SQL_FLOAT ? SQ.bind_double(st, 1, d)
      : e->type == FO_SQL_NULL ? SQ.bind_null(st, 1) : SQ.bind_text(st, 1, e->value, -1, 0)) goto done;
  if (SQ.step(st) != 101 || SQ.changes(h) != 1) goto done;
  SQ.finalize(st); st = 0;
  rc = sq_exec(h, "COMMIT");
  if (rc == FO_SQL_DONE) sq_exec(h, "PRAGMA wal_checkpoint(TRUNCATE)");
done:
  if (st) SQ.finalize(st);
  if (rc != FO_SQL_DONE) sq_exec(h, "ROLLBACK");
  SQ.close_v2(h);
  return rc;
}
