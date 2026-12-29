// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Files: "New File" below "New Folder", an empty file in the folder that is open. Part of Permissions.m, whose helpers it uses.
int open(const char *, int, ...); int close(int);
@interface NSObject (NewFile)
-(id)childViewControllers; -(id)viewIfLoaded; -(id)window; -(id)view; -(void)setClearButtonMode:(long)m; -(void)setAutocorrectionType:(long)t; -(id)fileURLWithPath:(id)p isDirectory:(BOOL)d; -(id)initWithFilePresenter:(id)p; -(void)coordinateWritingItemAtURL:(id)u options:(unsigned long)o error:(id *)e byAccessor:(void *)b; -(BOOL)respondsToSelector:(SEL)x; -(void)synchronize; -(id)objectForKey:(id)k; -(long)activationState; -(id)windowScene; -(id)displayName; -(id)localizedDescription; -(unsigned long)attributes; -(BOOL)isEqualToString:(id)s;
@end
static struct { id alert, node; char dir[1100]; } W;
struct made { char dir[1100], name[260]; id node, why; int err; };
// The list of files in front: the page on top of the others first, then what is below it.
static id w_seek(id vc, Class k, int deep) { if (!vc || deep > 24) return 0; if ([vc isKindOfClass:k]) return [[vc viewIfLoaded] window] ? vc : 0; id l = [vc childViewControllers]; for (unsigned long i = [l count]; i-- > 0;) { id r = w_seek(N(l, i), k, deep + 1); if (r) return r; } return 0; }
// The window in front that takes the keys. Several can be open on an iPad, those behind don't count.
static id w_front(void) { id w = [[C(UIApplication) sharedApplication] windows], r = 0; for (unsigned long i = [w count]; i-- > 0;) { id x = N(w, i), sc = [x windowScene]; if (sc && [sc activationState]) continue; if ([x isKeyWindow]) return x; if (!r && [x rootViewController]) r = x; } return r; }
// The one list in it. In columns there are several: the last is the folder opened last, and the prompt names it.
static id w_list(void) { Class k = objc_getClass("DocumentManagerExecutables.DOCItemCollectionViewController"); id best = 0; if (k) for (id v = [w_front() rootViewController]; v; v = [v presentedViewController]) { id r = w_seek(v, k, 0); if (r) best = r; } return best; }
static void *w_get(void) { static void *f; static int did; if (!did) { did = 1; f = dlsym((void *)-2, "$s26DocumentManagerExecutables31DOCItemCollectionViewControllerC12observedNodeSo7DOCNode_pSgvgTj"); } return f; }
// A Swift method without arguments: it takes the object in x20.
static id w_swift(void *p, id me) { PAC("xpaci %0" : "+r"(p));
  register id self __asm__("x20") = me; register id r __asm__("x0"); register void *go __asm__("x8") = p;
  __asm__ volatile("blr x8" : "=r"(r), "+r"(self), "+r"(go) :: "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x19", "x21", "x22", "x23", "x24", "x25", "x26", "x27", "x28", "x30", "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31"); return r; }
// The folder it shows: observedNode. The caller releases it.
static id w_node(void) { void *p = w_get(); id vc = p ? w_list() : 0; return vc ? w_swift(p, vc) : 0; }
// Has the list read its folder again, as when the folder is opened. It hears only of what Files does itself.
static void w_again(id made) { void *p = dlsym((void *)-2, "$s26DocumentManagerExecutables17DOCNodeCollectionC18restartObservationyyFTj"); long (*off)(Ivar) = dlsym((void *)-2, "ivar_getOffset"); Class k = objc_getClass("DocumentManagerExecutables.DOCNodeCollection"); id now = w_node(); BOOL here = now && now == made; [now release]; if (!p || !off || !k || !here) return;
  id vc = w_list(); Ivar v = class_getInstanceVariable(object_getClass(vc), "nodeCollection"); id c = v ? *(id *)((char *)vc + off(v)) : 0; if (c && [c isKindOfClass:k]) { [c retain]; w_swift(p, c); [c release]; } }
