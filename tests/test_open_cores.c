// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host unit tests (ASan + UBSan) for all iDroidFileOpen pure-C cores.
#define FO_HOST_LIBC 1
#include <assert.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "open/core_detect.h"
#include "open/core_text.h"
#include "open/core_plist.h"
#include "open/core_hex.h"
#include "open/core_sqlite.h"
#include "open/core_archive.h"
#include "open/core_macho.h"
#include "open/core_md.h"

static void test_markdown(void) {
  const char *s = "# Title\r\n- [x] **done**\n> quote\n~~~\n*raw*\n~~~\n[link](local)\n";
  assert(fo_detect((const uint8_t *)s, strlen(s), "MD") == FO_MD);
  assert(fo_detect(NULL, 0, "markdown") == FO_MD);
  assert(fo_should_intercept_tap((const uint8_t *)s, strlen(s), "md"));
  fo_md_doc doc;
  assert(fo_md_parse(s, strlen(s), &doc));
  assert(doc.count && doc.spans[0].style == MD_H1);
  assert(strstr(doc.text.data, "done") && strstr(doc.text.data, "*raw*") && strstr(doc.text.data, "link (local)"));
  assert(!strstr(doc.text.data, "**done**"));
  fo_md_free(&doc);
  assert(fo_md_parse("",0,&doc)); fo_md_free(&doc);
  puts("test_markdown OK");
}

static void test_detect(void) {
  const uint8_t png[] = {0x89,'P','N','G','\r','\n',0x1a,'\n',0,0,0,13};
  assert(fo_is_preview_native(png, sizeof png, "png") == 1);
  assert(fo_detect(png, sizeof png, "png") == FO_NONE);
  assert(fo_should_intercept_tap(png, sizeof png, "png") == 0);
  // Misnamed PNG (.dat) is STILL detected by magic as Preview-native!
  assert(fo_detect(png, sizeof png, "dat") == FO_NONE);

  const uint8_t pdf[] = "%PDF-1.7\n";
  assert(fo_detect(pdf, sizeof pdf - 1, "pdf") == FO_NONE);

  const uint8_t html[] = "<!doctype html><html><body>Hi</body></html>";
  assert(fo_detect(html, sizeof html - 1, "html") == FO_NONE);

  const uint8_t bpl[] = "bplist00\x08";
  assert(fo_detect(bpl, sizeof bpl - 1, "dat") == FO_PLIST);
  assert(fo_should_intercept_tap(bpl, sizeof bpl - 1, "plist") == 1);

  const uint8_t sq[] = "SQLite format 3\0\x10\x00";
  assert(fo_detect(sq, sizeof sq - 1, "dat") == FO_SQLITE);
  assert(fo_should_intercept_tap(sq, sizeof sq - 1, "sqlite") == 1);

  const uint8_t mo[] = {0xcf, 0xfa, 0xed, 0xfe, 0x0c, 0, 0, 1};
  assert(fo_detect(mo, sizeof mo, "") == FO_MACHO);
  const uint8_t jcls[] = {0xca, 0xfe, 0xba, 0xbe, 0x00, 0x00, 0x00, 0x3d}; // Java class v61
  assert(fo_detect(jcls, sizeof jcls, "class") != FO_MACHO);
  const uint8_t fat[] = {0xca, 0xfe, 0xba, 0xbe, 0x00, 0x00, 0x00, 0x02}; // 2-arch fat Mach-O
  assert(fo_detect(fat, sizeof fat, "") == FO_MACHO);

  const uint8_t zip[] = {'P','K',3,4,20,0};
  assert(fo_detect(zip, sizeof zip, "zip") == FO_ARCHIVE);
  assert(fo_detect(zip, sizeof zip, "ipa") == FO_PKG);
  assert(fo_detect(zip, sizeof zip, "docx") == FO_NONE); // Office -> Preview!

  const uint8_t deb[] = "!<arch>\ndebian-binary   ";
  assert(fo_detect(deb, sizeof deb - 1, "deb") == FO_PKG);

  const uint8_t otf[] = {'O','T','T','O',0,12};
  assert(fo_detect(otf, sizeof otf, "otf") == FO_FONT);
  assert(fo_should_intercept_tap(otf, sizeof otf, "otf") == 1);

  const uint8_t js[] = "{\"a\":1,\"b\":[true]}";
  assert(fo_detect(js, sizeof js - 1, "json") == FO_JSON);

  const uint8_t xpl[] = "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict/></plist>";
  assert(fo_detect(xpl, sizeof xpl - 1, "plist") == FO_PLIST);

  const uint8_t xdoc[] = "<?xml version=\"1.0\"?><root><a/></root>";
  assert(fo_detect(xdoc, sizeof xdoc - 1, "xml") == FO_XML);

  const uint8_t raw[16] = {0, 1, 2, 3, 255, 254, 0, 99, 128, 129, 0, 0, 5, 6, 7, 8};
  assert(fo_detect(raw, sizeof raw, "bin") == FO_HEX);
  assert(fo_should_intercept_tap(raw, sizeof raw, "bin") == 1);
  printf("test_detect OK\n");
}

