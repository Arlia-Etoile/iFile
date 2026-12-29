// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// iDroidFileOpen: built-in viewers & editors for formats iOS Preview / QuickLook cannot open.
// Injects into com.apple.DocumentsApp; coexists with iDroidFilePerm regardless of load order.
#import <Foundation/Foundation.h>
#include "c.h"
#pragma clang diagnostic error "-Wimplicit-function-declaration"
#pragma clang diagnostic error "-Wobjc-method-access"

void objc_setAssociatedObject(id, const void *, id, unsigned long);
id objc_getAssociatedObject(id, const void *);
Class objc_allocateClassPair(Class, const char *, size_t);
void objc_registerClassPair(Class);
Method class_getInstanceMethod(Class, SEL);
Class object_getClass(id);
Ivar class_getInstanceVariable(Class, const char *);

#include "open/core_base.h"
#include "open/core_detect.c"
#include "open/core_text.c"
#include "open/core_md.c"
#include "open/core_plist.c"
#include "open/core_hex.c"
#include "open/core_sqlite.c"
#include "open/core_archive.c"
#include "open/core_macho.c"

@interface NSObject (FileOpen)
-(id)new; -(id)copy; -(id)autorelease;
-(id)stringWithUTF8String:(const char *)s; -(id)initWithBytes:(const void *)p length:(unsigned long)n encoding:(unsigned long)e;
-(id)dataUsingEncoding:(unsigned long)e; -(unsigned long)length; -(BOOL)hasPrefix:(id)s; -(id)lastPathComponent;
-(id)stringByAppendingString:(id)s; -(BOOL)containsString:(id)s; -(id)preferredLanguages;
-(id)numberWithInteger:(long)n; -(id)numberWithLongLong:(long long)n; -(id)numberWithUnsignedLongLong:(unsigned long long)n; -(id)numberWithBool:(BOOL)b; -(id)numberWithDouble:(double)d;
-(long)integerValue; -(long long)longLongValue; -(BOOL)boolValue; -(id)stringValue;
-(id)array; -(id)arrayWithArray:(id)a; -(id)arrayWithObject:(id)a; -(id)firstObject;
-(void)addObject:(id)o; -(void)removeObjectAtIndex:(unsigned long)i; -(void)replaceObjectAtIndex:(unsigned long)i withObject:(id)o;
-(id)dictionary; -(id)allKeys; -(id)objectForKey:(id)k; -(void)setObject:(id)o forKey:(id)k; -(void)removeObjectForKey:(id)k;
-(id)sortedArrayUsingSelector:(SEL)s;
-(id)dataWithBytes:(const void *)p length:(unsigned long)n; -(id)initWithBytesNoCopy:(void *)p length:(unsigned long)n freeWhenDone:(BOOL)f;
-(const void *)bytes;
-(id)propertyListWithData:(id)d options:(unsigned long)o format:(unsigned long *)f error:(id *)e;
-(id)dataWithPropertyList:(id)p format:(unsigned long)f options:(unsigned long)o error:(id *)e;
-(id)stringFromByteCount:(long long)n countStyle:(long)s;
-(id)fileURLWithPath:(id)p; -(id)fileURL; -(id)path;
-(BOOL)isKindOfClass:(Class)c; -(id)sharedApplication; -(id)windows; -(BOOL)isKeyWindow;
-(id)rootViewController; -(id)presentedViewController;
-(void)presentViewController:(id)v animated:(BOOL)a completion:(void *)b;
-(void)dismissViewControllerAnimated:(BOOL)a completion:(void *)b;
-(void)setModalPresentationStyle:(long)s;
-(void)setToolbarHidden:(BOOL)h animated:(BOOL)a;
-(void)setToolbarItems:(id)items animated:(BOOL)a;
-(id)popoverPresentationController; -(void)setSourceView:(id)v;
-(id)initWithRootViewController:(id)v; -(void)setViewControllers:(id)a animated:(BOOL)an;
-(void)pushViewController:(id)v animated:(BOOL)a; -(void)setModalInPresentation:(BOOL)b;
-(id)navigationItem; -(void)setTitle:(id)t; -(void)setSubtitle:(id)s; -(void)setPrompt:(id)t;
-(void)setStyle:(long)s; -(void)setTitleMenuProvider:(id)b;
-(void)setLeftBarButtonItem:(id)b; -(BOOL)becomeFirstResponder; -(BOOL)resignFirstResponder; -(void)setRightBarButtonItems:(id)items; -(id)rightBarButtonItem; -(void)setRightBarButtonItem:(id)b;
-(id)initWithPrimaryAction:(id)a; -(id)initWithTitle:(id)t menu:(id)m; -(id)initWithImage:(id)i menu:(id)m;
-(id)flexibleSpaceItem;
-(id)generalPasteboard; -(void)setString:(id)s;
-(id)dateWithTimeIntervalSince1970:(double)t;
-(id)localizedStringFromDate:(id)d dateStyle:(long)ds timeStyle:(long)ts;
-(id)view; -(void)setView:(id)v; -(void)addSubview:(id)v; -(void)removeFromSuperview; -(void)setAutoresizingMask:(unsigned long)m;
-(id)systemBackgroundColor; -(id)labelColor; -(id)secondaryLabelColor; -(void)setBackgroundColor:(id)c; -(void)setTextColor:(id)c;
-(id)monospacedSystemFontOfSize:(double)s weight:(double)w; -(id)preferredFontForTextStyle:(id)t; -(double)pointSize; -(id)systemFontOfSize:(double)s weight:(double)w;
-(void)setFont:(id)f; -(void)setAdjustsFontForContentSizeCategory:(BOOL)b;
-(id)text; -(void)setText:(id)t; -(void)setEditable:(BOOL)b; -(void)setAutocorrectionType:(long)t;
-(void)setSmartQuotesType:(long)t; -(void)setSmartDashesType:(long)t; -(id)textContainer; -(void)setWidthTracksTextView:(BOOL)b;
-(id)initWithActivityIndicatorStyle:(long)s; -(void)startAnimating;
-(id)initWithStyle:(long)s; -(id)initWithStyle:(long)s reuseIdentifier:(id)r;
-(id)tableView; -(void)reloadData; -(void)deselectRowAtIndexPath:(id)p animated:(BOOL)a;
-(id)textLabel; -(id)detailTextLabel; -(void)setNumberOfLines:(long)n; -(void)setAccessoryType:(long)t;
-(long)section; -(long)row;
-(id)alertControllerWithTitle:(id)t message:(id)m preferredStyle:(long)s;
-(id)actionWithTitle:(id)t style:(long)s handler:(id)b; -(void)addAction:(id)a;
-(void)addTextFieldWithConfigurationHandler:(void *)b; -(id)textFields;
-(id)actionWithTitle:(id)t image:(id)i identifier:(id)d handler:(id)b;
-(id)menuWithTitle:(id)t image:(id)i identifier:(id)d options:(unsigned long)o children:(id)c;
-(id)menuByReplacingChildren:(id)c; -(id)children; -(id)image; -(id)systemImageNamed:(id)n;
-(id)actionProvider; -(void)setActionProvider:(id)b;
-(BOOL)isEditing; -(id)cellForItemAtIndexPath:(id)p; -(void)deselectItemAtIndexPath:(id)p animated:(BOOL)a;
-(id)initWithActivityItems:(id)a applicationActivities:(id)b;
-(void)sizeToFit;
@end

