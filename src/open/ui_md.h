// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static fo_range md_cursor;
static void md_buttons(void);
static void md_render(void);
static void md_source(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (FO.busy || !FO.pretty_on || !FO.raw_text) return;
  FO.pretty_on = 0;
  [FO.tv setAttributedText:0];
  [FO.tv setText:FO.raw_text];
  [FO.tv setTextColor:[C(UIColor) labelColor]];
  [FO.tv setEditable:FO.original_text != 0];
  [FO.tv setTextContainerInset:(fo_inset){12,8,24,8}];
  fo_text_apply_layout();
  md_buttons();
  if (md_cursor.location <= [FO.raw_text length] && md_cursor.length <= [FO.raw_text length]-md_cursor.location) {
    [FO.tv setSelectedRange:md_cursor]; [FO.tv scrollRangeToVisible:md_cursor];
  }
  if (FO.original_text && (!b || !b->tag)) [FO.tv becomeFirstResponder];
}
static void md_preview(struct fo_blk *b, id act) {
  (void)b; (void)act;
  if (!FO.busy && !FO.pretty_on) md_render();
}
static void md_insert(struct fo_blk *b, id act) {
  (void)act;
  if (FO.busy || FO.pretty_on || !FO.original_text) return;
  id left = @"", right = @"", placeholder = L("Text","文字");
  switch (b->tag) {
    case 1: left = @"## "; placeholder = L("Heading","标题"); break;
    case 2: left = right = @"**"; break;
    case 3: left = right = @"*"; break;
    case 4: left = @"- [ ] "; break;
    case 5: left = @"> "; break;
    case 6: left = @"\x60\x60\x60\n"; right = @"\n\x60\x60\x60"; break;
    case 7: left = @"["; right = @"](https://)"; break;
    case 8: left = @"- "; break;
    default: return;
  }
  fo_range sel = [FO.tv selectedRange];
  id source = [FO.tv text];
  if (sel.location > [source length] || sel.length > [source length] - sel.location) return;
  id inner = sel.length ? [source substringWithRange:sel] : placeholder;
  id replacement = [[left stringByAppendingString:inner] stringByAppendingString:right];
  [FO.tv setText:[source stringByReplacingCharactersInRange:sel withString:replacement]];
  [FO.tv setSelectedRange:(fo_range){sel.location + [left length], [inner length]}];
  [FO.tv becomeFirstResponder];
}
static id md_button(id title, id icon, void *fn) {
  return [[[C(UIBarButtonItem) alloc] initWithPrimaryAction:fo_tool_act(title, icon, fn, 0, 0)] autorelease];
}
static void md_save_preview(struct fo_blk *b, id act) {
  if (FO.busy || !FO.raw_text || !FO.original_text) return;
  md_source(b, act);
  fo_act_text_save(b, act);
}
static void md_buttons(void) {
  id nav = [FO.root_vc navigationItem];
  id buttons = [C(NSMutableArray) array], menu = [C(NSMutableArray) array];
  if (FO.pretty_on) {
    if (fo_is_dirty_now() && FO.original_text) {
      id save = fo_tool_act(L("Save","保存"), @"square.and.arrow.down", (void *)md_save_preview, 0, 1);
      [buttons addObject:[[[C(UIBarButtonItem) alloc] initWithPrimaryAction:save] autorelease]];
    }
    [buttons addObject:md_button(FO.original_text ? L("Edit","编辑") : L("Source","源码"), 0, (void *)md_source)];
    [nav setPrompt:fo_is_dirty_now() ? L("Markdown · Unsaved","Markdown · 未保存") : L("Markdown · Preview","Markdown · 预览")];
  } else {
    if (FO.original_text) {
      [buttons addObject:md_button(L("Save","保存"), @"square.and.arrow.down", (void *)fo_act_text_save)];
      id titles[] = {L("Heading","标题"),L("Bold","粗体"),L("Italic","斜体"),L("Task","待办"),L("Quote","引用"),L("Code Block","代码块"),L("Link","链接"),L("List","列表")};
      id icons[] = {@"textformat.size",@"bold",@"italic",@"checklist",@"text.quote",@"chevron.left.forwardslash.chevron.right",@"link",@"list.bullet"};
      for (int i=0;i<8;i++) [menu addObject:fo_tool_act(titles[i],icons[i],(void *)md_insert,0,i+1)];
    }
    [buttons addObject:md_button(L("Preview","预览"), @"eye", (void *)md_preview)];
    [nav setPrompt:FO.original_text ? L("Markdown · Source","Markdown · 源码") : fo_ro_label(FO.file.ro)];
  }
  [menu addObject:fo_tool_act(L("Find","查找"),@"magnifyingglass",(void *)fo_act_find,0,0)];
  if (!FO.pretty_on) [menu addObject:fo_tool_act(L("Go to Line","跳转行"),@"arrow.down.to.line",(void *)fo_act_goto_line,0,0)];
  id m = [C(UIMenu) menuWithTitle:@"" image:0 identifier:0 options:0 children:menu];
  [buttons addObject:[[[C(UIBarButtonItem) alloc] initWithTitle:FO.pretty_on ? @"⋯" : @"Aa" menu:m] autorelease]];
  [nav setRightBarButtonItems:buttons];
}