static void test_text(void) {
  fo_buf mixed; fo_buf_init(&mixed, 128);
  assert(fo_text_preserve_breaks("Title2\nA\nB\n", 11, "Title\nA\rB\r\n", 11, FO_NL_LF, &mixed));
  assert(mixed.len == 12 && !memcmp(mixed.data, "Title2\nA\rB\r\n", 12));
  fo_buf_free(&mixed);
  int bom = 0;
  assert(fo_text_encoding((const uint8_t *)"\xef\xbb\xbf""hi", 5, 0, &bom) == FO_ENC_UTF8 && bom == 3);
  assert(fo_text_encoding((const uint8_t *)"\xff\xfe""a\0", 4, 0, &bom) == FO_ENC_UTF16LE && bom == 2);
  assert(fo_text_encoding((const uint8_t *)"\xfe\xff\0a", 4, 0, &bom) == FO_ENC_UTF16BE && bom == 2);
  assert(fo_text_encoding((const uint8_t *)"\xe4\xb8\xad\xe6\x96\x87", 6, 0, &bom) == FO_ENC_UTF8 && bom == 0);
  assert(fo_text_encoding((const uint8_t *)"\xd6\xd0\xce\xc4", 4, 0, &bom) == FO_ENC_GB18030 && bom == 0);
  const uint8_t nul_bin[] = {'a', 0, 'b', 1, 2, 3, 4};
  assert(fo_text_encoding(nul_bin, sizeof nul_bin, 0, &bom) == FO_ENC_BIN);

  const char *crlf = "line1\r\nline2\r\nline3";
  assert(fo_text_newline(crlf, strlen(crlf)) == FO_NL_CRLF);
  assert(fo_line_offset(crlf, strlen(crlf), 1) == 0);
  assert(fo_line_offset(crlf, strlen(crlf), 2) == 7);
  assert(fo_line_offset(crlf, strlen(crlf), 3) == 14);
  assert(fo_line_offset(crlf, strlen(crlf), 4) == (size_t)-1);

  fo_buf out; fo_buf_init(&out, 4096);
  assert(fo_text_apply_newline("a\nb\nc", 5, FO_NL_CRLF, &out));
  assert(!strcmp(out.data, "a\r\nb\r\nc"));
  fo_buf_free(&out);

  fo_buf_init(&out, 4096);
  assert(fo_json_pretty("{\"k\":[1,true,null,\"x\\n\"]}", 25, &out));
  assert(strstr(out.data, "\"k\": [") && strstr(out.data, "true,"));
  fo_buf_free(&out);

  fo_buf_init(&out, 4096);
  assert(!fo_json_pretty("{\"bad\":", 7, &out));
  fo_buf_free(&out);

  fo_buf_init(&out, 4096);
  assert(fo_xml_pretty("<?xml version=\"1.0\"?><root><a k=\"1\">hi</a><b/></root>", 53, &out));
  assert(strstr(out.data, "  <a k=\"1\">"));
  fo_buf_free(&out);

  // Reject XXE / internal DOCTYPE subset
  fo_buf_init(&out, 4096);
  const char *xxe = "<!DOCTYPE x [ <!ENTITY a \"b\"> ]><x/>";
  assert(!fo_xml_pretty(xxe, strlen(xxe), &out));
  fo_buf_free(&out);

  assert(fo_tail_offset(100000, 65536) == 34464);
  assert(fo_tail_offset(100, 65536) == 0);
  printf("test_text OK\n");
}

static void test_text_parts(void) {
  // Chinese text, cut at every place: 4096 bytes are what the caller reads of a longer file.
  static const struct { const char *line; size_t n; int enc; } kinds[] = {
    {"\xe4\xb8\xad\xe6\x96\x87 log\n", 11, FO_ENC_UTF8},
    {"\xd6\xd0\xce\xc4 log\n", 9, FO_ENC_GB18030},
    {"\x81\x30\x81\x30\xd6\xd0\n", 7, FO_ENC_GB18030},
    {"\xf0\x9f\x98\x80\xe4\xb8\xad", 7, FO_ENC_UTF8},
    {"\xd6\xd0\xce\xc4\xb9\xfa", 6, FO_ENC_GB18030},
    {"a\0b\0\n\0", 6, FO_ENC_UTF16LE},
  };
  uint8_t buf[9000];
  for (size_t k = 0; k < sizeof kinds / sizeof *kinds; ++k) {
    for (size_t i = 0; i < sizeof buf; ++i) buf[i] = (uint8_t)kinds[k].line[i % kinds[k].n];
    for (size_t shift = 0; shift < kinds[k].n; ++shift) {
      size_t lead = 0;
      // From the start, ending anywhere.
      assert(fo_text_encoding(buf, 4096 + shift, 1, 0) == kinds[k].enc);
      // Starting anywhere: what follows lead is whole text again.
      int enc = fo_text_chunk(buf + shift, 5000, (int64_t)shift, 0, 1, &lead);
      assert(enc == kinds[k].enc && lead < 4096);
      if (kinds[k].line[kinds[k].n - 1] == '\n') assert((shift + lead) % kinds[k].n == 0);
      if (enc == FO_ENC_UTF8) assert((buf[shift + lead] & 0xc0) != 0x80);
      if (enc == FO_ENC_UTF16LE) assert((shift + lead) % 2 == 0);
      assert(fo_text_chunk(buf + shift, 5000, (int64_t)shift, kinds[k].enc, 1, &lead) == kinds[k].enc);
    }
    if (kinds[k].enc != FO_ENC_UTF16LE)
      for (size_t shift = 0; shift < kinds[k].n; ++shift) {
        uint8_t h[4096];
        memset(h, 'a', shift);
        memcpy(h + shift, buf, sizeof h - shift);
        assert(fo_detect(h, sizeof h, "conf") == FO_TEXT && fo_detect(h, sizeof h, "log") == FO_LOG);
        assert(fo_detect(h, sizeof h, "md") == FO_MD);
        if (shift && kinds[k].enc == FO_ENC_UTF8) { h[0] = '{'; assert(fo_detect(h, sizeof h, "json") == FO_JSON); }
      }
  }
  // Whole files are still judged strictly, and bytes that are wrong before the end always are.
  assert(fo_text_encoding((const uint8_t *)"a\xe4\xb8", 3, 0, 0) != FO_ENC_UTF8);
  assert(fo_text_encoding((const uint8_t *)"a\xe4\xb8", 3, 1, 0) == FO_ENC_UTF8);
  assert(fo_text_encoding((const uint8_t *)"a\xffzzzz", 6, 1, 0) == FO_ENC_BIN);
  assert(fo_text_encoding((const uint8_t *)"a\xd6", 2, 0, 0) == FO_ENC_BIN);
  size_t lead = 0;
  assert(fo_text_chunk((const uint8_t *)"\xb8\xad", 2, 1, FO_ENC_UTF8, 0, &lead) == FO_ENC_UTF8 && lead == 2);
  assert(fo_text_chunk((const uint8_t *)"\0", 1, 1, FO_ENC_UTF16LE, 0, &lead) == FO_ENC_UTF16LE && lead == 1);

  int64_t v; uint64_t u; double d;
  assert(fo_parse_int("-9223372036854775808", &v, &u) == 1 && v == INT64_MIN);
  assert(fo_parse_int("+42", &v, &u) == 1 && v == 42);
  assert(fo_parse_int("9223372036854775808", &v, &u) == 2 && u == 9223372036854775808ULL);
  assert(fo_parse_int("18446744073709551615", &v, &u) == 2 && u == UINT64_MAX);
  static const char *const no_int[] = {"", "-", "abc", "1 ", " 1", "1.0", "0x10", "18446744073709551616", "-9223372036854775809"};
  for (size_t i = 0; i < sizeof no_int / sizeof *no_int; ++i) assert(!fo_parse_int(no_int[i], &v, &u));
  assert(fo_parse_real("1.5e-05", &d) && d == 1.5e-05);
  assert(fo_parse_real("1e-05", &d) && d == 1e-05);
  assert(fo_parse_real("3", &d) && d == 3.0);
  assert(fo_parse_real("-.5", &d) && d == -.5);
  static const char *const no_real[] = {"", ".", "abc", "1.5x", " 1", "1e", "nan", "inf", "0x1p3", "1e999", "1.2.3"};
  for (size_t i = 0; i < sizeof no_real / sizeof *no_real; ++i) assert(!fo_parse_real(no_real[i], &d));

  assert(fo_field_same("a b", "a b") && fo_field_same("", ""));
  assert(fo_field_same("a b", "a\nb") && fo_field_same("ab", "a\r\nb") && fo_field_same("a\nb", "a\nb"));
  assert(fo_field_same("a  b", "a\n b") && fo_field_same("a b", "a\n b") && fo_field_same("a b", "a\r\nb") && fo_field_same("a  b", "a\r\nb"));
  assert(!fo_field_same("a", "a b") && !fo_field_same("a c", "a\nb") && !fo_field_same("ab ", "ab"));
  printf("test_text_parts OK\n");
}

