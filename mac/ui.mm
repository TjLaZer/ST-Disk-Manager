#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#ifndef GNUSTEP
#include <stdlib.h>
// macOS 10.13 and 10.14 have no aligned_alloc, which the C++ library refers to
extern "C" __attribute__((visibility("hidden"), used)) void* aligned_alloc(size_t a, size_t n) { void* p = nullptr; return posix_memalign(&p, a < sizeof(void*) ? sizeof(void*) : a, n) ? nullptr : p; }
#endif
NSString* ns(const std::string& s) { NSString* r = [[[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding] autorelease]; return r ? r : (NSString*)@"?"; }
std::string us(NSString* s) { const char* c = s ? [s UTF8String] : nullptr; return c ? c : ""; }
static void addUtf8(std::string& r, char32_t c) { if (c < 0x80) r += (char)c; else if (c < 0x800) { r += (char)(0xC0 | c >> 6); r += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { r += (char)(0xE0 | c >> 12); r += (char)(0x80 | (c >> 6 & 63)); r += (char)(0x80 | (c & 63)); } else { r += (char)(0xF0 | c >> 18); r += (char)(0x80 | (c >> 12 & 63)); r += (char)(0x80 | (c >> 6 & 63)); r += (char)(0x80 | (c & 63)); } }
std::string stU(const std::string& s) { std::string r; for (char32_t c : stToUnicode(s)) addUtf8(r, c); return r; }
std::string uSt(const std::string& in) {
    std::string s = us([ns(in) precomposedStringWithCanonicalMapping]); std::u32string u;
    for (size_t i = 0; i < s.size();) { unsigned char c = s[i++]; int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; char32_t v = n ? c & (0x3F >> n) : c; while (n-- && i < s.size()) v = v << 6 | (s[i++] & 63); u += v; }
    return unicodeToSt(u);
}
std::string commas(unsigned long v) { std::string s = std::to_string(v); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ","); return s; }
NSFont* mono(double z) { NSFont* f = [NSFont fontWithName:@"Menlo" size:z]; if (!f) f = [NSFont fontWithName:@"DejaVuSansMono" size:z]; return f ? f : [NSFont userFixedPitchFontOfSize:z]; }
NSFont* ui(double z, bool b) { return b ? [NSFont boldSystemFontOfSize:z] : [NSFont systemFontOfSize:z]; }
NSDictionary* attrs(NSFont* f, NSColor* c, int al) { NSMutableParagraphStyle* p = [[[NSMutableParagraphStyle alloc] init] autorelease]; [p setAlignment:al == 1 ? NSTextAlignmentCenter : al == 2 ? NSTextAlignmentRight : NSTextAlignmentLeft]; [p setLineBreakMode:NSLineBreakByTruncatingTail]; return [NSDictionary dictionaryWithObjectsAndKeys:f, NSFontAttributeName, c, NSForegroundColorAttributeName, p, NSParagraphStyleAttributeName, nil]; }
NSColor* rgb(unsigned v, double a) { return [NSColor colorWithCalibratedRed:(v >> 16 & 255) / 255. green:(v >> 8 & 255) / 255. blue:(v & 255) / 255. alpha:a]; }
int alertBox(const std::string& m, std::vector<std::string> b) {
    NSAlert* a = [[[NSAlert alloc] init] autorelease]; size_t p = m.find("\n\n"); [a setMessageText:ns(m.substr(0, p))]; [a setInformativeText:ns(p == std::string::npos ? "" : m.substr(p + 2))];
    for (auto& s : b) { NSButton* x = [a addButtonWithTitle:ns(s)]; if (s == "Cancel") [x setKeyEquivalent:@"\033"]; } return (int)([a runModal] - NSAlertFirstButtonReturn);
}
void errorBox(const std::string& m) { alertBox(m, { "OK" }); }
#define FILES @"NSFilenamesPboardType"
void put(NSPasteboard* pb, const std::vector<std::string>& v) { NSMutableArray* a = [NSMutableArray array]; for (auto& s : v) [a addObject:ns(s)]; [pb declareTypes:[NSArray arrayWithObject:FILES] owner:nil]; [pb setPropertyList:a forType:FILES]; }
NSArray* dropTypes() { return [NSArray arrayWithObjects:FILES, @"public.png", @"public.tiff", @"NSTIFFPboardType", @"public.jpeg", nil]; }
std::vector<std::string> dropped(NSPasteboard* pb) { std::vector<std::string> r; id a = [pb propertyListForType:FILES]; if (a && [a isKindOfClass:[NSArray class]]) for (NSUInteger i = 0; i < [a count]; i++) r.push_back(us([a objectAtIndex:i])); return r; }
static NSArray* typeList(const std::vector<std::string>& t) { NSMutableArray* a = [NSMutableArray array]; for (auto& s : t) [a addObject:ns(s)]; return a; }
#ifdef GNUSTEP      // test builds take the next panel answer from a file
static std::string answer() { FILE* f = fopen("/tmp/panel", "r"); if (!f) return ""; char b[1024] = {}; if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); remove("/tmp/panel"); std::string s = b; while (!s.empty() && s.back() == '\n') s.pop_back(); return s; }
#endif
bool openFiles(const std::string& title, std::vector<std::string>& out, bool multi, bool folders, bool files, std::vector<std::string> types) {
#ifdef GNUSTEP
    if (std::string a = answer(); !a.empty()) { out = { a }; return true; }
#endif
    NSOpenPanel* p = [NSOpenPanel openPanel]; [p setMessage:ns(title)]; [p setCanChooseFiles:files]; [p setCanChooseDirectories:folders]; [p setAllowsMultipleSelection:multi]; [p setCanCreateDirectories:folders]; if (folders && !files) [p setPrompt:@"Choose"]; [p setAllowedFileTypes:types.empty() ? nil : typeList(types)];
    if ([p runModal] != NSModalResponseOK) return false; out.clear(); NSArray* u = [p URLs]; for (NSUInteger i = 0; i < [u count]; i++) out.push_back(us([[u objectAtIndex:i] path])); return !out.empty();
}
std::string saveFile(const std::string& title, const std::string& name, const std::string& ext) {
#ifdef GNUSTEP
    if (std::string a = answer(); !a.empty()) return a;
#endif
    NSSavePanel* p = [NSSavePanel savePanel]; [p setMessage:ns(title)]; [p setAccessoryView:nil]; [p setAllowedFileTypes:ext.empty() ? nil : typeList({ ext })]; [p setNameFieldStringValue:ns(name)]; if ([p runModal] != NSModalResponseOK) return ""; return us([[p URL] path]); }

