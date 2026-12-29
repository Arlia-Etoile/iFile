// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// SQLite3 browser via dlopen, read-only (?mode=ro&immutable=1, PRAGMA query_only=ON, zero WAL/SHM creation), and edits of single cells.
#pragma once
#include "core_base.h"

// Validates SQLite 3 magic header and page size.
int fo_sqlite_header_ok(const uint8_t *p, size_t n);

// Builds file:<percent-encoded-path>?mode=ro&immutable=1 URI. Returns 1 on success.
int fo_sqlite_uri(const char *path, char *out, size_t cap);

// Escapes a SQLite identifier with surrounding double quotes. Returns 1 on success.
int fo_sqlite_quote_ident(const char *name, char *out, size_t cap);

// Verifies a user SQL string is a single read-only statement (SELECT / WITH / EXPLAIN / safe PRAGMA).
int fo_sqlite_query_is_readonly(const char *sql);

typedef struct fo_sql_db fo_sql_db;

typedef struct {
  char *name;
  char *type; // "table" or "view"
  char *sql;
} fo_sql_table;

typedef enum {
  FO_SQL_NULL = 0,
  FO_SQL_INT = 1,
  FO_SQL_FLOAT = 2,
  FO_SQL_TEXT = 3,
  FO_SQL_BLOB = 4
} fo_sql_type;

typedef struct {
  fo_sql_type type;
  char *text;      // formatted display text (or UTF-8 value)
  uint8_t *blob;   // raw bytes for BLOB (capped at 256 KB per cell)
  size_t blob_len;
  int partial;     // 1 if text is not the whole value (cut, or it has a NUL inside)
  int is_plist;    // 1 if BLOB starts with bplist00 or XML plist
} fo_sql_cell;

typedef struct {
  int ncols, nrows, truncated, editable;
  int64_t ids[200];
  char **cols;
  fo_sql_cell *cells; // nrows * ncols
} fo_sql_rows;

typedef struct {
  char table[256], column[256], value[8193];
  int64_t rowid;
  fo_sql_type type; // how value is stored
} fo_sql_edit;

typedef enum { FO_SQL_FAILED = 0, FO_SQL_DONE = 1, FO_SQL_BUSY = 2, FO_SQL_CHANGED = 3 } fo_sql_rc;

// Picks the type a new value is stored as: numbers stay numbers. Returns 0 if the text does not fit the cell.
int fo_sql_type_for(fo_sql_type old, const char *value, fo_sql_type *out);

// Changes one field of the database itself, in a transaction no other connection can be part of.
// same is asked once the lock is held; when it returns 0 nothing is written.
fo_sql_rc fo_sql_change_cell(const char *path, const fo_sql_edit *e, int (*same)(void *), void *ctx);

// Keeps every other connection out while the file is written directly. Returns 0 if the database is in use.
// *out stays 0 if SQLite can't read the file.
int fo_sql_lock(const char *path, fo_sql_db **out);
void fo_sql_unlock(fo_sql_db *db);

// Opens database strictly read-only with immutable=1 (no -wal/-shm, no recovery, no checkpoint).
int fo_sql_open(const char *path, fo_sql_db **out, char *err, size_t errcap);
void fo_sql_close(fo_sql_db *db);

// Lists tables and views (up to 1000).
int fo_sql_list_tables(fo_sql_db *db, fo_sql_table **out, size_t *count);
void fo_sql_free_tables(fo_sql_table *t, size_t count);

// Fetches a page of rows from a table/view (limit capped at 200).
int fo_sql_read_page(fo_sql_db *db, const char *table, int64_t offset, int limit, fo_sql_rows *out, char *err, size_t errcap);

// Runs a vetted read-only SQL query (limit capped at 200 rows).
int fo_sql_exec_ro(fo_sql_db *db, const char *sql, int max_rows, fo_sql_rows *out, char *err, size_t errcap);
void fo_sql_free_rows(fo_sql_rows *r);