static void test_plist(void) {
  // Cyclic bplist00: object 0 is 1-element array pointing to itself!
  uint8_t cyc[43] = {0};
  memcpy(cyc, "bplist00", 8);
  cyc[8] = 0xa1; cyc[9] = 0x00; // array(1) -> obj 0 (cycle!)
  cyc[10] = 8;                  // offset table: obj 0 at offset 8
  cyc[11 + 6] = 1;              // off_size = 1
  cyc[11 + 7] = 1;              // ref_size = 1
  cyc[11 + 15] = 1;             // num_objects = 1
  cyc[11 + 23] = 0;             // top = 0
  cyc[11 + 31] = 10;            // offset_table_offset = 10
  assert(fo_plist_bounded(cyc, sizeof cyc) == FO_PL_INVALID);

  // Valid bplist00: object 0 is true (0x09)
  cyc[8] = 0x09;
  assert(fo_plist_bounded(cyc, sizeof cyc) == FO_PL_BPLIST);

  const char *xml = "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>a</key><string>b</string></dict></plist>";
  assert(fo_plist_bounded((const uint8_t *)xml, strlen(xml)) == FO_PL_XML);
  const char *xxe = "<!DOCTYPE plist [ <!ENTITY x \"y\"> ]><plist/>";
  assert(fo_plist_bounded((const uint8_t *)xxe, strlen(xxe)) == FO_PL_INVALID);

  const char *os = "/* comment */\n\"k\" = \"v\";\n";
  assert(fo_plist_bounded((const uint8_t *)os, strlen(os)) == FO_PL_OPENSTEP);

  // Simulated .mobileprovision CMS wrapper
  uint8_t prov[256];
  memset(prov, 0xaa, sizeof prov);
  prov[0] = 0x30; prov[1] = 0x80;
  memcpy(prov + 16, xml, strlen(xml));
  size_t off = 0, plen = 0;
  assert(fo_provision_extract(prov, sizeof prov, &off, &plen));
  assert(off == 16 && plen == strlen(xml));
  assert(fo_plist_bounded(prov, sizeof prov) == FO_PL_PROVISION);
  printf("test_plist OK\n");
}

static void test_hex(void) {
  uint64_t offset;
  assert(fo_parse_offset("0xFf", 4, &offset) && offset == 255);
  assert(fo_parse_offset("18446744073709551615", 20, &offset) && offset == UINT64_MAX);
  assert(!fo_parse_offset("18446744073709551616", 20, &offset));
  assert(!fo_parse_offset("0x10000000000000000", 19, &offset));
  assert(!fo_parse_offset("0x", 2, &offset));
  assert(!fo_parse_offset("1z", 2, &offset));
  uint8_t b[8];
  assert(fo_unhex("de ad BE ef", 11, b, 8) == 4);
  assert(b[0] == 0xde && b[1] == 0xad && b[2] == 0xbe && b[3] == 0xef);
  assert(fo_unhex("abc", 3, b, 8) == -1);
  assert(fo_unhex("zz", 2, b, 8) == -1);
  assert(fo_find_bytes((const uint8_t *)"hello world", 11, (const uint8_t *)"world", 5) == 6);
  assert(fo_find_text_ci((const uint8_t *)"Hello WORLD!", 12, "world", 5) == 6);
  fo_buf out; fo_buf_init(&out, 4096);
  assert(fo_hex_format((const uint8_t *)"ABC\x00\xff", 5, 0x100, 8, &out));
  assert(strstr(out.data, "00000100: 41 42 43 00 ff") && strstr(out.data, "|ABC..|"));
  fo_buf_free(&out);
  printf("test_hex OK\n");
}