#define C(n) ((id)objc_getClass(#n))
#define N(a, i) ((id)[(a) objectAtIndex:(i)])

#include "open/blk.h"
#include "open/file_safe.h"

typedef struct { double x, y; } fo_size;
typedef struct { fo_size origin, size; } fo_rect;
typedef struct { unsigned long location, length; } fo_range;

typedef struct { double top, left, bottom, right; } fo_inset;
@interface NSObject (FileOpenGeom)
-(id)initWithString:(id)s attributes:(id)a;
-(void)appendAttributedString:(id)s;
-(void)setAttributedText:(id)s;
-(id)italicSystemFontOfSize:(double)s;
-(id)secondarySystemBackgroundColor; -(id)systemBlueColor;
-(void)setTextContainerInset:(fo_inset)i;
-(id)substringWithRange:(fo_range)r;
-(id)stringByReplacingCharactersInRange:(fo_range)r withString:(id)s;
@end
@interface NSObject (FileOpenMore)
-(fo_rect)bounds; -(fo_rect)frame; -(void)setFrame:(fo_rect)r;
-(id)initWithFrame:(fo_rect)r; -(void)setContentSize:(fo_size)s; -(void)setSize:(fo_size)s;
-(fo_range)selectedRange; -(void)setSelectedRange:(fo_range)r; -(void)scrollRangeToVisible:(fo_range)r;
-(fo_range)rangeOfString:(id)s options:(unsigned long)o range:(fo_range)r;
@end

