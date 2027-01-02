// Small Cocoa helpers: strings, alerts, dialogs built from code, text and hex views - by TjLaZer 2026
#pragma once
#include "mac.h"
typedef std::function<void()> Fn;
NSString* ns(const std::string& utf8);
std::string us(NSString* s);
std::string stU(const std::string& st);             // Atari characters to UTF-8
std::string uSt(const std::string& utf8);           // and back; Mac file names are composed first
std::string commas(unsigned long v);
NSFont* mono(double size); NSFont* ui(double size, bool bold = false);
NSDictionary* attrs(NSFont* f, NSColor* c, int align = 0 /* 0 left 1 centre 2 right */);
NSColor* rgb(unsigned v, double a = 1);
int alertBox(const std::string& msg, std::vector<std::string> buttons);     // index of the button; text after a blank line is small print
void errorBox(const std::string& msg);
void put(NSPasteboard* pb, const std::vector<std::string>& files);
std::vector<std::string> dropped(NSPasteboard* pb);
bool openFiles(const std::string& title, std::vector<std::string>& out, bool multi, bool folders, bool files = true, std::vector<std::string> types = {});
std::string saveFile(const std::string& title, const std::string& name, const std::string& ext);        // empty if cancelled

NSArray* dropTypes();       // files, and pictures dragged out of a browser
@interface Flip : NSView { @public Fn* onLayout; std::function<Fn(NSPasteboard*)>* onBoard; Fn* wait; Fn* tick; double step; /* seconds, 0: 0.1 */ } - (void)later:(Fn)f; - (void)every:(Fn)f; @end          // top-left origin
@interface Fire : NSObject { @public std::vector<Fn>* fns; Fn* onText; Fn* onClose; } - (void)fire:(id)s; @end
@interface PicView : NSView { @public Pic* pic; bool whole; Fn* onClick; } - (void)setPic:(const Pic&)p; @end
@interface HexView : NSView { @public Bytes* d; Bytes* orig; long cur; bool ascii, low, ro; double cw, ch; NSFont* font; Fn* moved; } - (void)setBytes:(const Bytes&)b; - (void)go:(long)p; @end
HexView* newHex(NSRect r, NSScrollView** scroll);
NSTextView* newText(NSRect r, NSScrollView** scroll, bool editable, bool wrap);
void setText(NSTextView* t, const std::string& utf8);
void drawPic(const Pic& p, NSRect r, NSWindow* w, bool whole);

// a window laid out in code, measured from the top left
struct Dlg {
    NSPanel* win; Flip* v; Fire* f; double W, H; int result = 0; bool closed = false;
    Dlg(const std::string& title, double w, double h, bool resizable = false); ~Dlg();
    NSTextField* label(double x, double y, double w, double h, const std::string& s, bool small = false);
    NSTextField* edit(double x, double y, double w, const std::string& s, Fn onReturn = nullptr);
    NSPopUpButton* combo(double x, double y, double w, const std::vector<std::string>& items, int sel, Fn fn = nullptr);
    NSButton* check(double x, double y, double w, const std::string& s, bool on, Fn fn = nullptr);
    std::vector<NSButton*> radios(double x, double y, double w, double gap, const std::vector<std::string>& items, int sel);
    NSButton* button(double x, double y, double w, const std::string& s, Fn fn, const char* key = "");
    NSButton* ok(const std::string& s = "OK", Fn fn = nullptr); NSButton* cancel(const std::string& s = "Cancel");
    NSSlider* slider(double x, double y, double w, Fn fn);
    int tagFor(Fn fn); void end(int r); int run(NSView* focus = nullptr);
};
int radioSel(const std::vector<NSButton*>& r);
