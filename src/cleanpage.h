// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Files: the "Clean Up" page, and adding a file or folder to its list. Part of Permissions.m, whose helpers it uses.
#include "cleanlist.h"
@interface NSObject (Clean)
-(id)copy; -(void)addTextFieldWithConfigurationHandler:(void *)b; -(id)textFields; -(id)text; -(id)stringFromByteCount:(long)n countStyle:(long)s; -(id)systemRedColor; -(id)systemBlueColor; -(void)setTextAlignment:(long)a; -(id)view; -(id)image; -(id)stringByTrimmingCharactersInSet:(id)s; -(id)whitespaceAndNewlineCharacterSet;
@end
static struct { id vc, alert; struct cl c, pending; int busy; } K;
struct gone { struct cl snap; long freed; unsigned failed; };
static void k_reload(void) { [K.c.items release]; K.c = cl_load(); [K.c.items retain]; if (K.vc) [[K.vc tableView] reloadData]; }
static id k_add(const char *in) { char p[1400]; struct st64 s; if (!cl_real(in, p) || lstat(p, &s)) return L("There is nothing at this path. Type the full path, beginning with /.", "这个路径下没有内容。请填写从 / 开始的完整路径。"); // the message, or none
  if (!cl_allowed(p)) return L("iOS or an app needs this place as a whole, so it can't be cleared. You can add something further inside.", "iOS 或应用要依靠这个位置，不能整个清理。可以添加它里面更具体的内容。");
  id key = cl_key(p); if (!key) return L("The app this folder belongs to can't be told, so it could not be found again after an update.", "无法确定这个目录属于哪个应用，应用更新后就找不到它了，所以没有添加。"); return cl_set(key, 1) ? 0 : L("The list could not be saved.", "清理配置无法保存。"); }
static id k_shown(id key) { const char *u = [key UTF8String]; return (u && u[0] != '/' && u[1] == ':') ? str(u + 2) : key; }
static id k_there(id key) { char p[1400]; return cl_path(key, p) ? @"" : L(" (not on this device)", "（这台设备上没有）"); }
static id k_place(id key) { char p[1400]; return cl_path(key, p) ? str(p) : [k_shown(key) stringByAppendingString:L(" (not on this device)", "（这台设备上没有）")]; }
static long k_secs(id me, SEL c, id t) { return 3; }
static long k_rows(id me, SEL c, id t, long i) { return i == 0 ? 3 : i == 1 ? cl_count(K.c.items) + 1 : 1; }
static id k_head(id me, SEL c, id t, long i) { return i == 0 ? L("Always Clear", "默认清理") : i == 1 ? L("Also Clear", "自定义路径") : 0; }
static id k_foot(id me, SEL c, id t, long i) { if (i == 0) return L("All matching cache, tmp and log folders of apps and the system. Databases, sign-in data, iCloud and Health data, documents an app shows in Files and anything changed in the last hour stay. Items cleared here are deleted permanently, not moved to Recently Deleted.", "清理所有应用和系统中的 cache、tmp、log/logs 目录。数据库、登录信息、iCloud 与健康数据、应用在“文件”里显示的文稿，以及一小时内改动过的文件会保留。清理功能会直接删除，不放入“最近删除”。");
  if (i == 1) return L("A folder is emptied, a file is deleted. Swipe left to take a path off the list. A path in an app's folder still leads there after the app is updated or installed again. You can also touch and hold a file or folder in Files to add it.", "文件夹会被清空，文件会被删除。向左滑可以移除路径。应用更新或重装后，仍会找到同一个应用的对应位置。也可以在“文件”里按住文件或文件夹来添加。");
  return cl_cloud() ? L("This list is shared with iPhone Storage in Settings and kept in iCloud Drive.", "这份配置与“设置”里的 iPhone 储存空间共用，并保存在 iCloud 云盘。") : L("This list is shared with iPhone Storage in Settings. It is also kept in iCloud Drive once that is turned on.", "这份配置与“设置”里的 iPhone 储存空间共用。登录并打开 iCloud 云盘后，会同步到 iCloud。"); }
