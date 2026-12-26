// SPDX-License-Identifier: GPL-3.0-or-later
// Files: "Permissions" in the menu of a file or folder: who may read, write and run it (chmod). And "Clean Up", see cleanpage.h.
#import <Foundation/Foundation.h>
#include "c.h"
#pragma clang diagnostic error "-Wimplicit-function-declaration"
#pragma clang diagnostic error "-Wobjc-method-access"
int strcmp(const char *, const char *); int strncmp(const char *, const char *, size_t); char *strcpy(char *, const char *); void free(void *); void *calloc(size_t, size_t); char *realpath(const char *, char *); int stat(const char *, void *); int lstat(const char *, void *); int fchmodat(int, const char *, unsigned short, int); unsigned geteuid(void); int *__error(void);
void *getpwuid(unsigned); void *getgrgid(unsigned); void objc_setAssociatedObject(id, const void *, id, unsigned long); id objc_getAssociatedObject(id, const void *); Class objc_allocateClassPair(Class, const char *, size_t); void objc_registerClassPair(Class); Method class_getInstanceMethod(Class, SEL); Class object_getClass(id); Class class_getSuperclass(Class); Ivar class_getInstanceVariable(Class, const char *);
#include "fixed.h"
struct st64 { int dev; unsigned short mode, nlink; unsigned long ino; unsigned uid, gid; int rdev, pad; long t[8]; long size, blocks; char b[40]; };
@interface NSObject (Any)
-(id)numberWithInteger:(long)n; -(long)integerValue; -(id)autorelease; -(id)new; -(id)presentingViewController; -(unsigned long)length; -(long)section; -(long)row; -(id)stringWithUTF8String:(const char *)s; -(BOOL)hasPrefix:(id)s; -(id)path; -(id)fileURL; -(BOOL)isKindOfClass:(Class)c; -(id)description; -(BOOL)containsString:(id)s; -(id)lastPathComponent; -(id)stringByAppendingString:(id)s;
-(id)arrayWithArray:(id)a; -(id)arrayWithObject:(id)a; -(void)addObject:(id)o; -(void)insertObject:(id)o atIndex:(unsigned long)i; -(void)replaceObjectAtIndex:(unsigned long)i withObject:(id)o; -(id)firstObject; -(id)preferredLanguages;
-(id)actionProvider; -(void)setActionProvider:(void *)b; -(id)children; -(id)menuByReplacingChildren:(id)c; -(id)menuWithTitle:(id)t image:(id)i identifier:(id)d options:(unsigned long)o children:(id)c; -(id)actionWithTitle:(id)t image:(id)i identifier:(id)d handler:(void *)b; -(id)image; -(id)systemImageNamed:(id)n; -(id)cellForItemAtIndexPath:(id)p;
-(id)sharedApplication; -(id)windows; -(BOOL)isKeyWindow; -(id)rootViewController; -(id)presentedViewController; -(void)presentViewController:(id)v animated:(BOOL)a completion:(void *)b; -(void)dismissViewControllerAnimated:(BOOL)a completion:(void *)b; -(id)initWithRootViewController:(id)v; -(id)sheetPresentationController; -(void)setDetents:(id)d; -(id)mediumDetent; -(id)largeDetent; -(void)setPrefersGrabberVisible:(BOOL)b;
-(id)initWithStyle:(long)s; -(id)initWithStyle:(long)s reuseIdentifier:(id)r; -(void)setTitle:(id)t; -(id)navigationItem; -(id)initWithBarButtonSystemItem:(long)i target:(id)t action:(SEL)a; -(void)setLeftBarButtonItem:(id)b; -(void)setRightBarButtonItem:(id)b; -(id)rightBarButtonItem; -(void)setEnabled:(BOOL)b;
-(id)textLabel; -(id)detailTextLabel; -(void)setText:(id)s; -(void)setTextColor:(id)c; -(id)secondaryLabelColor; -(void)setNumberOfLines:(long)n; -(void)setAccessoryType:(long)t; -(void)setSelectionStyle:(long)s; -(void)deselectRowAtIndexPath:(id)p animated:(BOOL)a; -(void)reloadData; -(id)tableView;
-(id)alertControllerWithTitle:(id)t message:(id)m preferredStyle:(long)s; -(id)actionWithTitle:(id)t style:(long)s handler:(void *)b; -(void)addAction:(id)a;
@end
#define C(n) ((id)objc_getClass(#n))
#define N(i, n) ((id)[(i) objectAtIndex:(n)])
static BOOL zh; static id str(const char *c) { id r = [C(NSString) stringWithUTF8String:c ? c : ""]; return r ? r : @""; }
#define L(en, cn) str(zh ? cn : en)