static fo_sql_rc change(const char *path, const char *column, int64_t rowid, fo_sql_type type, const char *value) {
  fo_sql_edit e = {.rowid = rowid, .type = type};
  snprintf(e.table, sizeof e.table, "items");
  snprintf(e.column, sizeof e.column, "%s", column);
  snprintf(e.value, sizeof e.value, "%s", value);
  return fo_sql_change_cell(path, &e, 0, 0);
}
static int not_same(void *x) { ++*(int *)x; return 0; }
static int count_row(void *x, int n, char **v, char **names) {
  (void)n; (void)names;
  snprintf(x, 64, "%s", v[0] ? v[0] : "NULL");
  return 0;
}

// Another connection stands for the app that owns the database.
static void test_sqlite_edit(void) {
  void *h = dlopen("libsqlite3.so.0", RTLD_LAZY);
  int (*s_open)(const char *, void **) = dlsym(h, "sqlite3_open");
  int (*s_exec)(void *, const char *, int (*)(void *, int, char **, char **), void *, char **) = dlsym(h, "sqlite3_exec");
  int (*s_close)(void *) = dlsym(h, "sqlite3_close");
  char dir[] = "/tmp/fo_sqe_XXXXXX", path[64], side[80], got[64];
  assert(mkdtemp(dir));
  snprintf(path, sizeof path, "%s/a.db", dir);

  fo_sql_type t;
  assert(fo_sql_type_for(FO_SQL_INT, "6", &t) && t == FO_SQL_INT);
  assert(fo_sql_type_for(FO_SQL_INT, "6.5", &t) && t == FO_SQL_FLOAT);
  assert(!fo_sql_type_for(FO_SQL_INT, "", &t) && !fo_sql_type_for(FO_SQL_INT, "abc", &t));
  assert(!fo_sql_type_for(FO_SQL_INT, "99999999999999999999", &t));
  assert(fo_sql_type_for(FO_SQL_FLOAT, "3", &t) && t == FO_SQL_FLOAT);
  assert(!fo_sql_type_for(FO_SQL_FLOAT, "3x", &t) && !fo_sql_type_for(FO_SQL_BLOB, "3", &t));
  assert(fo_sql_type_for(FO_SQL_TEXT, "12", &t) && t == FO_SQL_TEXT);
  assert(fo_sql_type_for(FO_SQL_NULL, "12", &t) && t == FO_SQL_TEXT);

  for (int wal = 0; wal < 2; ++wal) {
    void *app = 0;
    assert(!s_open(path, &app));
    assert(!s_exec(app, wal ? "PRAGMA journal_mode=WAL" : "PRAGMA journal_mode=DELETE", 0, 0, 0));
    assert(!s_exec(app, "CREATE TABLE items(v, i INTEGER, name TEXT NOT NULL); INSERT INTO items VALUES(5, 1, 'x');", 0, 0, 0));
    if (wal) assert(!s_close(app)); // while it is open, the -wal file refuses the edit earlier

    assert(change(path, "v", 1, FO_SQL_INT, "6") == FO_SQL_DONE);
    void *q = app;
    if (wal) assert(!s_open(path, &q));
    assert(!s_exec(q, "SELECT typeof(v) FROM items WHERE v=6", count_row, got, 0) && !strcmp(got, "integer"));
    // The app's connection still reaches the file.
    assert(!s_exec(q, "INSERT INTO items VALUES(7, 2, 'later')", 0, 0, 0));
    if (wal) assert(!s_close(q));
    // The viewer has it open too.
    fo_sql_db *view = 0;
    assert(fo_sql_open(path, &view, got, sizeof got));
    assert(change(path, "v", 1, FO_SQL_FLOAT, "1.5e-05") == FO_SQL_DONE);
    fo_sql_close(view);
    assert(change(path, "i", 2, FO_SQL_NULL, "") == FO_SQL_DONE);
    assert(change(path, "name", 1, FO_SQL_NULL, "") == FO_SQL_FAILED); // NOT NULL
    assert(change(path, "i", 1, FO_SQL_INT, "1x") == FO_SQL_FAILED);

    fo_sql_edit e = {.rowid = 1, .type = FO_SQL_INT, .table = "items", .column = "i", .value = "9"};
    int asked = 0;
    assert(fo_sql_change_cell(path, &e, not_same, &asked) == FO_SQL_CHANGED && asked == 1);

    static const char *const suffix[] = {"-wal", "-shm", "-journal"};
    for (int k = 0; k < 3; ++k) { snprintf(side, sizeof side, "%s%s", path, suffix[k]); assert(access(side, F_OK)); }
    uint8_t hdr[20];
    FILE *f = fopen(path, "rb");
    assert(f && fread(hdr, 1, 20, f) == 20 && !fclose(f));
    assert(hdr[18] == (wal ? 2 : 1) && hdr[19] == (wal ? 2 : 1));

    if (wal) assert(!s_open(path, &app));
    assert(!s_exec(app, "SELECT typeof(v)||typeof(i)||(SELECT typeof(i)||count(*) FROM items WHERE v=7) FROM items WHERE _rowid_=1", count_row, got, 0));
    assert(!strcmp(got, "realintegernull1"));

    // In use: refused, and nothing changes.
    fo_sql_db *lock = 0;
    assert(!s_exec(app, "BEGIN; UPDATE items SET i=3 WHERE _rowid_=1;", 0, 0, 0));
    assert(change(path, "i", 1, FO_SQL_INT, "9") == FO_SQL_BUSY);
    assert(!fo_sql_lock(path, &lock) && !lock);
    assert(!s_exec(app, "COMMIT; SELECT i FROM items WHERE _rowid_=1", count_row, got, 0) && !strcmp(got, "3"));

    // While the file is written directly, the app can't get in; afterwards it can.
    if (wal) { assert(!s_close(app)); }
    assert(fo_sql_lock(path, &lock) && lock);
    if (wal) assert(!s_open(path, &app));
    assert((s_exec(app, "UPDATE items SET i=4", 0, 0, 0) & 255) == 5);
    // Bytes written meanwhile (here the user version) stay, and SQLite adds nothing of its own. With the change counter
    // moved on, as fo_db_inplace does, the app's connection sees them.
    struct stat st1, st2;
    int fd = open(path, O_RDWR);
    assert(fd >= 0 && pread(fd, hdr, 4, 24) == 4 && ++hdr[3] && pwrite(fd, hdr, 4, 24) == 4 &&
           pwrite(fd, "\0\0\0\x2a", 4, 60) == 4 && !fstat(fd, &st1) && !close(fd));
    fo_sql_unlock(lock);
    assert(!stat(path, &st2) && st1.st_size == st2.st_size && !memcmp(&st1.st_mtim, &st2.st_mtim, sizeof st1.st_mtim));
    if (wal) assert(!s_close(app) && !s_open(path, &app));
    assert(!s_exec(app, "PRAGMA user_version", count_row, got, 0) && !strcmp(got, "42"));
    assert(!s_exec(app, "UPDATE items SET i=4", 0, 0, 0));
    assert(!s_close(app));
    unlink(path);
  }

  // Has the header but is no database: nobody can have it open, so there is nothing to lock.
  FILE *f = fopen(path, "wb");
  assert(f && fwrite("SQLite format 3\0garbage", 1, 24, f) == 24 && !fclose(f));
  fo_sql_db *lock = 0;
  assert(fo_sql_lock(path, &lock) && !lock);
  fo_sql_unlock(lock);
  unlink(path); rmdir(dir);
  printf("test_sqlite_edit OK\n");
}

