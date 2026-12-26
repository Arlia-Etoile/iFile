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
  assert(fo_text_encoding((const uint8_t *)"\xef\xbb\xbf""hi", 5, &bom) == FO_ENC_UTF8 && bom == 3);
  assert(fo_text_encoding((const uint8_t *)"\xff\xfe""a\0", 4, &bom) == FO_ENC_UTF16LE && bom == 2);
  assert(fo_text_encoding((const uint8_t *)"\xfe\xff\0a", 4, &bom) == FO_ENC_UTF16BE && bom == 2);
  assert(fo_text_encoding((const uint8_t *)"\xe4\xb8\xad\xe6\x96\x87", 6, &bom) == FO_ENC_UTF8 && bom == 0);
  assert(fo_text_encoding((const uint8_t *)"\xd6\xd0\xce\xc4", 4, &bom) == FO_ENC_GB18030 && bom == 0);
  const uint8_t nul_bin[] = {'a', 0, 'b', 1, 2, 3, 4};
  assert(fo_text_encoding(nul_bin, sizeof nul_bin, &bom) == FO_ENC_BIN);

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
  assert(fo_sql_change_copy(dbp, "items", "name", 2, "text ' ? @"));
  assert(!fo_sql_change_copy(dbp, "items", "name", 3, "missing"));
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
  zip[p + 20] = (uint8_t)dl1; zip[p + 24] = (uint8_t)dl1; zip[p + 28] = (uint8_t)nl1;
  zip[p + 42] = (uint8_t)lh1; memcpy(zip + p + 46, n1, nl1);
  p += 46 + nl1;
  memcpy(zip + p, "PK\x01\x02", 4);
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
  test_plist();
  test_hex();
  test_sqlite();
  test_compression();
  test_archive();
  test_optional_archives();
  test_macho();
  printf("ALL 8 OPEN CORES UNIT TESTS PASSED\n");
  return 0;
}
