// The windows of ../src/hostui.h on the Mac - by TjLaZer 2026
#include "hostui.h"
#include <algorithm>
#include <cmath>
@interface Pix : NSView { @public int pw, ph; Px32* px; Ui::Fn2* click; } @end
@implementation Pix
- (id)initWithFrame:(NSRect)r { self = [super initWithFrame:r]; pw = ph = 0; px = new Px32; click = nullptr; return self; }
- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return YES; }
- (void)drawRect:(NSRect)r {
    if (px->empty()) return; NSBitmapImageRep* rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:pw pixelsHigh:ph bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:pw * 4 bitsPerPixel:32] autorelease]; if (!rep) return;
    unsigned char* d = [rep bitmapData]; for (uint32_t c : *px) { *d++ = c >> 16; *d++ = c >> 8; *d++ = c; *d++ = 255; } NSSize z = NSMakeSize(pw, ph); [rep setSize:z]; NSImage* im = [[[NSImage alloc] initWithSize:z] autorelease]; [im addRepresentation:rep]; NSRect b = [self bounds];
    bool whole = std::fmod(b.size.width, pw) == 0; [[NSGraphicsContext currentContext] setImageInterpolation:(NSImageInterpolation)(whole ? 1 : 3)]; [im drawInRect:b fromRect:NSMakeRect(0, 0, pw, ph) operation:(NSCompositingOperation)2 fraction:1 respectFlipped:YES hints:nil];
}
- (void)mouseDown:(NSEvent*)e { if (!click || !*click || !pw) return; NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; NSRect b = [self bounds]; Ui::Fn2 f = *click; f(std::clamp((int)(p.x * pw / b.size.width), 0, pw - 1), std::clamp((int)(p.y * ph / b.size.height), 0, ph - 1)); }
@end
// a plain list; lines can be dragged to another place
static const double ROW = 18;
@interface Lines : NSView { @public Ui::Strs* s; std::vector<char>* on; int cur, from; bool many, moving; Ui::Fn *changed, *opened; Ui::Fn2* moved; } - (void)choose:(int)i; @end
@implementation Lines
- (id)initWithFrame:(NSRect)r { self = [super initWithFrame:r]; s = new Ui::Strs; on = new std::vector<char>; cur = from = -1; many = moving = false; changed = opened = nullptr; moved = nullptr; return self; }
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)becomeFirstResponder { [self setNeedsDisplay:YES]; return YES; }
- (BOOL)resignFirstResponder { [self setNeedsDisplay:YES]; return YES; }
- (void)choose:(int)i { cur = i < (int)s->size() ? i : (int)s->size() - 1; on->assign(s->size(), 0); if (cur >= 0) { (*on)[cur] = 1; [self scrollRectToVisible:NSMakeRect(0, cur * ROW, 1, ROW)]; } [self setNeedsDisplay:YES]; }
- (void)drawRect:(NSRect)r {
    NSRect v = [self visibleRect]; NSRectClip(v); [[NSColor textBackgroundColor] set]; NSRectFill(v); bool f = [[self window] firstResponder] == self; NSDictionary *a = attrs(ui(12), [NSColor textColor]), *w = attrs(ui(12), rgb(0xFFFFFF));
    for (int i = std::max(0, (int)(v.origin.y / ROW)); i < (int)s->size() && i * ROW < v.origin.y + v.size.height; i++) { bool k = (*on)[i]; if (k) { [rgb(f ? 0x2F6FC4 : 0x7A8896) set]; NSRectFill(NSMakeRect(0, i * ROW, [self bounds].size.width, ROW)); } const std::string& t = (*s)[i]; size_t p = t.find('\t'); if (p != std::string::npos) [ns(t.substr(0, p)) drawAtPoint:NSMakePoint(6, i * ROW + 1) withAttributes:k ? w : a]; [ns(p == std::string::npos ? t : t.substr(p + 1)) drawAtPoint:NSMakePoint(p == std::string::npos ? 6 : 26, i * ROW + 1) withAttributes:k ? w : a]; }
}
- (int)rowAt:(NSEvent*)e { NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; int i = (int)std::floor(p.y / ROW); return i < 0 ? 0 : i; }
- (void)mouseDown:(NSEvent*)e {
    [[self window] makeFirstResponder:self]; int i = [self rowAt:e]; if (i >= (int)s->size()) return;
    if (many && [e modifierFlags] & NSEventModifierFlagCommand) { (*on)[i] = !(*on)[i]; cur = i; [self setNeedsDisplay:YES]; } else if (many && [e modifierFlags] & NSEventModifierFlagShift && cur >= 0) { for (int k = 0; k < (int)s->size(); k++) (*on)[k] = k >= std::min(i, cur) && k <= std::max(i, cur); [self setNeedsDisplay:YES]; } else [self choose:i];
    from = i; moving = false; if (changed && *changed) (*changed)(); if ([e clickCount] == 2 && opened && *opened) { Ui::Fn f = *opened; f(); }
}
- (void)mouseDragged:(NSEvent*)e { if (!moved || !*moved || from < 0) return; int i = std::min([self rowAt:e], (int)s->size() - 1); if (i != cur) moving = true, [self choose:i]; }        // the chosen line shows where it will go
- (void)mouseUp:(NSEvent*)e { int a = from, b = cur; from = -1; if (!moving) return; moving = false; if (a >= 0 && b >= 0 && a != b) { Ui::Fn2 f = *moved; f(a, b); } else if (changed && *changed) (*changed)(); }
- (void)keyDown:(NSEvent*)e { NSString* t = [e charactersIgnoringModifiers]; unichar c = [t length] ? [t characterAtIndex:0] : 0; int i = c == 0xF700 ? cur - 1 : c == 0xF701 ? cur + 1 : -1; if (c == 0xF700 || c == 0xF701) { if (i >= 0 && i < (int)s->size()) { [self choose:i]; if (changed && *changed) (*changed)(); } return; } [super keyDown:e]; }
@end