static void test_sqlite(void) {
  char uri[256];
  assert(fo_sqlite_uri("/tmp/a b?c#d.db", uri, sizeof uri));
  assert(!strcmp(uri, "file:/tmp/a%20b%3Fc%23d.db?mode=ro&immutable=1"));

  char qi[64];
  assert(fo_sqlite_quote_ident("my\"tbl", qi, sizeof qi));
  assert(!strcmp(qi, "\"my\"\"tbl\""));

  assert(fo_sqlite_query_is_readonly("SELECT * FROM t;"));
  assert(fo_sqlite_query_is_readonly("  -- cmt\nWITH x AS (SELECT 1) SELECT * FROM x"));
  assert(fo_sqlite_query_is_readonly("PRAGMA table_info(t)"));
  assert(!fo_sqlite_query_is_readonly("DELETE FROM t"));
  assert(!fo_sqlite_query_is_readonly("SELECT 1; DROP TABLE t"));
  assert(!fo_sqlite_query_is_readonly("PRAGMA journal_mode = WAL"));
  assert(!fo_sqlite_query_is_readonly("PRAGMA wal_checkpoint(TRUNCATE)"));

  // Create a real temp SQLite DB in WAL mode, remove -wal/-shm, open read-only via fo_sql_open, verify ZERO -wal/-shm created!
  char dir[] = "/tmp/fo_sql_XXXXXX";
  assert(mkdtemp(dir));
  char dbp[256], walp[270], shmp[270];
  snprintf(dbp, sizeof dbp, "%s/test.sqlite", dir);
  snprintf(walp, sizeof walp, "%s-wal", dbp);
  snprintf(shmp, sizeof shmp, "%s-shm", dbp);

  void *h = dlopen("libsqlite3.so.0", RTLD_LAZY);
  assert(h);
  int (*s_open)(const char *, void **) = dlsym(h, "sqlite3_open");
  int (*s_exec)(void *, const char *, void *, void *, char **) = dlsym(h, "sqlite3_exec");
  int (*s_close)(void *) = dlsym(h, "sqlite3_close");
  void *raw = 0;
  assert(s_open(dbp, &raw) == 0);
  assert(s_exec(raw, "CREATE TABLE items(id INT, name TEXT, raw BLOB); INSERT INTO items VALUES (1,'alpha',X'62706C697374303009'); INSERT INTO items VALUES (2,'beta',NULL);", 0, 0, 0) == 0);
  s_close(raw);
  chmod(dbp, 0444); // Even read-only file must open with immutable=1!

  fo_sql_db *db = 0; char err[128] = {0};
  assert(fo_sql_open(dbp, &db, err, sizeof err));
  fo_sql_table *tbls = 0; size_t nt = 0;
  assert(fo_sql_list_tables(db, &tbls, &nt) && nt == 1 && !strcmp(tbls[0].name, "items"));
  fo_sql_free_tables(tbls, nt);

  fo_sql_rows rows;
  assert(fo_sql_read_page(db, "items", 0, 50, &rows, err, sizeof err));
  assert(rows.nrows == 2 && rows.ncols == 3 && rows.editable && rows.ids[1] == 2);
  assert(!strcmp(rows.cells[1].text, "alpha"));
  assert(rows.cells[2].type == FO_SQL_BLOB && rows.cells[2].is_plist == 1);
  assert(rows.cells[5].type == FO_SQL_NULL);
  fo_sql_free_rows(&rows);

  // Confirm mutating query is rejected
  assert(!fo_sql_exec_ro(db, "DROP TABLE items", 50, &rows, err, sizeof err));
  assert(fo_sql_exec_ro(db, "SELECT count(*) FROM items", 50, &rows, err, sizeof err));
  assert(rows.nrows == 1 && !strcmp(rows.cells[0].text, "2"));
  fo_sql_free_rows(&rows);
  fo_sql_close(db);

  // Verify ZERO -wal or -shm files were created!
  assert(access(walp, F_OK) != 0);
  assert(access(shmp, F_OK) != 0);
  chmod(dbp, 0644);
  assert(change(dbp, "name", 2, FO_SQL_TEXT, "text ' ? @") == FO_SQL_DONE);
  assert(change(dbp, "name", 3, FO_SQL_TEXT, "missing") == FO_SQL_FAILED);
  assert(fo_sql_open(dbp, &db, err, sizeof err));
  assert(fo_sql_read_page(db, "items", 0, 50, &rows, err, sizeof err));
  assert(!strcmp(rows.cells[1].text, "alpha") && !strcmp(rows.cells[4].text, "text ' ? @"));
  fo_sql_free_rows(&rows); fo_sql_close(db);
  unlink(dbp); rmdir(dir);
  printf("test_sqlite OK\n");
}