@implementation Flip
- (BOOL)isFlipped { return YES; }
- (NSDragOperation)draggingEntered:(id)i { return onBoard && [[i draggingPasteboard] availableTypeFromArray:dropTypes()] ? NSDragOperationCopy : NSDragOperationNone; }
- (NSDragOperation)draggingUpdated:(id)i { return [self draggingEntered:i]; }
- (BOOL)performDragOperation:(id)i { Fn f = onBoard ? (*onBoard)([i draggingPasteboard]) : nullptr; if (!f) return NO; [self later:f]; return YES; }
- (void)later:(Fn)f { delete wait; wait = new Fn(f); [self performSelector:@selector(now:) withObject:nil afterDelay:0 inModes:[NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, nil]]; }     // the drag has to finish first
- (void)every:(Fn)f { delete tick; tick = new Fn(f); [self again:nil]; }        // ten times a second, also in a modal window
- (void)again:(id)x { if (!tick) return; Fn f = *tick; f(); if (tick) [self performSelector:@selector(again:) withObject:nil afterDelay:step > 0 ? step : 0.1 inModes:[NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, nil]]; }
- (void)now:(id)x { if (!wait) return; Fn f = *wait; delete wait; wait = nullptr; [(id)NSApp activateIgnoringOtherApps:YES]; f(); }
- (void)resizeSubviewsWithOldSize:(NSSize)s { if (onLayout) (*onLayout)(); else [super resizeSubviewsWithOldSize:s]; }
@end
@implementation Fire
- (id)init { self = [super init]; fns = new std::vector<Fn>; onText = onClose = nullptr; return self; }
- (void)fire:(id)s { NSInteger t = [s tag]; if (t >= 0 && t < (NSInteger)fns->size() && (*fns)[t]) { Fn f = (*fns)[t]; f(); } }
- (void)controlTextDidChange:(NSNotification*)n { if (onText) (*onText)(); }
- (void)textDidChange:(NSNotification*)n { if (onText) (*onText)(); }
- (BOOL)textView:(NSTextView*)t doCommandBySelector:(SEL)s { if (s != @selector(cancelOperation:) && s != @selector(complete:)) return NO; if (onClose) (*onClose)(); return YES; }
- (BOOL)windowShouldClose:(id)w { if (onClose) (*onClose)(); return NO; }
@end