namespace {
struct Ctl2 { NSView* v = nil; id w = nil; int kind = 0, page = -1; Ui::Fn f; std::string last; };       // v: what is shown or hidden, w: what has the value. kind as in winui.cpp
struct MacUi : Ui {
    Dlg d; std::vector<Ctl2> c; int shown = 0; NSButton* dummy = nil;
    MacUi(const std::string& t, int w, int h) : d(t, w, h) { delete d.f->onClose; d.f->onClose = new Fn([this] { if (closing) closing(); else d.end(0); }); d.f->onText = new Fn([this] { for (size_t i = 0; i < c.size(); i++) if (c[i].kind == 1) { std::string s = text((int)i); if (s != c[i].last) { c[i].last = s; if (c[i].f) { Fn f = c[i].f; f(); } } } }); }
    int add(int kind, NSView* v, id w, Fn f = nullptr) { Ctl2 k; k.kind = kind; k.v = v; k.w = w; k.page = page; k.f = f; if (page >= 0 && page != shown) [v setHidden:YES]; c.push_back(k); return (int)c.size() - 1; }
    int tabs(int x, int y, int w, int, const Strs& n, Fn f) override { NSSegmentedControl* s = [[NSSegmentedControl alloc] initWithFrame:NSMakeRect(x - 2, y - 1, w + 4, 26)]; [s setFont:ui(11)]; [s setSegmentCount:(NSInteger)n.size()]; for (size_t i = 0; i < n.size(); i++) { [s setLabel:ns(n[i]) forSegment:(NSInteger)i]; [s setWidth:(double)(w - 8) / n.size() forSegment:(NSInteger)i]; } [s setSelectedSegment:0]; [s setTarget:d.f]; [s setAction:@selector(fire:)]; [s setTag:d.tagFor(f)]; [d.v addSubview:s]; return add(7, s, s); }
    void show(int p) override { shown = p; for (auto& k : c) if (k.page >= 0) [k.v setHidden:k.page != p]; }
    int label(int x, int y, int w, const std::string& s, int lines) override { NSTextField* t = d.label(x - 2, y - 1, w + 6, lines * 16 + 2, s); [t setFont:ui(12)]; return add(0, t, t); }
    int edit(int x, int y, int w, const std::string& s, int, Fn f) override { NSTextField* t = d.edit(x, y, w, s); [t setFont:ui(12)]; int i = add(1, t, t, f); c[i].last = s; return i; }
    int memo(int x, int y, int w, int h, const std::string& s, int, Fn f) override { NSScrollView* sv; NSTextView* t = newText(NSMakeRect(x, y, w, h), &sv, true, true); [sv setBorderType:(NSBorderType)2]; ::setText(t, s); [t setFont:ui(12)]; [t setDelegate:(id)d.f]; [d.v addSubview:sv]; int i = add(1, sv, t, f); c[i].last = s; return i; }
    int combo(int x, int y, int w, const Strs& it, int sel, Fn f) override { NSPopUpButton* p = d.combo(x - 3, y - 1, w + 6, it, sel, f); [p setFont:ui(12)]; return add(2, p, p); }
    int check(int x, int y, int w, const std::string& s, bool on, Fn f) override { NSButton* b = d.check(x, y, w, s, on, f); [b setFont:ui(12)]; return add(3, b, b); }
    int button(int x, int y, int w, const std::string& s, Fn f, bool m) override { NSButton* b = d.button(x - 5, y - 1, w + 10, s, f, m ? "\r" : ""); [b setFont:ui(w < 70 ? 11 : 12)]; return add(4, b, b); }
    int list(int x, int y, int w, int h, bool many, Fn f, Fn open, Fn2 mv) override { NSScrollView* s = [[NSScrollView alloc] initWithFrame:NSMakeRect(x, y, w, h)]; [s setHasVerticalScroller:YES]; [s setAutohidesScrollers:YES]; [s setBorderType:(NSBorderType)2]; [s setDrawsBackground:YES]; [s setBackgroundColor:[NSColor textBackgroundColor]]; NSSize z = [s contentSize]; Lines* l = [[Lines alloc] initWithFrame:NSMakeRect(0, 0, z.width, z.height)]; l->many = many; l->changed = new Fn(f); l->opened = new Fn(open); l->moved = new Fn2(mv); [s setDocumentView:l]; [d.v addSubview:s]; return add(5, s, l); }
    int slider(int x, int y, int w, int lo, int hi, int val, Fn f) override { NSSlider* s = d.slider(x, y, w, f); [s setMinValue:lo]; [s setMaxValue:hi]; [s setDoubleValue:val]; return add(8, s, s); }
    int canvas(int x, int y, int w, int h, Fn2 f) override { Pix* p = [[Pix alloc] initWithFrame:NSMakeRect(x, y, w, h)]; p->click = new Fn2(f); [d.v addSubview:p]; return add(6, p, p); }
    void items(int i, const Strs& s, int sel) override { if (c[i].kind == 2) { [c[i].w removeAllItems]; for (auto& t : s) [c[i].w addItemWithTitle:ns(t)]; [c[i].w selectItemAtIndex:sel]; return; } Lines* l = c[i].w; *l->s = s; NSSize z = [(NSScrollView*)c[i].v contentSize]; [l setFrameSize:NSMakeSize(z.width, std::max<double>(z.height, s.size() * ROW))]; [l choose:sel]; }
    std::vector<int> sels(int i) override { Lines* l = c[i].w; std::vector<int> r; for (size_t k = 0; k < l->on->size(); k++) if ((*l->on)[k]) r.push_back((int)k); return r; }
    std::string text(int i) override { return us([c[i].w isKindOfClass:[NSTextView class]] ? [(NSText*)c[i].w string] : [(NSControl*)c[i].w stringValue]); }
    void setText(int i, const std::string& s) override { if (text(i) == s) return; c[i].last = s; if ([c[i].w isKindOfClass:[NSTextView class]]) ::setText(c[i].w, s); else [(NSControl*)c[i].w setStringValue:ns(s)]; }
    int sel(int i) override { id w = c[i].w; switch (c[i].kind) { case 2: return (int)[(NSPopUpButton*)w indexOfSelectedItem]; case 3: return [(NSButton*)w state] == 1; case 7: return (int)[(NSSegmentedControl*)w selectedSegment]; case 8: return (int)std::lround([(NSSlider*)w doubleValue]); } return ((Lines*)w)->cur; }
    void setSel(int i, int n) override { id w = c[i].w; switch (c[i].kind) { case 2: [(NSPopUpButton*)w selectItemAtIndex:n]; break; case 3: [(NSButton*)w setState:n]; break; case 7: [(NSSegmentedControl*)w setSelectedSegment:n]; break; case 8: [(NSSlider*)w setDoubleValue:n]; break; default: [(Lines*)w choose:n]; } }
    void enable(int i, bool on) override { [(NSControl*)c[i].w setEnabled:on]; }
    void paint(int i, int w, int h, const std::vector<uint32_t>& px) override { Pix* p = c[i].w; p->pw = w; p->ph = h; *p->px = px; [p setNeedsDisplay:YES]; }
    void every(int ms, Fn f) override { d.v->step = ms / 1000.; [d.v every:f]; }
    int run(int focus) override { NSView* v = focus >= 0 ? (NSView*)c[focus].w : nil; int r = d.run(v); delete d.v->tick; d.v->tick = nullptr; return r; } void end(int r) override { d.end(r); }
    ~MacUi() { for (auto& k : c) { if (k.kind == 5) { Lines* l = k.w; delete l->changed; delete l->opened; delete l->moved; l->changed = l->opened = nullptr; l->moved = nullptr; } if (k.kind == 6) { Pix* p = k.w; delete p->click; p->click = nullptr; } if (k.kind == 1 && [k.w isKindOfClass:[NSTextView class]]) [(NSTextView*)k.w setDelegate:nil]; } }
};
}
std::unique_ptr<Ui> macUi(const std::string& t, int w, int h) { return std::make_unique<MacUi>(t, w, h); }