// Generated with Python gzip, bz2 and lzma from the same five bytes.
static void test_compression(void) {
  static const uint8_t gzip[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xff, 0xcb, 0x48,
    0xcd, 0xc9, 0xc9, 0x07, 0x00, 0x86, 0xa6, 0x10, 0x36, 0x05, 0x00, 0x00,
    0x00,
  };
  static const uint8_t bzip2[] = {
    0x42, 0x5a, 0x68, 0x39, 0x31, 0x41, 0x59, 0x26, 0x53, 0x59, 0x19, 0x31,
    0x65, 0x3d, 0x00, 0x00, 0x00, 0x81, 0x00, 0x02, 0x44, 0xa0, 0x00, 0x21,
    0x9a, 0x68, 0x33, 0x4d, 0x07, 0x33, 0x8b, 0xb9, 0x22, 0x9c, 0x28, 0x48,
    0x0c, 0x98, 0xb2, 0x9e, 0x80,
  };
  static const uint8_t xz[] = {
    0xfd, 0x37, 0x7a, 0x58, 0x5a, 0x00, 0x00, 0x04, 0xe6, 0xd6, 0xb4, 0x46,
    0x02, 0x00, 0x21, 0x01, 0x16, 0x00, 0x00, 0x00, 0x74, 0x2f, 0xe5, 0xa3,
    0x01, 0x00, 0x04, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x00, 0x00, 0x00, 0x00,
    0xb1, 0x37, 0xb9, 0xdb, 0xe5, 0xda, 0x1e, 0x9b, 0x00, 0x01, 0x1d, 0x05,
    0xb8, 0x2d, 0x80, 0xaf, 0x1f, 0xb6, 0xf3, 0x7d, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x04, 0x59, 0x5a,
  };
  const struct { fo_arc_fmt fmt; const uint8_t *data; size_t len; } samples[] = {
    {FO_ARC_GZIP, gzip, sizeof gzip}, {FO_ARC_BZIP2, bzip2, sizeof bzip2}, {FO_ARC_XZ, xz, sizeof xz}
  };
  for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
    uint8_t *out = NULL;
    size_t n = 0;
    assert(fo_arc_decompress(samples[i].fmt, samples[i].data, samples[i].len, 5, &out, &n) == FO_ARC_OK);
    assert(n == 5 && !memcmp(out, "hello", 5));
    free(out);
    assert(fo_arc_decompress(samples[i].fmt, samples[i].data, samples[i].len, 4, &out, &n) == FO_ARC_TOO_LARGE);
    assert(!out && !n);
    fo_arc_status st = fo_arc_decompress(samples[i].fmt, samples[i].data, samples[i].len - 1, 32, &out, &n);
    assert(st == FO_ARC_ERR);
    assert(!out && !n);
  }
  printf("test_compression OK\n");
}

static int replace_entry(const char *path, void *ctx) {
  (void)ctx;
  assert(!strcmp(path, "sub/hi.txt"));
  return 1;
}

// Synthetic archives each contain only proof.txt.
static void test_optional_archives(void) {
  const char *files[] = {"tests/01.7z", "tests/02.rar", "tests/03.tar.zst"};
  for (size_t i = 0; i < 3; ++i) {
    FILE *f = fopen(files[i], "rb");
    uint8_t input[1024], *data = NULL;
    assert(f);
    size_t n = fread(input, 1, sizeof input, f), len = 0;
    assert(n && n < sizeof input && !fclose(f));
    fo_arc_list list;
    assert(fo_arc_parse(input, n, "", &list) == FO_ARC_OK);
    assert(list.count == 1 && !strcmp(list.items[0].path, "proof.txt"));
    assert(fo_arc_extract_entry(input, n, &list, 0, 12, &data, &len) == FO_ARC_OK);
    assert(len == 12 && !memcmp(data, "P9 verified\n", 12));
    free(data);
    fo_arc_free(&list);
  }
  printf("test_optional_archives OK\n");
}

static uint32_t crc32_of(const uint8_t *p, size_t n) {
  uint32_t v = 0xffffffffu;
  while (n--) {
    v ^= *p++;
    for (int i = 0; i < 8; ++i) v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
  }
  return ~v;
}
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }

struct member { uint8_t *data; size_t csize, size; uint32_t crc; int method; };
static uint8_t *make_zip(const struct member *m, int count, size_t *len) {
  size_t total = 22, p = 0;
  for (int i = 0; i < count; ++i) total += 30 + 46 + 4 + m[i].csize;
  uint8_t *z = calloc(1, total), *cd = calloc(count, 48);
  assert(z && cd);
  for (int i = 0; i < count; ++i) {
    uint8_t *l = z + p, *c = cd + 48 * i;
    memcpy(l, "PK\x03\x04", 4); memcpy(c, "PK\x01\x02", 4);
    l[8] = c[10] = (uint8_t)m[i].method;
    put32(l + 14, m[i].crc); put32(c + 16, m[i].crc);
    put32(l + 18, (uint32_t)m[i].csize); put32(c + 20, (uint32_t)m[i].csize);
    put32(l + 22, (uint32_t)m[i].size); put32(c + 24, (uint32_t)m[i].size);
    l[26] = c[28] = 2; put32(c + 42, (uint32_t)p);
    l[30] = c[46] = 'f'; l[31] = c[47] = (uint8_t)('a' + i);
    memcpy(l + 32, m[i].data, m[i].csize);
    p += 32 + m[i].csize;
  }
  memcpy(z + p, cd, 48 * (size_t)count);
  uint8_t *e = z + p + 48 * (size_t)count;
  memcpy(e, "PK\x05\x06", 4);
  e[8] = e[10] = (uint8_t)count; put32(e + 12, 48 * (uint32_t)count); put32(e + 16, (uint32_t)p);
  free(cd);
  *len = p + 48 * (size_t)count + 22;
  return z;
}

