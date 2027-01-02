// Toolbar and file icons for the Mac, drawn with vectors on a 32 x 32 grid - by TjLaZer 2026
// The drawing steps are the same as in the Windows version (src/art.cpp).
#include "mac.h"
namespace {
struct PointF { double x, y; }; const unsigned NONE = 0xFFFFFFFF;
struct P {
    bool on;
    NSColor* c(unsigned v) const { double r = (v >> 16 & 255) / 255., g = (v >> 8 & 255) / 255., b = (v & 255) / 255.; if (!on) { r = g = b = .69 + (r * .3 + g * .59 + b * .11) * .23; return [NSColor colorWithCalibratedRed:r green:g blue:b alpha:.55]; } return [NSColor colorWithCalibratedRed:r green:g blue:b alpha:1]; }
    void paint(NSBezierPath* p, unsigned f, unsigned o, float t) { if (f != NONE) { [c(f) set]; [p fill]; } if (o != NONE) { [c(o) set]; [p setLineWidth:t]; [p setLineJoinStyle:NSLineJoinStyleRound]; [p stroke]; } }
    void rect(float x, float y, float w, float h, unsigned f) { NSBezierPath* p = [NSBezierPath bezierPath]; [p appendBezierPathWithRect:NSMakeRect(x, y, w, h)]; paint(p, f, NONE, 0); }
    void round(float x, float y, float w, float h, float r, unsigned f, unsigned o = NONE, float t = 1.4f) {
        double k = r * .4477; NSBezierPath* p = [NSBezierPath bezierPath]; [p moveToPoint:NSMakePoint(x + r, y)]; [p lineToPoint:NSMakePoint(x + w - r, y)]; [p curveToPoint:NSMakePoint(x + w, y + r) controlPoint1:NSMakePoint(x + w - k, y) controlPoint2:NSMakePoint(x + w, y + k)]; [p lineToPoint:NSMakePoint(x + w, y + h - r)]; [p curveToPoint:NSMakePoint(x + w - r, y + h) controlPoint1:NSMakePoint(x + w, y + h - k) controlPoint2:NSMakePoint(x + w - k, y + h)];
        [p lineToPoint:NSMakePoint(x + r, y + h)]; [p curveToPoint:NSMakePoint(x, y + h - r) controlPoint1:NSMakePoint(x + k, y + h) controlPoint2:NSMakePoint(x, y + h - k)]; [p lineToPoint:NSMakePoint(x, y + r)]; [p curveToPoint:NSMakePoint(x + r, y) controlPoint1:NSMakePoint(x, y + k) controlPoint2:NSMakePoint(x + k, y)]; [p closePath]; paint(p, f, o, t);
    }
    NSBezierPath* path(std::initializer_list<PointF> l) { NSBezierPath* p = [NSBezierPath bezierPath]; bool first = true; for (auto& q : l) { if (first) [p moveToPoint:NSMakePoint(q.x, q.y)]; else [p lineToPoint:NSMakePoint(q.x, q.y)]; first = false; } return p; }
    void poly(std::initializer_list<PointF> l, unsigned f, unsigned o = NONE, float t = 1.4f) { NSBezierPath* p = path(l); [p closePath]; paint(p, f, o, t); }
    void line(std::initializer_list<PointF> l, unsigned o, float t) { NSBezierPath* p = path(l); [p setLineCapStyle:NSLineCapStyleRound]; paint(p, NONE, o, t); }
    void oval(float x, float y, float w, float h, unsigned f, unsigned o = NONE, float t = 1.4f) { NSBezierPath* p = [NSBezierPath bezierPath]; [p appendBezierPathWithOvalInRect:NSMakeRect(x, y, w, h)]; paint(p, f, o, t); }
    void disk(unsigned body, unsigned dark) {
        poly({ {4,4},{25,4},{28,7},{28,28},{4,28} }, body, dark); rect(10, 4.8f, 12, 8, 0xD3D9DE); rect(17, 6, 3, 5.5f, dark);
        rect(8, 16, 16, 11.3f, 0xFFFFFF); rect(8, 16, 16, 3, 0xE27828); rect(10, 21, 12, 1.4f, 0xA9B4BC); rect(10, 24, 9, 1.4f, 0xA9B4BC);
    }
    void page(unsigned o = 0x6B7785) { poly({ {6,3},{20,3},{26,9},{26,29},{6,29} }, 0xFFFFFF, o); poly({ {20,3},{20,9},{26,9} }, 0xD8DEE4, o, 1.1f); }
    void folder(unsigned f = 0xF3BE4A, unsigned o = 0xB07C14) { poly({ {3,8},{12,8},{15,11},{29,11},{29,27},{3,27} }, f, o); rect(4, 14, 24, 1.6f, 0xFFE09A); }
    void badge(unsigned f, const char* kind) {
        oval(17, 17, 14, 14, f, 0xFFFFFF, 1.3f);
        if (*kind == '+') { line({ {24,20.5f},{24,27.5f} }, 0xFFFFFF, 2.2f); line({ {20.5f,24},{27.5f,24} }, 0xFFFFFF, 2.2f); }
    }
};
}
void drawArt(Art a, double x, double y, double size, bool on, bool flip) {
    [NSGraphicsContext saveGraphicsState]; NSAffineTransform* t = [NSAffineTransform transform]; if (flip) { [t translateXBy:x yBy:y]; [t scaleBy:size / 32]; } else { [t translateXBy:x yBy:y + size]; [t scaleXBy:size / 32 yBy:-size / 32]; } [t concat]; P p{ on };
    switch (a) {
    case A_NEW: p.disk(0x26A06C, 0x145C3E); p.badge(0xD9452F, "+"); break;
    case A_DISK: p.disk(0x26A06C, 0x145C3E); break;
    case A_OPEN: p.folder(); p.poly({ {7,16},{31,16},{27,27},{3,27} }, 0xFFD36B, 0xB07C14); break;
    case A_SAVE: p.disk(0x2F74C0, 0x184679); break;
    case A_ADD: p.page(); p.line({ {16,12},{16,24} }, 0x1F9D55, 4); p.line({ {10.5f,18.5f},{16,24},{21.5f,18.5f} }, 0x1F9D55, 4); break;
    case A_EXTRACT: p.page(); p.line({ {16,14},{16,25} }, 0xE27828, 4); p.line({ {10.5f,19.5f},{16,14},{21.5f,19.5f} }, 0xE27828, 4); break;
    case A_ADDDIR: p.folder(); p.line({ {16,12},{16,24} }, 0x1F9D55, 4); p.line({ {10.5f,18.5f},{16,24},{21.5f,18.5f} }, 0x1F9D55, 4); break;
    case A_FOLDER: p.folder(); p.badge(0x1F9D55, "+"); break;
    case A_DELETE: p.poly({ {8,11},{24,11},{22.5f,29},{9.5f,29} }, 0xD9452F, 0x8E2415); p.round(6, 7, 20, 4, 1, 0xE8705E, 0x8E2415); p.round(12.5f, 3.6f, 7, 3.4f, 1, 0xE8705E, 0x8E2415); for (float i : { 12.5f, 16.f, 19.5f }) p.line({ {i,15},{i,25} }, 0xFFD9D3, 1.5f); break;
    case A_VIEW: { NSBezierPath* q = [NSBezierPath bezierPath]; [q moveToPoint:NSMakePoint(2, 16)]; [q curveToPoint:NSMakePoint(30, 16) controlPoint1:NSMakePoint(8, 5) controlPoint2:NSMakePoint(24, 5)]; [q curveToPoint:NSMakePoint(2, 16) controlPoint1:NSMakePoint(24, 27) controlPoint2:NSMakePoint(8, 27)]; [q closePath]; p.paint(q, 0xFFFFFF, 0x34495E, 1.8f); p.oval(10, 10, 12, 12, 0x2F9FD0, 0x1B6385); p.oval(13.5f, 13.5f, 5, 5, 0x16222C); p.oval(17, 12, 2.6f, 2.6f, 0xFFFFFF); break; }
    case A_EDIT: p.page(); p.rect(9, 12, 10, 1.6f, 0xA9B4BC); p.rect(9, 16, 8, 1.6f, 0xA9B4BC); p.poly({ {27,10},{31,14},{18,27},{12.5f,28.5f},{14,23} }, 0xF2C230, 0x7A5A08); p.poly({ {14,23},{18,27},{12.5f,28.5f} }, 0xF6DDB8, 0x7A5A08, 1); p.poly({ {27,10},{31,14},{28.5f,16.5f},{24.5f,12.5f} }, 0xE8705E, 0x7A5A08, 1); break;
    case A_UNPACK: p.poly({ {4,14},{16,18},{16,30},{4,26} }, 0xC98B4B, 0x7C4E1E); p.poly({ {28,14},{16,18},{16,30},{28,26} }, 0xE0A868, 0x7C4E1E); p.poly({ {4,14},{16,18},{13,21},{1,17} }, 0xEFC48E, 0x7C4E1E); p.poly({ {28,14},{16,18},{19,21},{31,17} }, 0xEFC48E, 0x7C4E1E); p.line({ {16,13},{16,3.5f} }, 0x1F9D55, 3.4f); p.line({ {11,8},{16,3.2f},{21,8} }, 0x1F9D55, 3.4f); break;
    case A_PICTURE: case A_FILEPIC: p.round(3, 5, 26, 22, 2, 0xFFFFFF, 0x6B7785); p.rect(5.5f, 7.5f, 21, 17, 0x8FD3F0); p.oval(19, 9, 5, 5, 0xFFD23F); p.poly({ {5.5f,24.5f},{12,14},{17,20},{20.5f,16.5f},{26.5f,24.5f} }, 0x2E9E5B); if (a == A_PICTURE) p.badge(0x8A4FC8, "+"); break;
    case A_BOOT: p.disk(0x8A4FC8, 0x4F2A78); p.poly({ {25,14},{17,24},{22,24},{19.5f,31},{29,21},{23.5f,21} }, 0xFFD23F, 0x7A5A08, 1.2f); break;
    case A_FLOPPY: p.round(2, 9, 28, 16, 2, 0x2A9D9A, 0x14605E); p.rect(6, 14, 20, 2.4f, 0x0E3F3D); p.round(12, 12, 8, 6.4f, 1, 0xE8F4F3, 0x14605E); p.rect(6, 20.5f, 4, 2, 0xFFD23F); p.rect(21, 20, 5, 3, 0x14605E); break;
    case A_MENU: p.round(2, 4, 28, 24, 2, 0xD8D8CE, 0x77776B); p.rect(5, 7, 22, 18, 0x1B2F7A); p.rect(10, 8.6f, 12, 2.6f, 0xFFD23F); p.rect(6, 13, 20, 3.8f, 0x7DBBFF); p.rect(9, 14.1f, 12, 1.6f, 0x1B2F7A); p.rect(9, 18.4f, 12, 1.6f, 0x9CCBFF); p.rect(9, 21.6f, 9, 1.6f, 0x9CCBFF); break;
    case A_CHECK: p.disk(0x6B8796, 0x3A4E59); p.line({ {14,23},{19.5f,28.5f},{30,15} }, 0xFFFFFF, 6.5f); p.line({ {14,23},{19.5f,28.5f},{30,15} }, 0x1F9D55, 4); break;
    case A_TEST: p.round(2, 4, 28, 20, 2, 0xD8D8CE, 0x77776B); p.rect(5, 7, 22, 14, 0x1E7A4C); p.poly({ {12.5f,9},{12.5f,19},{21,14} }, 0xFFFFFF); p.poly({ {5,25},{27,25},{30,30},{2,30} }, 0xC4C4B8, 0x77776B); break;
    case A_FILEPROG: p.round(3, 5, 26, 22, 2, 0xFFFFFF, 0x3B6EA5); p.rect(4, 6, 24, 5, 0x3B6EA5); p.line({ {8,15},{12,18.5f},{8,22} }, 0x1F9D55, 2.6f); p.line({ {15,22.5f},{22,22.5f} }, 0x1F9D55, 2.6f); break;
    case A_FILETEXT: p.page(); for (float i : { 12.f, 16.f, 20.f, 24.f }) p.rect(10, i, i == 24 ? 8 : 12, 1.8f, 0x4A7BB5); break;
    case A_FILESOUND: p.page(); p.line({ {13,23},{13,12},{21,10},{21,21} }, 0x8A4FC8, 2); p.oval(8.5f, 21, 5, 4, 0x8A4FC8); p.oval(16.5f, 19, 5, 4, 0x8A4FC8); break;
    case A_FILEARC: p.round(4, 7, 24, 20, 1.5f, 0xE0A868, 0x7C4E1E); p.rect(4.7f, 12, 22.6f, 2, 0x7C4E1E); p.rect(13, 10, 6, 7, 0xFFF1DA); break;
    case A_FILEDATA: p.page(); for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) p.rect(9.5f + k * 5, 13.f + r * 5, 3, 3, (r + k) & 1 ? 0x9AA7B3 : 0x5F6D7A); break;
    case A_UP: p.line({ {16,26},{16,8} }, 0x2F74C0, 4); p.line({ {8,15},{16,7},{24,15} }, 0x2F74C0, 4); break;
    }
    [NSGraphicsContext restoreGraphicsState];
}
Art artFor(Kind k) { static const Art t[] = { A_UP, A_FOLDER, A_FILEPROG, A_FILEPIC, A_FILETEXT, A_FILESOUND, A_FILEARC, A_FILEDATA }; return k == K_FOLDER ? A_OPEN : t[k]; }