// Blocks made in C. The invoke pointer is signed the way arm64e callers check it.
struct blk { void *isa; int flags, r; void *run; void *d; void *c; };
static void fillBlk(struct blk *b, void *f, void *c) { static struct { unsigned long r, size; } d = { 0, sizeof(struct blk) }; b->isa = dlsym((void *)-2, "_NSConcreteGlobalBlock"); b->flags = 1 << 28; b->d = &d; b->c = c; void *p = f; __asm__("pacia %0, %1" : "+r"(p) : "r"(&b->run)); b->run = p; }
static id callBlk(id o, id a) { void *p = ((struct blk *)o)->run; __asm__("xpaci %0" : "+r"(p)); return ((id (*)(id, id))p)(o, a); }

// The page
static struct { char path[1024], real[1024]; struct st64 st; unsigned mode; int why; id vc; } P;
enum { FREE, SYSTEM, APP, OTHERS, GONE };
static int tail(const char *p) { const char *q = strrchr(p, '/'); if (!q || strlen(q) != 37) return 0; for (int i = 1; i < 37; ++i) { char c = q[i]; if (i == 9 || i == 14 || i == 19 || i == 24 ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) return 0; } return 1; }
static int depth(const char *p, const char *d) { size_t n = strlen(d); if (strncmp(p, d, n)) return -1; if (!p[n]) return 0; if (p[n] != '/') return -1; int k = 0; for (p += n; *p; ++p) k += *p == '/'; return k; }
static int look(struct st64 *st) { if (!realpath(P.path, P.real) || stat(P.real, st)) return GONE; const char *p = P.real; if (bootPath(p)) return SYSTEM; int dir = (st->mode & 0170000) == 0040000;
  if (dir) { int v = depth(p, "/private/var"), m = depth(p, "/private/var/mobile"), l = depth(p, "/private/var/mobile/Library"); if (depth(p, "/private") == 1 || (v >= 0 && v < 2) || (m >= 0 && m < 2) || (l >= 0 && l < 2) || !strcmp(p, ANDROID)) return SYSTEM; // iOS does not come up without its own access to these
    const char *q = strrchr(p, '/'); char up[1024]; strcpy(up, p); *strrchr(up, '/') = 0; // Documents, Library and the like are iOS's as well
    if ((strstr(p, "/Containers/") || strstr(p, "/var/containers/")) && (tail(p) || tail(up) || !strcmp(q, "/File Provider Storage"))) return APP; }
  unsigned me = geteuid(); return me && me != st->uid ? OTHERS : FREE; }