static id md_style(unsigned k) {
  double pt = FO.font_pt;
  id attrs = [C(NSMutableDictionary) dictionary];
  id font = [C(UIFont) systemFontOfSize:pt weight:0], color = [C(UIColor) labelColor];
  if (k >= MD_H1 && k <= MD_H3)
    font = [C(UIFont) systemFontOfSize:pt * (k==MD_H1 ? 1.65 : k==MD_H2 ? 1.32 : 1.12) weight:0.4];
  if (k == MD_BOLD) font = [C(UIFont) systemFontOfSize:pt weight:0.4];
  if (k == MD_ITALIC) font = [C(UIFont) italicSystemFontOfSize:pt];
  if (k == MD_INLINE || k == MD_CODE || k == MD_TABLE) {
    font = [C(UIFont) monospacedSystemFontOfSize:pt * 0.83 weight:0];
    [attrs setObject:[C(UIColor) secondarySystemBackgroundColor] forKey:@"NSBackgroundColor"];
  }
  if (k == MD_MUTED) font = [C(UIFont) systemFontOfSize:pt * 0.82 weight:0];
  if (k == MD_STRIKE) [attrs setObject:[C(NSNumber) numberWithInteger:1] forKey:@"NSStrikethrough"];
  if (k == MD_QUOTE || k == MD_RULE || k == MD_MUTED) color = [C(UIColor) secondaryLabelColor];
  if (k == MD_LINK) color = [C(UIColor) systemBlueColor];
  [attrs setObject:font forKey:@"NSFont"];
  [attrs setObject:color forKey:@"NSColor"];
  return attrs;
}
struct md_job { id source; fo_md_doc doc; int ok; };
static void md_done(void *x) {
  struct md_job *j = x;
  fo_set_busy(0);
  if (FO.open && FO.tv && FO.kind == FO_MD && j->ok) {
    id result = [C(NSMutableAttributedString) new];
    id styles[MD_MUTED+1] = {0};
    for (size_t i=0; i<j->doc.count; i++) {
      fo_md_span p = j->doc.spans[i];
      id s = [[C(NSString) alloc] initWithBytes:j->doc.text.data+p.start length:p.len encoding:4];
      if (!s) continue;
      if (!styles[p.style]) styles[p.style] = md_style(p.style);
      id chunk = [[C(NSAttributedString) alloc] initWithString:s attributes:styles[p.style]];
      [result appendAttributedString:chunk];
      [chunk release]; [s release];
    }
    [FO.raw_text release]; FO.raw_text = [j->source retain];
    FO.pretty_on = 1;
    [FO.tv setEditable:0];
    [FO.tv setTextContainerInset:(fo_inset){16,14,32,14}];
    [FO.tv setAttributedText:result];
    [result release];
    [FO.tv scrollRangeToVisible:(fo_range){0,0}];
    md_buttons();
  } else if (FO.open && FO.tv) {
    [FO.tv setEditable:FO.original_text != 0];
    md_buttons();
    [[FO.root_vc navigationItem] setPrompt:L("Preview limit · Source","超出预览上限 · 源码")];
  }
  [j->source release]; fo_md_free(&j->doc); free(j);
}
static void md_bg(void *x) {
  struct md_job *j = x;
  id pool = [C(NSAutoreleasePool) new];
  id data = [j->source dataUsingEncoding:4];
  j->ok = data && fo_md_parse([data length] ? [data bytes] : "", [data length], &j->doc);
  [pool release];
  dispatch_async_f(dispatch_get_main_queue(),j,md_done);
}
static void md_render(void) {
  struct md_job *j = calloc(1,sizeof *j);
  if (!j) return;
  md_cursor = [FO.tv selectedRange];
  j->source = [[FO.tv text] copy];
  [FO.tv resignFirstResponder]; [FO.tv setEditable:0];
  fo_set_busy(1);
  dispatch_async_f(dispatch_get_global_queue(0,0),j,md_bg);
}