// ------------------------------------------------------------ dialogs
@interface Pan : NSPanel @end
@implementation Pan
- (void)cancelOperation:(id)s { [(id)[self delegate] windowShouldClose:self]; }      // Esc closes every window
@end
Dlg::Dlg(const std::string& t, double w, double h, bool rs) : W(w), H(h) {
    win = [[Pan alloc] initWithContentRect:NSMakeRect(0, 0, w, h) styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | (rs ? NSWindowStyleMaskResizable : 0) backing:NSBackingStoreBuffered defer:NO]; [win setReleasedWhenClosed:NO]; [win setTitle:ns(t)];
    v = [[Flip alloc] initWithFrame:NSMakeRect(0, 0, w, h)]; f = [[Fire alloc] init]; f->onClose = new Fn([this] { end(0); }); [win setContentView:v]; [win setDelegate:(id)f]; if (rs) [win setMinSize:NSMakeSize(420, 260)];
}
Dlg::~Dlg() { [win setDelegate:nil]; [win orderOut:nil]; f->fns->clear(); f->onText = f->onClose = nullptr; v->onLayout = nullptr; v->onBoard = nullptr; delete v->wait; v->wait = nullptr; delete v->tick; v->tick = nullptr; [win performSelector:@selector(release) withObject:nil afterDelay:0.5]; }
int Dlg::tagFor(Fn fn) { f->fns->push_back(fn); return (int)f->fns->size() - 1; }
NSTextField* Dlg::label(double x, double y, double w, double h, const std::string& s, bool sm) { NSTextField* t = [[NSTextField alloc] initWithFrame:NSMakeRect(x, y, w, h)]; [t setEditable:NO]; [t setSelectable:NO]; [t setBordered:NO]; [t setBezeled:NO]; [t setDrawsBackground:NO]; [t setFont:ui(sm ? 11 : 13)]; [[t cell] setWraps:YES]; [t setStringValue:ns(s)]; [v addSubview:t]; return t; }
NSTextField* Dlg::edit(double x, double y, double w, const std::string& s, Fn onReturn) { NSTextField* t = [[NSTextField alloc] initWithFrame:NSMakeRect(x, y, w, 22)]; if (onReturn) { [t setTarget:f]; [t setAction:@selector(fire:)]; [t setTag:tagFor(onReturn)]; [[t cell] setSendsActionOnEndEditing:NO]; } [t setFont:ui(13)]; [[t cell] setScrollable:YES]; [t setStringValue:ns(s)]; [t setDelegate:(id)f]; [v addSubview:t]; return t; }
NSPopUpButton* Dlg::combo(double x, double y, double w, const std::vector<std::string>& it, int sel, Fn fn) { NSPopUpButton* p = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(x, y, w, 26) pullsDown:NO]; for (auto& s : it) [p addItemWithTitle:ns(s)]; [p selectItemAtIndex:sel]; [p setTarget:f]; [p setAction:@selector(fire:)]; [p setTag:tagFor(fn)]; [v addSubview:p]; return p; }
NSButton* Dlg::check(double x, double y, double w, const std::string& s, bool on, Fn fn) { NSButton* b = [[NSButton alloc] initWithFrame:NSMakeRect(x, y, w, 20)]; [b setButtonType:(NSButtonType)3]; [b setTitle:ns(s)]; [b setFont:ui(13)]; [b setState:on]; [b setTarget:f]; [b setAction:@selector(fire:)]; [b setTag:tagFor(fn)]; [v addSubview:b]; return b; }
std::vector<NSButton*> Dlg::radios(double x, double y, double w, double gap, const std::vector<std::string>& it, int sel) {
    std::vector<NSButton*> r; for (size_t i = 0; i < it.size(); i++) { NSButton* b = [[NSButton alloc] initWithFrame:NSMakeRect(x, y + i * gap, w, 20)]; [b setButtonType:(NSButtonType)4]; [b setTitle:ns(it[i])]; [b setFont:ui(13)]; [b setState:(int)i == sel]; [v addSubview:b]; r.push_back(b); }
    for (size_t i = 0; i < r.size(); i++) { [r[i] setTarget:f]; [r[i] setAction:@selector(fire:)]; [r[i] setTag:tagFor([r, i] { for (size_t k = 0; k < r.size(); k++) [r[k] setState:k == i]; })]; } return r;
}
int radioSel(const std::vector<NSButton*>& r) { for (size_t i = 0; i < r.size(); i++) if ([r[i] state] == 1) return (int)i; return 0; }
NSButton* Dlg::button(double x, double y, double w, const std::string& s, Fn fn, const char* key) { NSButton* b = [[NSButton alloc] initWithFrame:NSMakeRect(x, y, w, 30)]; [b setButtonType:(NSButtonType)7]; [b setBezelStyle:(NSBezelStyle)1]; [b setTitle:ns(s)]; [b setFont:ui(13)]; [b setTarget:f]; [b setAction:@selector(fire:)]; [b setTag:tagFor(fn)]; if (*key) [b setKeyEquivalent:ns(key)]; [v addSubview:b]; return b; }
NSButton* Dlg::ok(const std::string& s, Fn fn) { return button(W - 122, H - 42, 114, s, fn ? fn : Fn([this] { end(1); }), "\r"); }
NSButton* Dlg::cancel(const std::string& s) { return button(W - 226, H - 42, 104, s, [this] { end(0); }, "\033"); }
NSSlider* Dlg::slider(double x, double y, double w, Fn fn) { NSSlider* s = [[NSSlider alloc] initWithFrame:NSMakeRect(x, y, w, 22)]; [s setMinValue:0]; [s setMaxValue:100]; [s setDoubleValue:50]; [s setContinuous:YES]; [s setTarget:f]; [s setAction:@selector(fire:)]; [s setTag:tagFor(fn)]; [v addSubview:s]; return s; }
void Dlg::end(int r) { if (closed) return; closed = true; result = r; [NSApp stopModalWithCode:r]; [NSApp postEvent:[NSEvent otherEventWithType:(NSEventType)15 location:NSMakePoint(0, 0) modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:YES]; }        // the event wakes the modal loop when nothing was clicked
int Dlg::run(NSView* focus) { [win center]; if (focus) { [win setInitialFirstResponder:focus]; } [win makeKeyAndOrderFront:nil]; if (focus) [win makeFirstResponder:focus]; closed = false; [NSApp runModalForWindow:win]; [win orderOut:nil]; return result; }

// ------------------------------------------------------------ pictures
static std::vector<uint32_t> areaScale(const Pic& p, int w, int h) {      // averaged, so dithered screens keep their real brightness
    std::vector<uint32_t> o((size_t)w * h); struct Sp { int a, b; float fa, fb; };
    auto spans = [](int n, int src) { std::vector<Sp> v(n); double k = (double)src / n; for (int i = 0; i < n; i++) { double q0 = i * k, q1 = std::min<double>(src, (i + 1) * k); int a = std::min(src - 1, (int)q0), b = std::min(src - 1, (int)std::ceil(q1) - 1); b = std::max(a, b); v[i] = { a, b, (float)(std::min<double>(a + 1, q1) - q0), (float)(q1 - b) }; } return v; };
    auto X = spans(w, p.w), Y = spans(h, p.h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { float t[3] = {}, n = 0; for (int y = Y[j].a; y <= Y[j].b; y++) { float fy = y == Y[j].a ? Y[j].fa : y == Y[j].b ? Y[j].fb : 1; for (int x = X[i].a; x <= X[i].b; x++) { float f = fy * (x == X[i].a ? X[i].fa : x == X[i].b ? X[i].fb : 1); uint32_t c = p.rgb[(size_t)y * p.w + x]; t[0] += (c >> 16 & 255) * f; t[1] += (c >> 8 & 255) * f; t[2] += (c & 255) * f; n += f; } } if (n <= 0) n = 1; o[(size_t)j * w + i] = (uint32_t)(t[0] / n + .5f) << 16 | (uint32_t)(t[1] / n + .5f) << 8 | (uint32_t)(t[2] / n + .5f); }
    return o;
}
void drawPic(const Pic& p, NSRect r, NSWindow* win, bool whole) {
    [rgb(0x181A1E) set]; NSRectFill(r); if (!p.ok()) return; double k = [win backingScaleFactor]; if (k < 1) k = 1;
    double pw = p.w * p.ax, ph = p.h * p.ay, s = std::min(r.size.width * k / pw, r.size.height * k / ph); if (whole && s >= 1) s = std::floor(s); int w = std::max(1, (int)(pw * s)), h = std::max(1, (int)(ph * s)); auto px = areaScale(p, w, h);
    NSBitmapImageRep* rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32] autorelease]; if (!rep) return;
    unsigned char* d = [rep bitmapData]; for (size_t i = 0; i < px.size(); i++) { d[i * 4] = px[i] >> 16; d[i * 4 + 1] = px[i] >> 8; d[i * 4 + 2] = px[i]; d[i * 4 + 3] = 255; } NSSize z = NSMakeSize(w / k, h / k); [rep setSize:z];
    NSImage* im = [[[NSImage alloc] initWithSize:z] autorelease]; [im addRepresentation:rep]; double x = std::floor((r.origin.x + (r.size.width - z.width) / 2) * k) / k, y = std::floor((r.origin.y + (r.size.height - z.height) / 2) * k) / k;
    [im drawInRect:NSMakeRect(x, y, z.width, z.height) fromRect:NSMakeRect(0, 0, z.width, z.height) operation:(NSCompositingOperation)2 fraction:1 respectFlipped:YES hints:nil];
}
@implementation PicView
- (id)initWithFrame:(NSRect)r { self = [super initWithFrame:r]; pic = new Pic; whole = false; onClick = nullptr; return self; }
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return onClick != nullptr; }
- (void)setPic:(const Pic&)p { *pic = p; [self setNeedsDisplay:YES]; }
- (void)drawRect:(NSRect)r { drawPic(*pic, [self bounds], [self window], whole); }
- (void)mouseDown:(NSEvent*)e { if (onClick) (*onClick)(); }
- (void)keyDown:(NSEvent*)e { if (onClick) (*onClick)(); }
@end