static id k_cell(id me, SEL c, id t, id ip) { long a = [ip section], b = [ip row]; int item = a == 1 && b < (long)cl_count(K.c.items); id cell = [[[C(UITableViewCell) alloc] initWithStyle:item ? 3 : 0 reuseIdentifier:0] autorelease], l = [cell textLabel];
  if (a == 0) { [l setText:b == 0 ? L("Caches (cache)", "缓存（cache / Caches）") : b == 1 ? L("Temporary Files (tmp)", "临时文件（tmp）") : L("Logs (log / logs)", "日志（log / logs）")]; [cell setAccessoryType:(b == 0 ? K.c.cache : b == 1 ? K.c.tmp : K.c.logs) ? 3 : 0]; }
  else if (item) { id k = N(K.c.items, b), d = [cell detailTextLabel]; const char *u = [k UTF8String]; [l setText:[k lastPathComponent]]; [d setText:(u && u[0] != '/' && u[1] == ':') ? [str(u + 2) stringByAppendingString:k_there(k)] : k]; [d setNumberOfLines:3]; [d setTextColor:[C(UIColor) secondaryLabelColor]]; [cell setSelectionStyle:0]; }
  else if (a == 1) { [l setText:L("Add Path…", "添加路径…")]; [l setTextColor:[C(UIColor) systemBlueColor]]; }
  else { [l setText:K.busy ? L("Cleaning…", "正在清理…") : L("Clean Up", "清理")]; [l setTextAlignment:1]; [l setTextColor:K.busy ? [C(UIColor) secondaryLabelColor] : [C(UIColor) systemRedColor]]; } return cell; }
static BOOL k_can(id me, SEL c, id t, id ip) { return [ip section] == 1 && [ip row] < (long)cl_count(K.c.items); }
static id k_off(id me, SEL c, id t, id ip) { return L("Remove", "移除"); }
static void k_edit(id me, SEL c, id t, long style, id ip) { if (style == 1 && k_can(me, c, t, ip)) { cl_set(N(K.c.items, [ip row]), 0); k_reload(); } }
static void k_drop_alert(struct blk *b, id x) { [K.alert release]; K.alert = 0; }
static void k_typed(struct blk *b, id x) { id s = [[N([K.alert textFields], 0) text] stringByTrimmingCharactersInSet:[C(NSCharacterSet) whitespaceAndNewlineCharacterSet]], m = [s length] ? k_add([s UTF8String]) : 0; [K.alert release]; K.alert = 0; k_reload(); if (m) say(L("Not Added", "没有添加"), m); }
static void k_done(void *x) { struct gone *g = x; K.busy = 0; [g->snap.items release]; k_reload(); id m = [[C(NSByteCountFormatter) stringFromByteCount:g->freed countStyle:0] stringByAppendingString:L(" freed.", " 已释放。")]; if (g->failed) m = [m stringByAppendingString:L(" Some items on your list could not be deleted.", " 自定义路径里有部分内容无法删除。")]; say(L("Done", "完成"), m); free(g); }
static void k_work(void *x) { id pool = [C(NSAutoreleasePool) new]; struct gone *g = x; sc_result r = { 0 }; cl_everything(g->snap, &r); g->freed = r.freed; g->failed = r.failed; [pool release]; dispatch_async_f(dispatch_get_main_queue(), g, k_done); }
static void k_drop_pending(struct blk *b, id x) { [K.pending.items release]; K.pending.items = 0; }
static void k_go(struct blk *b, id x) { if (K.busy) { k_drop_pending(b, x); return; } struct gone *g = calloc(1, sizeof *g); if (!g) { k_drop_pending(b, x); return; } g->snap = K.pending; K.pending.items = 0; K.busy = 1; [[K.vc tableView] reloadData]; dispatch_async_f(dispatch_get_global_queue(17, 0), g, k_work); }
static void k_tap(id me, SEL c, id t, id ip) { [t deselectRowAtIndexPath:ip animated:1]; long a = [ip section], b = [ip row]; if (K.busy) return;
  if (a == 0) { struct cl n = cl_load(); if (b == 0) n.cache = !n.cache; else if (b == 1) n.tmp = !n.tmp; else n.logs = !n.logs; cl_save(n); k_reload(); return; }
  if (a == 1) { if (b < (long)cl_count(K.c.items)) return; static struct blk y, yc; if (!y.run) { fillBlk(&y, k_typed, 0); fillBlk(&yc, k_drop_alert, 0); } id q = [C(UIAlertController) alertControllerWithTitle:L("Add Path", "添加清理路径") message:L("The full path of a file or folder, beginning with /", "文件或文件夹的完整路径，以 / 开头") preferredStyle:1]; [q addTextFieldWithConfigurationHandler:0]; [N([q textFields], 0) setText:@"/var/mobile/"]; [q addAction:[C(UIAlertAction) actionWithTitle:L("Cancel", "取消") style:1 handler:&yc]]; [q addAction:[C(UIAlertAction) actionWithTitle:L("Add", "添加") style:0 handler:&y]]; [K.alert release]; K.alert = [q retain]; [me presentViewController:q animated:1 completion:0]; return; }
  k_reload(); unsigned long n = cl_count(K.c.items); if (!n && !K.c.cache && !K.c.tmp && !K.c.logs) { say(L("Nothing to Clear", "没有要清理的内容"), 0); return; }
  id m = L("This can't be undone. Items are deleted permanently, not moved to Recently Deleted.\n", "删除后无法恢复，将直接删除而不会放入“最近删除”。\n");
  if (K.c.cache) m = [m stringByAppendingString:L("\n• Caches of all apps & system (cache / Caches)", "\n• 应用与系统的缓存目录（cache / Caches）")];
  if (K.c.tmp) m = [m stringByAppendingString:L("\n• Temporary files of all apps & system (tmp)", "\n• 应用与系统的临时目录（tmp）")];
  if (K.c.logs) m = [m stringByAppendingString:L("\n• Logs of all apps & system (log / logs)", "\n• 应用与系统的日志目录（log / logs）")];
  for (unsigned long i = 0; i < n; ++i) m = [[m stringByAppendingString:@"\n• "] stringByAppendingString:k_place(N(K.c.items, i))];
  [K.pending.items release]; K.pending = K.c; K.pending.items = [K.c.items copy];
  static struct blk z, zc; if (!z.run) { fillBlk(&z, k_go, 0); fillBlk(&zc, k_drop_pending, 0); }
  id q = [C(UIAlertController) alertControllerWithTitle:L("Clean Up?", "开始清理？") message:m preferredStyle:1]; [q addAction:[C(UIAlertAction) actionWithTitle:L("Cancel", "取消") style:1 handler:&zc]]; [q addAction:[C(UIAlertAction) actionWithTitle:L("Clean Up", "清理") style:2 handler:&z]]; [me presentViewController:q animated:1 completion:0]; }