static id named(void *e, unsigned n) { char b[200]; const char *s = e ? *(const char **)e : 0; if (s) snprintf(b, sizeof b, "%.150s (%u)", s, n); else snprintf(b, sizeof b, "%u", n); return str(b); }
static id shown(void) { id a = [str(P.path) lastPathComponent], b = [str(P.real) lastPathComponent]; struct st64 l; return lstat(P.path, &l) || (l.mode & 0170000) != 0120000 ? a : [[a stringByAppendingString:@" \u2192 "] stringByAppendingString:b]; } // a link: what is changed is what it leads to
static id modeText(void) { char b[40]; unsigned m = P.mode; int k = 0; for (int i = 8; i >= 0; --i) b[k++] = m >> i & 1 ? "xwr"[i % 3] : '-'; snprintf(b + k, sizeof b - k, m & 07000 ? "  %04o" : "  %03o", m & 07777); return str(b); }
static id top(void) { id w = [[C(UIApplication) sharedApplication] windows], r = 0; for (unsigned long i = 0; i < [w count]; ++i) if (!r || [N(w, i) isKeyWindow]) r = [N(w, i) rootViewController]; id p; while ((p = [r presentedViewController])) r = p; return r; }
static void say(id t, id m) { id a = [C(UIAlertController) alertControllerWithTitle:t message:m preferredStyle:1]; [a addAction:[C(UIAlertAction) actionWithTitle:L("OK", "好") style:1 handler:0]]; [top() presentViewController:a animated:1 completion:0]; }

static long p_secs(id me, SEL c, id t) { return 4; }
static long p_rows(id me, SEL c, id t, long i) { return i ? 3 : 4; }
static id p_head(id me, SEL c, id t, long i) { return i == 1 ? L("Owner", "所有者") : i == 2 ? L("Group", "群组") : i == 3 ? L("Everyone Else", "其他人") : 0; }
static id p_foot(id me, SEL c, id t, long i) { int dir = (P.st.mode & 0170000) == 0040000;
  if (i == 3) return dir ? L("For a folder, Write means adding, renaming and deleting what is inside, and Execute means going into it. What is inside keeps its own permissions.", "对文件夹来说，“写入”是指在里面添加、改名和删除，“执行”是指能进入。里面的内容保留各自的权限。") : 0;
  if (i) return 0; return P.why == SYSTEM ? L("iOS starts from this, so its permissions can't be changed here.", "iOS 启动和运行依赖它，不能在这里更改权限。") : P.why == APP ? L("This is the folder iOS made for an app. Its permissions can't be changed here, those of what is inside can.", "这是 iOS 给应用建立的文件夹，不能更改它本身的权限，里面的内容可以。") : P.why == OTHERS ? L("Only the owner can change the permissions, and Files is not the owner.", "只有所有者能更改权限，而“文件”不是它的所有者。") : 0; }
static id p_cell(id me, SEL c, id t, id ip) { long a = [ip section], b = [ip row]; id cell = [[[C(UITableViewCell) alloc] initWithStyle:1 reuseIdentifier:0] autorelease], l = [cell textLabel], d = [cell detailTextLabel];
  if (!a) { [cell setSelectionStyle:0]; [l setText:b == 0 ? L("Name", "名称") : b == 1 ? L("Owner", "所有者") : b == 2 ? L("Group", "群组") : L("Permissions", "权限")]; [d setText:b == 0 ? shown() : b == 1 ? named(getpwuid(P.st.uid), P.st.uid) : b == 2 ? named(getgrgid(P.st.gid), P.st.gid) : modeText()]; return cell; }
  unsigned bit = 1u << (8 - (a - 1) * 3 - b); [l setText:b == 0 ? L("Read", "读取") : b == 1 ? L("Write", "写入") : L("Execute", "执行")]; [cell setAccessoryType:P.mode & bit ? 3 : 0]; if (P.why) { [cell setSelectionStyle:0]; [l setTextColor:[C(UIColor) secondaryLabelColor]]; } return cell; }