#include "open/ui_common.h"
#include "open/ui_plist.h"
#include "open/ui_sql_arc.h"

// Entry point: inspects file off-main-thread, then launches the requested (or auto-detected) viewer.
struct fo_open_done_ctx {
  fo_inspect_rc rc;
  int req_kind;
  fo_kind detected;
  char path[1024];
  fo_file file;
};

static void fo_open_dispatch_main(void *x) {
  struct fo_open_done_ctx *d = (struct fo_open_done_ctx *)x;
  if (!FO.open || !FO.nav) { fo_file_close(&d->file); free(d); return; }
  if (d->rc != FO_INSPECT_OK) {
    fo_set_busy(0);
    [FO.tv setEditable:0];
    [FO.tv setText:fo_inspect_err(d->rc, d->path)];
    fo_style_nav(FO.root_vc, [fo_str(d->path) lastPathComponent], L("Cannot Open", "无法打开"), 1, 0);
    fo_set_toolbar(FO.root_vc, 0);
    free(d);
    return;
  }
  FO.file = d->file;
  fo_kind k = d->req_kind > 0 ? (fo_kind)d->req_kind : d->detected;
  if (k == FO_NONE) k = FO_TEXT;
  FO.kind = k;
  fo_draft_key();

  if (FO.file.st.size == 0 && k != FO_MD && k != FO_TEXT && k != FO_JSON && k != FO_XML && k != FO_LOG) {
    fo_set_busy(0);
    [FO.tv setEditable:0];
    [FO.tv setText:L("Empty file (0 bytes).", "空文件（0 字节）。")];
    fo_style_nav(FO.root_vc, [fo_str(FO.file.orig_path) lastPathComponent], L("0 bytes", "0 字节"), 1, 0);
    fo_set_toolbar(FO.root_vc, 0);
    free(d);
    return;
  }

  free(d);
  fo_dispatch_kind(k);
}

static void fo_open_bg(void *x) {
  struct fo_open_req *req = (struct fo_open_req *)x;
  struct fo_open_done_ctx *d = (struct fo_open_done_ctx *)calloc(1, sizeof *d);
  d->req_kind = req->kind;
  snprintf(d->path, sizeof d->path, "%s", req->path);
  free(req);
  d->rc = fo_file_open(d->path, &d->file);
  if (d->rc == FO_INSPECT_OK) {
    uint8_t hdr[4096];
    long nr = d->file.st.size > 0 ? pread(d->file.fd, hdr, sizeof hdr, 0) : 0;
    const char *dot = strrchr(d->path, '.'), *sl = strrchr(d->path, '/');
    const char *ext = (dot && (!sl || dot > sl)) ? dot + 1 : "";
    d->detected = fo_detect(nr > 0 ? hdr : 0, nr > 0 ? (size_t)nr : 0, ext);
  }
  dispatch_async_f(dispatch_get_main_queue(), d, fo_open_dispatch_main);
}