static void w_drop(void) { [W.alert release]; W.alert = 0; [W.node release]; W.node = 0; }
static void w_cancel(struct blk *b, id x) { w_drop(); }
static void w_told(void *x) { struct made *m = x; int e = m->err; if (!e) { if ([m->node respondsToSelector:sel_registerName("synchronize")]) [m->node synchronize]; w_again(m->node); if (m->name[0] == '.') say(L("File Created", "已新建"), L("Files does not show items whose name begins with a dot.", "名称以 . 开头的文件，“文件”里不会显示。")); }
  else { char b[40]; snprintf(b, sizeof b, " (%d)", e); say(L("Not Created", "没有新建"), e == 17 ? L("There is already an item with this name here.", "这里已经有同名的项目。") : e == 1 || e == 13 || e == 30 ? L("iOS does not let Files write to this folder.", "iOS 不允许“文件”写入这个文件夹。") : e == 2 || e == 20 ? L("This folder is no longer here.", "这个文件夹已经不在了。") : m->why ? m->why : e == 28 || e == 69 ? L("There is not enough space.", "存储空间不足。") : [L("The system reported an error.", "系统报告了错误。") stringByAppendingString:str(b)]); }
  [m->node release]; [m->why release]; free(m); }
// An iCloud file that is not downloaded is kept as .NAME.icloud up to iOS 16: the name is taken all the same.
static int w_taken(const char *dir, const char *name) { char p[1400]; struct st64 s; snprintf(p, sizeof p, "%s/%s", dir, name); if (!lstat(p, &s)) return 1; snprintf(p, sizeof p, "%s/.%s.icloud", dir, name); return !lstat(p, &s); }
static int w_make(const char *dir, const char *name) { char p[1400]; if (w_taken(dir, name)) return 17; if (snprintf(p, sizeof p, "%s/%s", strcmp(dir, "/") ? dir : "", name) >= (int)sizeof p) return 63; int f = open(p, 0x01000b01, 0644); if (f < 0) return *__error(); close(f); return 0; } // write only, new, not through a link, close on exec: what is there already is left alone
static void w_in(struct blk *b, id url) { struct made *m = b->c; const char *p = [[url path] UTF8String]; char d[1400]; if (!p || strlen(p) >= sizeof d) { m->err = 63; return; } strcpy(d, p); char *q = strrchr(d, '/'); if (!q) { m->err = 22; return; } *q = 0; m->err = w_make(d[0] ? d : "/", q + 1); }
static int w_synced(const char *p) { return strstr(p, "/Mobile Documents") || strstr(p, "/CloudStorage/") || strstr(p, "/File Provider Storage"); }
static void w_work(void *x) { id pool = [C(NSAutoreleasePool) new]; struct made *m = x;
  if (w_synced(m->dir)) { // a synced folder: its provider is to hear of it
    struct blk b; fillBlk(&b, w_in, m); id e = 0, c = [[C(NSFileCoordinator) alloc] initWithFilePresenter:0]; m->err = -1; [c coordinateWritingItemAtURL:[C(NSURL) fileURLWithPath:[[str(m->dir) stringByAppendingString:@"/"] stringByAppendingString:str(m->name)] isDirectory:0] options:0 error:&e byAccessor:&b]; if (m->err == -1 && e) m->why = [[e localizedDescription] retain]; [c release]; if (!c) m->err = w_make(m->dir, m->name);
  } else m->err = w_make(m->dir, m->name);
  [pool release]; dispatch_async_f(dispatch_get_main_queue(), m, w_told); }
static void w_typed(struct blk *b, id x) { id s = [[N([W.alert textFields], 0) text] stringByTrimmingCharactersInSet:[C(NSCharacterSet) whitespaceAndNewlineCharacterSet]]; const char *n = [s UTF8String]; id bad = !n || !n[0] ? L("Type a name.", "请填写名称。") : strchr(n, '/') || !strcmp(n, ".") || !strcmp(n, "..") ? L("A name can't be . or .. or have a / in it.", "名称不能是 . 或 ..，也不能包含 /。") : strlen(n) > 255 ? L("The name is too long.", "名称太长。") : 0;
  if (bad) { w_drop(); say(L("Not Created", "没有新建"), bad); return; } struct made *m = calloc(1, sizeof *m); if (!m) { w_drop(); return; } strcpy(m->dir, W.dir); strcpy(m->name, n); m->node = W.node; W.node = 0; w_drop(); dispatch_async_f(dispatch_get_global_queue(25, 0), m, w_work); }