// Members whose size or checksum is not what the archive says, and archives larger than the limit.
static void test_archive_limits(void) {
  // Raw deflate of one member: fixed blocks holding a zero byte and matches of length 258 at distance 1.
  size_t size = 30u << 20, cap = size / 100, bits = 0;
  uint8_t *def = calloc(1, cap), *zero = calloc(1, size);
  assert(def && zero);
#define BITS(v, n) for (int b_ = 0; b_ < (n); ++b_) { def[bits >> 3] |= (uint8_t)((((unsigned)(v) >> b_) & 1) << (bits & 7)); bits++; }
#define CODE(v, n) for (int b_ = (n) - 1; b_ >= 0; --b_) { def[bits >> 3] |= (uint8_t)((((unsigned)(v) >> b_) & 1) << (bits & 7)); bits++; }
  size_t made = 1;
  BITS(3, 3); CODE(0x30, 8);
  while (size - made >= 258) { CODE(0xc5, 8); CODE(0, 5); made += 258; }
  while (made < size) { CODE(0x30, 8); made++; }
  CODE(0, 7);
  size_t csize = (bits + 7) / 8;
  uint32_t crc = crc32_of(zero, size);

  char dir[] = "/tmp/fo_arl_XXXXXX", fp[64];
  assert(mkdtemp(dir));
  struct { size_t declared; uint32_t crc; fo_arc_status want; int files; } cases[] = {
    {1, crc, FO_ARC_ERR, 0}, {size - 1, crc, FO_ARC_ERR, 0}, {size + 1, crc, FO_ARC_ERR, 0},
    {0, crc, FO_ARC_ERR, 0}, {size, crc ^ 1, FO_ARC_ERR, 0}, {size, crc, FO_ARC_TOO_LARGE, 8},
  };
  for (size_t k = 0; k < sizeof cases / sizeof *cases; ++k) {
    struct member m[12];
    for (int i = 0; i < 12; ++i) m[i] = (struct member){def, csize, cases[k].declared, cases[k].crc, 8};
    size_t zlen = 0, ok = 0, skip = 0;
    uint8_t *z = make_zip(m, 12, &zlen);
    fo_arc_list list;
    assert(fo_arc_parse(z, zlen, "zip", &list) == FO_ARC_OK && list.count == 12);
    assert(fo_arc_extract_to_dir(z, zlen, &list, dir, 0, 0, 0, &ok, &skip) == cases[k].want);
    assert(ok == (size_t)cases[k].files);
    int found = 0;
    for (int i = 0; i < 12; ++i) { snprintf(fp, sizeof fp, "%s/f%c", dir, 'a' + i); found += !unlink(fp); }
    assert(found == cases[k].files);
    fo_arc_free(&list); free(z);
  }

  // Stored and empty members.
  uint8_t hi[] = "hi", none[] = {3, 0};
  struct member m[] = {{hi, 2, 2, crc32_of(hi, 2), 0}, {hi, 2, 2, 1, 0}, {none, 2, 0, 0, 8}, {hi, 0, 0, 0, 0}};
  size_t zlen = 0, n = 0;
  uint8_t *z = make_zip(m, 4, &zlen), *out = 0;
  fo_arc_list list;
  assert(fo_arc_parse(z, zlen, "zip", &list) == FO_ARC_OK && list.count == 4);
  assert(fo_arc_extract_entry(z, zlen, &list, 0, 100, &out, &n) == FO_ARC_OK && n == 2); free(out);
  assert(fo_arc_extract_entry(z, zlen, &list, 1, 100, &out, &n) == FO_ARC_ERR);
  assert(fo_arc_extract_entry(z, zlen, &list, 2, 100, &out, &n) == FO_ARC_OK && n == 0); free(out);
  assert(fo_arc_extract_entry(z, zlen, &list, 3, 100, &out, &n) == FO_ARC_OK && n == 0); free(out);
  fo_arc_free(&list); free(z);
  free(def); free(zero); rmdir(dir);
  printf("test_archive_limits OK\n");
}