// ------------------------------------------------------------ text
NSTextView* newText(NSRect r, NSScrollView** sv, bool ed, bool wrap) {
    NSScrollView* s = [[NSScrollView alloc] initWithFrame:r]; [s setHasVerticalScroller:YES]; [s setHasHorizontalScroller:!wrap]; [s setAutohidesScrollers:YES]; [s setBorderType:(NSBorderType)0]; NSSize c = [s contentSize];
    NSTextView* t = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, c.width, c.height)]; [t setRichText:NO]; [t setEditable:ed]; [t setSelectable:YES]; [t setMinSize:NSMakeSize(0, c.height)]; [t setMaxSize:NSMakeSize(1e7, 1e7)]; [t setVerticallyResizable:YES]; [t setHorizontallyResizable:!wrap]; [t setAutoresizingMask:wrap ? NSViewWidthSizable : NSViewWidthSizable | NSViewHeightSizable]; [t setTextContainerInset:NSMakeSize(4, 5)];
    [[t textContainer] setContainerSize:NSMakeSize(wrap ? c.width : 1e7, 1e7)]; [[t textContainer] setWidthTracksTextView:wrap]; [t setFont:mono(12)]; [t setTextColor:[NSColor textColor]]; if (ed) [t setAllowsUndo:YES];