static void p_tap(id me, SEL c, id t, id ip) { [t deselectRowAtIndexPath:ip animated:1]; long a = [ip section], b = [ip row]; if (!a || P.why) return; P.mode ^= 1u << (8 - (a - 1) * 3 - b); [[[me navigationItem] rightBarButtonItem] setEnabled:P.mode != (P.st.mode & 07777)]; [t reloadData]; }
static void p_cancel(id me, SEL c, id x) { [me dismissViewControllerAnimated:1 completion:0]; }
static void apply(void) { struct st64 n; char was[1024]; strcpy(was, P.real); int w = look(&n), e = 0;
  if (w || strcmp(was, P.real) || n.ino != P.st.ino || n.dev != P.st.dev || n.mode != P.st.mode) { say(L("Not Changed", "未更改"), L("The item changed in the meantime. Open Permissions again.", "这个项目刚刚有变动，请重新打开“权限”。")); return; }
  if (fchmodat(-2, P.real, P.mode, 0x800)) e = *__error(); else if (stat(P.real, &n) || (n.mode & 07777) != P.mode) e = -1; // 0x800: through no link
  if (e) { char b[60]; snprintf(b, sizeof b, " (%d)", e); id m = e == -1 ? L("The place it is stored in does not keep permissions.", "它所在的存储位置不保存权限。") : [(e == 1 || e == 13 ? L("iOS does not let Files change it.", "iOS 不允许“文件”更改它。") : L("The system reported an error.", "系统报告了错误。")) stringByAppendingString:str(b)]; say(L("Not Changed", "未更改"), m); return; }
  [P.vc dismissViewControllerAnimated:1 completion:0]; }
static void sure(struct blk *b, id x) { apply(); }
static void p_save(id me, SEL c, id x) { int dir = (P.st.mode & 0170000) == 0040000; unsigned need = dir ? 0500 : 0400; if ((P.st.mode & need) == need && (P.mode & need) != need) { static struct blk y; if (!y.run) fillBlk(&y, sure, 0);
    id a = [C(UIAlertController) alertControllerWithTitle:L("Take Away the Owner's Access?", "取消所有者的访问权限？") message:L("Files and the app it belongs to will not be able to open it until you give the permission back here.", "在你回到这里恢复权限之前，“文件”和它所属的应用都无法打开它。") preferredStyle:1];
    [a addAction:[C(UIAlertAction) actionWithTitle:L("Cancel", "取消") style:1 handler:0]]; [a addAction:[C(UIAlertAction) actionWithTitle:L("Change", "更改") style:2 handler:&y]]; [me presentViewController:a animated:1 completion:0]; return; } apply(); }
static void show(void *x) { static Class k; if (!k) { k = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidPermissionPage", 0); if (!k) return;
#define M(n, f, t) class_addMethod(k, sel_registerName(n), (IMP)Sgn((void *)f), t)
    M("numberOfSectionsInTableView:", p_secs, "q@:@"); M("tableView:numberOfRowsInSection:", p_rows, "q@:@q"); M("tableView:titleForHeaderInSection:", p_head, "@@:@q"); M("tableView:titleForFooterInSection:", p_foot, "@@:@q"); M("tableView:cellForRowAtIndexPath:", p_cell, "@@:@@"); M("tableView:didSelectRowAtIndexPath:", p_tap, "v@:@@"); M("permCancel:", p_cancel, "v@:@"); M("permSave:", p_save, "v@:@"); objc_registerClassPair(k); }
  if ([P.vc presentingViewController]) return; strcpy(P.path, x); // one page at a time: what it shows is what it changes
  P.why = look(&P.st); if (P.why == GONE) { say(L("Not Available", "无法读取"), L("The item is gone or iOS does not let Files look at it.", "这个项目已不存在，或 iOS 不允许“文件”查看它。")); return; } P.mode = P.st.mode & 07777;
  id v = [[(id)k alloc] initWithStyle:2], i = [v navigationItem]; [v setTitle:L("Permissions", "权限")]; [i setLeftBarButtonItem:[[[C(UIBarButtonItem) alloc] initWithBarButtonSystemItem:1 target:v action:sel_registerName("permCancel:")] autorelease]];
  if (!P.why) { [i setRightBarButtonItem:[[[C(UIBarButtonItem) alloc] initWithBarButtonSystemItem:3 target:v action:sel_registerName("permSave:")] autorelease]]; [[i rightBarButtonItem] setEnabled:0]; }
  id n = [[[C(UINavigationController) alloc] initWithRootViewController:v] autorelease]; [P.vc release]; P.vc = v; [[n sheetPresentationController] setPrefersGrabberVisible:1]; [top() presentViewController:n animated:1 completion:0]; }

