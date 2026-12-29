// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Files: a "Clean Up" button on the Browse page, beside its menu button. Part of Permissions.m, whose helpers it uses.
@interface NSObject (Browse)
-(id)trailingItemGroups; -(void)setTrailingItemGroups:(id)g; -(id)rightBarButtonItems; -(void)setRightBarButtonItems:(id)i animated:(BOOL)a; -(id)barButtonItems; -(id)initWithPrimaryAction:(id)a; -(id)initWithBarButtonItems:(id)i representativeItem:(id)r; -(void)setAccessibilityLabel:(id)l;
@end
static char b_own, b_grp; // the page's navigation item holds its button and the group of it: Files sets its buttons again now and then, and gets the same one added
static int b_in(id list, id x) { for (unsigned long i = 0; i < cl_count(list); ++i) if (N(list, i) == x) return 1; return 0; }
static id b_front(id list, id x) { id all = [C(NSMutableArray) arrayWithArray:list ? list : [C(NSArray) arrayWithObject:x]]; if (list) [all insertObject:x atIndex:0]; return all; }
static id b_groups(id item, id g) { id mine = objc_getAssociatedObject(item, &b_grp); return !mine || b_in(g, mine) ? g : b_front(g, mine); } // from left to right
static id b_items(id item, id l) { id mine = objc_getAssociatedObject(item, &b_own); if (!mine || b_in(l, mine)) return l; id all = [C(NSMutableArray) arrayWithArray:l ? l : [C(NSArray) arrayWithObject:mine]]; if (l) [all addObject:mine]; return all; } // from right to left
static void (*o_groups)(id, SEL, id); static void h_groups(id me, SEL c, id g) { o_groups(me, c, b_groups(me, g)); }
static void (*o_items)(id, SEL, id, BOOL); static void h_items(id me, SEL c, id l, BOOL a) { o_items(me, c, b_items(me, l), a); }
static void b_put(id vc) { id item = [vc navigationItem]; if (!item) return; int groups = o_groups != 0; id b = objc_getAssociatedObject(item, &b_own);
  if (!b) { b = [[[C(UIBarButtonItem) alloc] initWithPrimaryAction:k_item()] autorelease]; if (!b) return; [b setAccessibilityLabel:L("Clean Up", "清理")]; objc_setAssociatedObject(item, &b_own, b, 0x301);
    if (groups) { id g = [[[C(UIBarButtonItemGroup) alloc] initWithBarButtonItems:[C(NSArray) arrayWithObject:b] representativeItem:0] autorelease]; objc_setAssociatedObject(item, &b_grp, g, 0x301); } }
  if (groups) { id g = [item trailingItemGroups]; if (!b_in(g, objc_getAssociatedObject(item, &b_grp))) [item setTrailingItemGroups:g]; } else { id l = [item rightBarButtonItems]; if (!b_in(l, b)) [item setRightBarButtonItems:l animated:0]; } }
static void (*o_will)(id, SEL, BOOL); static void h_will(id me, SEL c, BOOL a) { o_will(me, c, a); b_put(me); }
static void (*o_did)(id, SEL, BOOL); static void h_did(id me, SEL c, BOOL a) { o_did(me, c, a); b_put(me); }
// Only for this class, also when it is a class above it that has the method.
static void b_hook(Class k, const char *n, void *f, void **o) { SEL q = sel_registerName(n); Method m = k ? class_getInstanceMethod(k, q) : 0; if (!m) return; *o = Str((void *)method_getImplementation(m)); if (!class_addMethod(k, q, (IMP)Sgn(f), method_getTypeEncoding(m))) *o = (void *)method_setImplementation(m, (IMP)f); }
static void b_start(void) { Class k = objc_getClass("DOCSidebarViewController"), i = objc_getClass("UINavigationItem"); if (!k) return; b_hook(i, "setTrailingItemGroups:", h_groups, (void **)&o_groups); if (!o_groups) b_hook(i, "setRightBarButtonItems:animated:", h_items, (void **)&o_items);
  b_hook(k, "viewWillAppear:", h_will, (void **)&o_will); b_hook(k, "viewDidAppear:", h_did, (void **)&o_did); id v = w_seek([w_front() rootViewController], k, 0); if (v) b_put(v); }