static void k_show(void *x) { static Class k; if (!k) { k = objc_allocateClassPair(objc_getClass("UITableViewController"), "iDroidCleanPage", 0); if (!k) return;
#define KM(n, f, t) class_addMethod(k, sel_registerName(n), (IMP)Sgn((void *)f), t)
    KM("numberOfSectionsInTableView:", k_secs, "q@:@"); KM("tableView:numberOfRowsInSection:", k_rows, "q@:@q"); KM("tableView:titleForHeaderInSection:", k_head, "@@:@q"); KM("tableView:titleForFooterInSection:", k_foot, "@@:@q"); KM("tableView:cellForRowAtIndexPath:", k_cell, "@@:@@"); KM("tableView:didSelectRowAtIndexPath:", k_tap, "v@:@@"); KM("tableView:canEditRowAtIndexPath:", k_can, "B@:@@"); KM("tableView:commitEditingStyle:forRowAtIndexPath:", k_edit, "v@:@q@"); KM("tableView:titleForDeleteConfirmationButtonForRowAtIndexPath:", k_off, "@@:@@"); KM("permCancel:", p_cancel, "v@:@"); objc_registerClassPair(k); }
  if ([K.vc presentingViewController]) return; k_reload(); id v = [[(id)k alloc] initWithStyle:2]; [v setTitle:L("Clean Up", "清理")]; [[v navigationItem] setRightBarButtonItem:[[[C(UIBarButtonItem) alloc] initWithBarButtonSystemItem:0 target:v action:sel_registerName("permCancel:")] autorelease]];
  id n = [[[C(UINavigationController) alloc] initWithRootViewController:v] autorelease]; [K.vc release]; K.vc = v; [top() presentViewController:n animated:1 completion:0]; }
static void k_open(struct blk *b, id x) { dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), 0, k_show); }
static id k_item(void) { static struct blk y; if (!y.run) fillBlk(&y, k_open, 0); return [C(UIAction) actionWithTitle:L("Clean Up…", "清理…") image:[C(UIImage) systemImageNamed:@"paintbrush"] identifier:0 handler:&y]; }
static id k_mine(const char *f) { char p[1400]; return cl_real(f, p) && cl_allowed(p) ? cl_key(p) : 0; } // its name on the list, if it may be there
static void k_flip(void *x) { char *f = x; id key = k_mine(f), m = 0; if (key && cl_has(cl_load(), key)) cl_set(key, 0); else if (!(m = k_add(f))) m = 0; if (m) say(L("Not Added", "没有添加"), m); }
static int k_has(id list, id icon) { for (unsigned long i = 0; i < cl_count(list); ++i) { id e = N(list, i); if ([[[e image] description] containsString:icon] || ([e isKindOfClass:objc_getClass("UIMenu")] && k_has([e children], icon))) return 1; } return 0; }
// Any folder/toolbar menu with "New Folder" (and not an item's context menu, which has Rename/Duplicate/Delete) gets the page as well.
static int k_new(id list) { return k_has(list, @"folder.badge.plus") && !k_has(list, @"pencil") && !k_has(list, @"doc.on.doc") && !k_has(list, @"trash"); }
static int k_got(id list) { return k_has(list, @"paintbrush"); }