#include "cleanpage.h"

// The menu. Each has its own record, which is never used for another: UIKit may hold on to an action for as long as it likes.
struct menu { struct blk make, tap, add; id orig; char path[1024]; }; static struct menu *Q[64]; static unsigned at;
static void chosen(struct blk *b, id x) { dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), ((struct menu *)b->c)->path, show); }
static void adding(struct blk *b, id x) { dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), ((struct menu *)b->c)->path, k_flip); }
static id after(id m, id a, int deep) { Class M_ = objc_getClass("UIMenu"); id all = [C(NSMutableArray) arrayWithArray:[m children]]; // the menu with it behind "Get Info", or none
  for (unsigned long i = 0; i < [all count]; ++i) { id g = N(all, i), r; if ([g isKindOfClass:M_]) { if (deep && (r = after(g, a, deep - 1))) { [all replaceObjectAtIndex:i withObject:r]; return [m menuByReplacingChildren:all]; } } else if ([[[g image] description] containsString:@"info.circle"]) { [all insertObject:a atIndex:i + 1]; return [m menuByReplacingChildren:all]; } } return 0; }
static id item(struct menu *q) { return [C(UIAction) actionWithTitle:L("Permissions", "权限") image:[C(UIImage) systemImageNamed:@"lock"] identifier:0 handler:&q->tap]; }
static id cleaner(struct menu *q) { struct st64 s; int dir = !lstat(q->path, &s) && (s.mode & 0170000) == 0040000; id k = k_mine(q->path), l = [[C(NSMutableArray) new] autorelease];
  if (k) { int on = cl_has(cl_load(), k); [l addObject:[C(UIAction) actionWithTitle:on ? L("Remove from Clean-Up List", "从清理路径中移除") : dir ? L("Add Folder to Clean-Up List", "将该目录添加到清理路径") : L("Add File to Clean-Up List", "将该文件添加到清理路径") image:[C(UIImage) systemImageNamed:on ? @"minus.circle" : @"plus.circle"] identifier:0 handler:&q->add]]; }
  [l addObject:k_item()]; return [C(UIMenu) menuWithTitle:L("Clean Up", "清理") image:[C(UIImage) systemImageNamed:@"paintbrush"] identifier:0 options:0 children:l]; }
static id one(id list, id a) { id box = [C(UIMenu) menuWithTitle:@"" image:0 identifier:0 options:1 children:list], r = after(box, a, 4); if (r) return [r children]; id all = [C(NSMutableArray) arrayWithArray:list]; [all addObject:[C(UIMenu) menuWithTitle:@"" image:0 identifier:0 options:1 children:[C(NSArray) arrayWithObject:a]]]; return all; }
static id into(id list, struct menu *q) { return one(one(list, cleaner(q)), item(q)); }
// Files gives an empty place that UIKit fills when the menu opens: the element is marked, and what it was filled with is added to.
static char mark, done, from; static id (*o_full)(id, SEL); static id h_full(id me, SEL c) { id r = o_full(me, c), q = r && [r count] ? objc_getAssociatedObject(me, &mark) : 0; if (!r) return r; if (objc_getAssociatedObject(me, &from) == r) return objc_getAssociatedObject(me, &done);
  if (!q) { if (!k_new(r) || k_got(r)) return r; id w = [C(NSMutableArray) arrayWithArray:r]; [w addObject:k_item()]; objc_setAssociatedObject(me, &done, w, 0x301); objc_setAssociatedObject(me, &from, r, 0x301); return w; }
  id n = into(r, (struct menu *)[q integerValue]); objc_setAssociatedObject(me, &done, n, 0x301); objc_setAssociatedObject(me, &from, r, 0x301); return n; }