static void test_archive(void) {
  char clean[1024];
  assert(fo_arc_safe_path("./a/b/c.txt", clean, sizeof clean) && !strcmp(clean, "a/b/c.txt"));
  assert(fo_arc_safe_path("dir//sub/", clean, sizeof clean) && !strcmp(clean, "dir/sub"));
  assert(!fo_arc_safe_path("/etc/passwd", clean, sizeof clean));
  assert(!fo_arc_safe_path("../escape", clean, sizeof clean));
  assert(!fo_arc_safe_path("a/../../escape", clean, sizeof clean));
  assert(!fo_arc_safe_path("a\\b", clean, sizeof clean));
  assert(!fo_arc_safe_path(".", clean, sizeof clean));
  assert(!fo_arc_safe_path("", clean, sizeof clean));
  assert(fo_arc_safe_mode(04755, 0) == 0755); // setuid stripped!

  // Build minimal valid store-mode ZIP containing "sub/hi.txt" and an evil "../evil.txt"
  uint8_t zip[512]; memset(zip, 0, sizeof zip);
  const char *n1 = "sub/hi.txt", *d1 = "hello zip!", *n2 = "../evil.txt", *d2 = "bad";
  size_t nl1 = strlen(n1), dl1 = strlen(d1), nl2 = strlen(n2), dl2 = strlen(d2);
  size_t p = 0;
  // LFH 1
  size_t lh1 = p;
  memcpy(zip + p, "PK\x03\x04", 4);
  zip[p + 18] = (uint8_t)dl1; zip[p + 22] = (uint8_t)dl1; zip[p + 26] = (uint8_t)nl1;
  memcpy(zip + p + 30, n1, nl1); memcpy(zip + p + 30 + nl1, d1, dl1);
  p += 30 + nl1 + dl1;
  // LFH 2 (traversal attempt)
  size_t lh2 = p;
  memcpy(zip + p, "PK\x03\x04", 4);
  zip[p + 18] = (uint8_t)dl2; zip[p + 22] = (uint8_t)dl2; zip[p + 26] = (uint8_t)nl2;
  memcpy(zip + p + 30, n2, nl2); memcpy(zip + p + 30 + nl2, d2, dl2);
  p += 30 + nl2 + dl2;
  // CD
  size_t cd = p;
  memcpy(zip + p, "PK\x01\x02", 4);
  put32(zip + p + 16, crc32_of((const uint8_t *)d1, dl1));
  zip[p + 20] = (uint8_t)dl1; zip[p + 24] = (uint8_t)dl1; zip[p + 28] = (uint8_t)nl1;
  zip[p + 42] = (uint8_t)lh1; memcpy(zip + p + 46, n1, nl1);
  p += 46 + nl1;
  memcpy(zip + p, "PK\x01\x02", 4);
  put32(zip + p + 16, crc32_of((const uint8_t *)d2, dl2));
  zip[p + 20] = (uint8_t)dl2; zip[p + 24] = (uint8_t)dl2; zip[p + 28] = (uint8_t)nl2;
  zip[p + 42] = (uint8_t)lh2; memcpy(zip + p + 46, n2, nl2);
  p += 46 + nl2;
  size_t cd_sz = p - cd;
  // EOCD
  memcpy(zip + p, "PK\x05\x06", 4);
  zip[p + 8] = 2; zip[p + 10] = 2;
  zip[p + 12] = (uint8_t)cd_sz; zip[p + 16] = (uint8_t)cd;
  p += 22;

  fo_arc_list list;
  assert(fo_arc_parse(zip, p, "zip", &list) == FO_ARC_OK);
  // Evil "../evil.txt" must have been filtered out!
  assert(list.count == 1 && !strcmp(list.items[0].path, "sub/hi.txt"));
  uint8_t *ex = 0; size_t exlen = 0;
  assert(fo_arc_extract_entry(zip, p, &list, 0, 1024, &ex, &exlen) == FO_ARC_OK);
  assert(exlen == dl1 && !memcmp(ex, d1, dl1));
  free(ex);

  size_t edited_len = 0;
  uint8_t *edited = fo_arc_replace(zip, p, &list, 0, (const uint8_t *)"new", 3, &edited_len);
  fo_arc_list reread;
  assert(edited && fo_arc_parse(edited, edited_len, "zip", &reread) == FO_ARC_OK);
  assert(fo_arc_extract_entry(edited, edited_len, &reread, 0, 100, &ex, &exlen) == FO_ARC_OK);
  assert(exlen == 3 && !memcmp(ex, "new", 3));
  fo_arc_free(&reread); free(edited); free(ex);

  // Extract to temp dir and verify
  char dir[] = "/tmp/fo_arc_XXXXXX";
  assert(mkdtemp(dir));
  size_t nf = 0, sk = 0;
  assert(fo_arc_extract_to_dir(zip, p, &list, dir, 0, 0, 0, &nf, &sk) == FO_ARC_OK);
  assert(nf == 1 && sk == 0);
  // Second extract without overwrite skips existing file
  assert(fo_arc_extract_to_dir(zip, p, &list, dir, 0, 0, 0, &nf, &sk) == FO_ARC_OK);
  assert(nf == 0 && sk == 1);

  char fp[256], sd[256];
  snprintf(fp, sizeof fp, "%s/sub/hi.txt", dir);
  snprintf(sd, sizeof sd, "%s/sub", dir);
  int fd = open(fp, O_WRONLY | O_TRUNC);
  assert(fd >= 0 && write(fd, "old", 3) == 3 && !close(fd));
  uint64_t original_offset = list.items[0].offset;
  list.items[0].offset = p;
  assert(fo_arc_extract_to_dir(zip, p, &list, dir, replace_entry, 0, 0, &nf, &sk) != FO_ARC_OK);
  char check[128];
  fd = open(fp, O_RDONLY);
  assert(fd >= 0 && read(fd, check, sizeof check) == 3 && !memcmp(check, "old", 3) && !close(fd));
  list.items[0].offset = original_offset;
  assert(fo_arc_extract_to_dir(zip, p, &list, dir, replace_entry, 0, 0, &nf, &sk) == FO_ARC_OK);
  assert(nf == 1 && sk == 0);
  fd = open(fp, O_RDONLY);
  assert(fd >= 0 && read(fd, check, sizeof check) == (long)dl1 && !memcmp(check, d1, dl1) && !close(fd));
  assert(!unlink(fp) && !rmdir(sd) && !rmdir(dir));
  fo_arc_free(&list);
  printf("test_archive OK\n");
}

static void test_macho(void) {
  // Parse real built iDroidFiles.dylib!
  FILE *f = fopen("build/iDroidFiles.dylib", "rb");
  assert(f);
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  assert(sz > 1000 && sz < 4 * 1024 * 1024);
  uint8_t *buf = malloc((size_t)sz);
  assert(fread(buf, 1, (size_t)sz, f) == (size_t)sz);
  fclose(f);

  fo_buf sum, ent, strs;
  fo_buf_init(&sum, 256 * 1024);
  fo_buf_init(&ent, 64 * 1024);
  fo_buf_init(&strs, 256 * 1024);
  assert(fo_macho_summary(buf, (size_t)sz, &sum, &ent));
  assert(strstr(sum.data, "arm64e"));
  assert(strstr(sum.data, "MH_DYLIB"));
  assert(strstr(sum.data, "/usr/lib/libSystem.B.dylib"));
  assert(strstr(sum.data, "CodeDirectory"));
  assert(fo_macho_strings(buf, (size_t)sz, 6, 500, &strs));
  assert(strstr(strs.data, "com.apple.FileProvider.LocalStorage"));
  fo_buf_free(&sum); fo_buf_free(&ent); fo_buf_free(&strs);
  free(buf);
  printf("test_macho OK\n");
}

int main(void) {
  test_detect();
  test_markdown();
  test_text();
  test_text_parts();
  test_plist();
  test_hex();
  test_sqlite();
  test_sqlite_edit();
  test_compression();
  test_archive();
  test_archive_limits();
  test_optional_archives();
  test_macho();
  printf("ALL 8 OPEN CORES UNIT TESTS PASSED\n");
  return 0;
}