#ifndef GNUSTEP
    [t setAutomaticQuoteSubstitutionEnabled:NO]; [t setAutomaticDashSubstitutionEnabled:NO]; [t setAutomaticTextReplacementEnabled:NO]; [t setAutomaticSpellingCorrectionEnabled:NO]; [t setContinuousSpellCheckingEnabled:NO];
#endif
    [s setDocumentView:t]; *sv = s; return t;
}
void setText(NSTextView* t, const std::string& s) { [t setString:ns(s)]; [t setFont:mono(12)]; [t setTextColor:[NSColor textColor]]; [t setSelectedRange:NSMakeRange(0, 0)]; [t scrollRangeToVisible:NSMakeRange(0, 0)]; }

// ------------------------------------------------------------ hex
HexView* newHex(NSRect r, NSScrollView** sv) { NSScrollView* s = [[NSScrollView alloc] initWithFrame:r]; [s setHasVerticalScroller:YES]; [s setHasHorizontalScroller:YES]; [s setAutohidesScrollers:YES]; [s setBorderType:(NSBorderType)0]; [s setDrawsBackground:YES]; [s setBackgroundColor:[NSColor textBackgroundColor]]; HexView* h = [[HexView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)]; [s setDocumentView:h]; *sv = s; return h; }
@implementation HexView
- (id)initWithFrame:(NSRect)r { self = [super initWithFrame:r]; d = new Bytes; orig = new Bytes; cur = 0; ascii = low = false; ro = true; moved = nullptr; font = [mono(12) retain]; NSSize z = [@"0000000000" sizeWithAttributes:attrs(font, [NSColor textColor])]; cw = z.width / 10; ch = std::ceil(z.height) + 1; return self; }
- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)becomeFirstResponder { [self setNeedsDisplay:YES]; return YES; }
- (BOOL)resignFirstResponder { [self setNeedsDisplay:YES]; return YES; }
- (void)setBytes:(const Bytes&)b { *d = b; *orig = b; cur = 0; low = false; [self setFrameSize:NSMakeSize(cw * 76 + 8, std::max(1.0, (double)((b.size() + 15) / 16)) * ch + 4)]; [self scrollRectToVisible:NSMakeRect(0, 0, 1, 1)]; [self setNeedsDisplay:YES]; }
- (void)go:(long)p { if (d->empty()) return; cur = std::clamp<long>(p, 0, (long)d->size() - 1); low = false; [self scrollRectToVisible:NSMakeRect(0, cur / 16 * ch, 1, ch + 4)]; [self setNeedsDisplay:YES]; if (moved) (*moved)(); }
- (void)mouseDown:(NSEvent*)e { [[self window] makeFirstResponder:self]; NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; int col = (int)((p.x - 4) / cw), hc = col - 8, ac = col - 58, b = -1; long ln = (long)((p.y - 2) / ch); if (hc >= 0 && hc < 49) { if (hc > 24) hc--; b = std::min(15, hc / 3); ascii = false; } else if (ac >= 0 && ac < 16) { b = ac; ascii = true; } if (b >= 0) [self go:ln * 16 + b]; }
- (void)keyDown:(NSEvent*)e {
    NSString* s = [e charactersIgnoringModifiers]; if ([e modifierFlags] & NSEventModifierFlagCommand || ![s length]) { [super keyDown:e]; return; } unichar c = [s characterAtIndex:0]; long pg = std::max(1L, (long)([self visibleRect].size.height / ch) - 1) * 16;
    switch (c) { case 0xF702: [self go:cur - 1]; return; case 0xF703: [self go:cur + 1]; return; case 0xF700: if (cur >= 16) [self go:cur - 16]; return; case 0xF701: if (cur + 16 < (long)d->size()) [self go:cur + 16]; return; case 0xF72C: [self go:cur - pg]; return; case 0xF72D: [self go:cur + pg]; return; case 0xF729: [self go:0]; return; case 0xF72B: [self go:(long)d->size() - 1]; return; case 9: ascii = !ascii; [self setNeedsDisplay:YES]; return; }
    if (c < 32 || c >= 0xF700 || c == 127 || ro || d->empty()) { [super keyDown:e]; return; }
    if (ascii) { std::string t = uSt(us([e characters])); if (!t.empty()) { (*d)[cur] = t[0]; [self go:cur + 1]; } return; }
    int v = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; if (v < 0) { NSBeep(); return; } uint8_t& b = (*d)[cur]; if (low) { b = (b & 0xF0) | v; [self go:cur + 1]; } else { b = (b & 15) | v << 4; low = true; [self setNeedsDisplay:YES]; if (moved) (*moved)(); }
}
- (void)drawRect:(NSRect)dr {
    NSRect vis = [self visibleRect]; NSRectClip(vis); [[NSColor textBackgroundColor] set]; NSRectFill(vis); bool foc = [[self window] firstResponder] == self; NSDictionary *a = attrs(font, [NSColor textColor]); NSColor *dim = [NSColor disabledControlTextColor], *chg = rgb(0xE0452F);
    long l0 = std::max(0L, (long)((vis.origin.y - 2) / ch)), l1 = std::min<long>(((long)d->size() + 15) / 16, (long)((vis.origin.y + vis.size.height) / ch) + 1); static const char* H = "0123456789ABCDEF";
    for (long ln = l0; ln < l1; ln++) {
        double y = 2 + ln * ch; long o = ln * 16; int n = (int)std::min<long>(16, (long)d->size() - o);
        if (!ro && ln && !(ln & 31)) { [[NSColor gridColor] set]; NSRectFill(NSMakeRect(0, y - 1, cw * 76, 1)); }
        if (!ro && cur >= o && cur < o + 16) { int i = (int)(cur - o); [rgb(0x26A06C, !ascii && foc ? .65 : .25) set]; NSRectFill(NSMakeRect(4 + (8 + i * 3 + (i > 7)) * cw - 1, y, cw * 2 + 2, ch)); [rgb(0x26A06C, ascii && foc ? .65 : .25) set]; NSRectFill(NSMakeRect(4 + (58 + i) * cw, y, cw, ch)); }
        std::string s = fmt("%06lX  ", o); std::string as; std::vector<int> ds; for (int i = 0; i < 16; i++) { if (i == 8) s += ' '; if (i < n) { uint8_t b = (*d)[o + i]; s += H[b >> 4]; s += H[b & 15]; s += ' '; as += b < 32 || b == 127 ? '.' : (char)b; } else s += "   "; } s += ' ';
        NSMutableAttributedString* t = [[NSMutableAttributedString alloc] initWithString:ns(s + stU(as)) attributes:a]; [t addAttribute:NSForegroundColorAttributeName value:dim range:NSMakeRange(0, 6)];
        for (int i = 0; i < n; i++) { uint8_t b = (*d)[o + i]; if ((size_t)(o + i) < orig->size() && (*orig)[o + i] != b) { [t addAttribute:NSForegroundColorAttributeName value:chg range:NSMakeRange(8 + i * 3 + (i > 7), 2)]; [t addAttribute:NSForegroundColorAttributeName value:chg range:NSMakeRange(58 + i, 1)]; } else if (!b) [t addAttribute:NSForegroundColorAttributeName value:dim range:NSMakeRange(8 + i * 3 + (i > 7), 2)]; }
        [t drawAtPoint:NSMakePoint(4, y)]; [t release];
    }
}
@end