static id made(struct blk *b, id sug) { struct menu *q = b->c; id m = q->orig ? callBlk(q->orig, sug) : 0; if (!m) return m; id l = [m children], e = [l count] == 1 ? N(l, 0) : 0; if (e && o_full && [e isKindOfClass:objc_getClass("UIDeferredMenuElement")]) { objc_setAssociatedObject(e, &from, 0, 0x301); objc_setAssociatedObject(e, &done, 0, 0x301); objc_setAssociatedObject(e, &mark, [C(NSNumber) numberWithInteger:(long)q], 0x301); return m; }
  return [m menuByReplacingChildren:into(l, q)]; }
static id nodeOf(id cell) { static long (*off)(Ivar); if (!off && !(off = dlsym((void *)-2, "ivar_getOffset"))) return 0; Ivar v = cell ? class_getInstanceVariable(object_getClass(cell), "cellContent") : 0; id ct = v ? *(id *)((char *)cell + off(v)) : 0; v = ct ? class_getInstanceVariable(object_getClass(ct), "node") : 0; id n = v ? *(id *)((char *)ct + off(v)) : 0; Class k = objc_getClass("FINode"); return n && k && [n isKindOfClass:k] ? n : 0; }
typedef struct { double x, y; } Two; static id (*o_menu)(id, SEL, id, id, Two);
static id h_menu(id me, SEL c, id v, id a, Two p) { id r = o_menu(me, c, v, a, p); if (!r || [a count] != 1) return r; id n = nodeOf([v cellForItemAtIndexPath:[a firstObject]]), u = n ? [n fileURL] : 0; const char *f = u ? [[u path] UTF8String] : 0; id o = [r actionProvider]; if (!f || strlen(f) > 1000 || !o) return r;
  struct menu *q = calloc(1, sizeof *q), **s = &Q[at++ & 63]; if (!q) return r; if (*s) { [(*s)->orig release]; (*s)->orig = 0; } *s = q; q->orig = [o retain]; strcpy(q->path, f); fillBlk(&q->make, made, q); fillBlk(&q->tap, chosen, q); fillBlk(&q->add, adding, q); [r setActionProvider:&q->make]; return r; }
static id (*o_mk)(id, SEL, id, id, id, unsigned long, id); static id h_mk(id me, SEL c, id t, id i, id d, unsigned long o, id l) { static int in; if (!in && l && k_new(l) && !k_got(l)) { in = 1; id n = [C(NSMutableArray) arrayWithArray:l]; [n addObject:k_item()]; l = n; in = 0; } return o_mk(me, c, t, i, d, o, l); }
static void start(void *x) { static int t; Class k = objc_getClass("DocumentManagerExecutables.DOCItemCollectionViewController"); Method m = k ? class_getInstanceMethod(k, sel_registerName("collectionView:contextMenuConfigurationForItemsAtIndexPaths:point:")) : 0;
  if (!m) { if (++t < 100) dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), 0, start); return; } Method d = class_getInstanceMethod(objc_getClass("UIDeferredMenuElement"), sel_registerName("fulfilledElements")); if (d) o_full = (void *)method_setImplementation(d, (IMP)h_full); Method mk = class_getInstanceMethod(object_getClass((id)objc_getClass("UIMenu")), sel_registerName("menuWithTitle:image:identifier:options:children:")); if (mk) o_mk = (void *)method_setImplementation(mk, (IMP)h_mk); zh = [[[C(NSLocale) preferredLanguages] firstObject] hasPrefix:@"zh"]; o_menu = (void *)method_setImplementation(m, (IMP)h_menu); }
__attribute__((constructor)) static void init(void) { dispatch_async_f(dispatch_get_main_queue(), 0, start); }