static void fo_present_viewer(const char *path, int kind) {
  if (FO.open || !path || !path[0]) return;
  id presenter = fo_top_vc();
  if (!presenter) return;

  FO.open = 1;
  FO.wrap = 1;
  FO.font_pt = [[C(UIFont) preferredFontForTextStyle:@"UICTFontTextStyleBody"] pointSize];
  if (FO.font_pt < 9.0 || FO.font_pt > 28.0) FO.font_pt = 14.0;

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
  fo_style_nav(vc, [fo_str(path) lastPathComponent], 0, 1, 0);
  fo_set_toolbar(vc, 0);

  id nav = [[C(UINavigationController) alloc] initWithRootViewController:vc];
  [nav setModalPresentationStyle:0]; // full-screen Preview style
  [nav setToolbarHidden:0 animated:0];
  [nav setModalInPresentation:1]; // swipe-down cannot silently lose unsaved edits
  FO.nav = nav;
  FO.root_vc = vc;
  FO.tv = tv;
  FO.spin = [[C(UIActivityIndicatorView) alloc] initWithActivityIndicatorStyle:100];
  [FO.spin setFrame:[tv bounds]];
  [FO.spin setAutoresizingMask:18];
  fo_text_apply_layout();
  [presenter presentViewController:nav animated:1 completion:0];
  fo_set_busy(1);

  struct fo_open_req *req = (struct fo_open_req *)calloc(1, sizeof *req);
  if (!req) { fo_do_close(0); return; }
  snprintf(req->path, sizeof req->path, "%s", path);
  req->kind = kind;
  dispatch_async_f(dispatch_get_global_queue(0, 0), req, fo_open_bg);
}

static void fo_bg_notify(CFNotificationCenterRef c, void *o, CFNotificationName n, const void *obj, CFDictionaryRef u) {
  (void)c; (void)o; (void)n; (void)obj; (void)u;
  fo_save_draft_if_dirty();
}

#include "open/hook.h"

static void fo_start(void *x) {
  (void)x;
  static int tries;
  Class k = objc_getClass("DocumentManagerExecutables.DOCItemCollectionViewController");
  Method m = k ? class_getInstanceMethod(k, sel_registerName("collectionView:contextMenuConfigurationForItemsAtIndexPaths:point:")) : 0;
  if (!m) {
    if (++tries < 100) dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), 0, fo_start);
    return;
  }
  fo_zh = [[[C(NSLocale) preferredLanguages] firstObject] hasPrefix:@"zh"];
  Method d = class_getInstanceMethod(objc_getClass("UIDeferredMenuElement"), sel_registerName("fulfilledElements"));
  if (d) fo_o_full = (id (*)(id, SEL))method_setImplementation(d, (IMP)fo_h_full);
  fo_o_menu = (id (*)(id, SEL, id, id, fo_pt))method_setImplementation(m, (IMP)fo_h_menu);
#if FO_ENABLE_TAP
  Method selm = class_getInstanceMethod(k, sel_registerName("collectionView:performPrimaryActionForItemAtIndexPath:"));
  if (!selm) selm = class_getInstanceMethod(k, sel_registerName("collectionView:didSelectItemAtIndexPath:"));
  if (selm) fo_o_did_select = (void (*)(id, SEL, id, id))method_setImplementation(selm, (IMP)fo_h_did_select);
#endif
  CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), 0, fo_bg_notify,
                                  CFSTR("UIApplicationDidEnterBackgroundNotification"), 0,
                                  CFNotificationSuspensionBehaviorDeliverImmediately);
}

__attribute__((constructor)) static void fo_init(void) {
  dispatch_async_f(dispatch_get_main_queue(), 0, fo_start);
}