// Why nothing can be added to this folder: the top folder of an app's container, as with "New Folder", or a cloud app's cache whose list is not made from the disk.
static id w_refuse(const char *p) { char o[1100]; if (bootPath(p)) return L("iOS starts from this folder, so nothing can be added to it here.", "iOS 启动和运行依赖这个文件夹，不能在这里添加内容。");
  if ((strstr(p, "/Containers/") || strstr(p, "/var/containers/")) && tail(p)) return L("iOS manages this app's folder. Open a folder in it, such as Documents.", "这是应用的总文件夹，由 iOS 管理。请打开里面的文件夹，例如 Documents。");
  const char *f = strstr(p, "/File Provider Storage"); if (f && strlen(p) < sizeof o) { strcpy(o, p); strcpy(o + (f - p), "/.com.apple.mobile_container_manager.metadata.plist"); id d = [C(NSDictionary) dictionaryWithContentsOfFile:str(o)], g = d ? [d objectForKey:@"MCMMetadataIdentifier"] : 0; if (g && ![g isEqualToString:@"group.com.apple.FileProvider.LocalStorage"]) return L("The app this folder belongs to does not take new files from here.", "这个文件夹所属的应用不接受从这里新建的文件。"); }
  return 0; }
static void w_ask(void *x) { if (W.alert && [W.alert presentingViewController]) return; w_drop(); id n = w_node(), u = [n respondsToSelector:sel_registerName("fileURL")] ? [n fileURL] : 0; const char *p = u ? [[u path] UTF8String] : 0; struct st64 s;
  if (!p || strlen(p) > 1000 || !realpath(p, W.dir) || stat(W.dir, &s) || (s.mode & 0170000) != 0040000) { [n release]; say(L("Not Available", "无法新建"), L("A file can't be made here. Open a folder first.", "这里不能新建文件，请先打开一个文件夹。")); return; }
  id no = w_refuse(W.dir); if (no) { [n release]; say(L("Not Available", "无法新建"), no); return; }
  char name[80]; for (int i = 1; i < 1000; ++i) { if (i == 1) snprintf(name, sizeof name, zh ? "未命名.txt" : "untitled.txt"); else snprintf(name, sizeof name, zh ? "未命名 %d.txt" : "untitled %d.txt", i); if (!w_taken(W.dir, name)) break; }
  static struct blk y, yc; if (!y.run) { fillBlk(&y, w_typed, 0); fillBlk(&yc, w_cancel, 0); }
  id in = [n respondsToSelector:sel_registerName("displayName")] ? [n displayName] : 0; if (!in || w_synced(W.dir) == 0) in = str(W.dir);
  id q = [C(UIAlertController) alertControllerWithTitle:L("New File", "新建文件") message:[L("An empty file in: ", "建立一个空文件，位置：") stringByAppendingString:in] preferredStyle:1]; [q addTextFieldWithConfigurationHandler:0]; id t = N([q textFields], 0); [t setText:str(name)]; [t setClearButtonMode:1]; [t setAutocorrectionType:1];
  [q addAction:[C(UIAlertAction) actionWithTitle:L("Cancel", "取消") style:1 handler:&yc]]; [q addAction:[C(UIAlertAction) actionWithTitle:L("Create", "新建") style:0 handler:&y]]; W.node = n; W.alert = [q retain]; id v = [w_front() rootViewController], u2; while ((u2 = [v presentedViewController])) v = u2; [v ? v : top() presentViewController:q animated:1 completion:0]; }
static void w_open(struct blk *b, id x) { dispatch_after_f(dispatch_time(0, 100000000), dispatch_get_main_queue(), 0, w_ask); }
static id w_item(void) { static struct blk y; if (!y.run) fillBlk(&y, w_open, 0); return [C(UIAction) actionWithTitle:L("New File", "新建文件") image:[C(UIImage) systemImageNamed:@"doc.badge.plus"] identifier:0 handler:&y]; }
// The list with it right behind "New Folder", wherever that is.
static id w_with(id list, int deep) { id all = [C(NSMutableArray) arrayWithArray:list]; Class m = objc_getClass("UIMenu"); for (unsigned long i = 0; i < [all count]; ++i) { id e = N(all, i), r; if ([e isKindOfClass:m]) { if (deep && (r = w_with([e children], deep - 1))) { [all replaceObjectAtIndex:i withObject:[e menuByReplacingChildren:r]]; return all; } } else if ([[[e image] description] containsString:@"folder.badge.plus"]) { if (!w_get() || ([e respondsToSelector:sel_registerName("attributes")] && [e attributes] & 1)) return 0; [all insertObject:w_item() atIndex:i + 1]; return all; } } return 0; }
// What a folder's menu gets: "New File" and "Clean Up".
static id w_more(id list) { id a = w_with(list, 4); if (!a) a = [C(NSMutableArray) arrayWithArray:list]; [a addObject:k_item()]; return a; }
