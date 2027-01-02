// Every icon is drawn with vectors on a 32 x 32 grid, so it stays sharp at any DPI - by TjLaZer 2026
#include "gui.h"
using namespace Gdiplus;
namespace {
struct P {
    Graphics& g; bool on;
    Color c(unsigned rgb) const {
        if (on) return Color(255, rgb >> 16, rgb >> 8 & 255, rgb & 255);
        int v = ((rgb >> 16) * 30 + (rgb >> 8 & 255) * 59 + (rgb & 255) * 11) / 100; v = 175 + v * 60 / 255; return Color(255, v, v, v);
    }
    void rect(float x, float y, float w, float h, unsigned f) { SolidBrush b(c(f)); g.FillRectangle(&b, x, y, w, h); }
    void round(float x, float y, float w, float h, float r, unsigned f, unsigned o = 0xFFFFFFFF, float t = 1.4f) {
        GraphicsPath p; p.AddArc(x, y, r * 2, r * 2, 180, 90); p.AddArc(x + w - r * 2, y, r * 2, r * 2, 270, 90); p.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0, 90); p.AddArc(x, y + h - r * 2, r * 2, r * 2, 90, 90); p.CloseFigure();
        SolidBrush b(c(f)); g.FillPath(&b, &p); if (o != 0xFFFFFFFF) { Pen q(c(o), t); g.DrawPath(&q, &p); }
    }
    void poly(std::initializer_list<PointF> l, unsigned f, unsigned o = 0xFFFFFFFF, float t = 1.4f) { SolidBrush b(c(f)); g.FillPolygon(&b, l.begin(), (int)l.size()); if (o != 0xFFFFFFFF) { Pen q(c(o), t); q.SetLineJoin(LineJoinRound); g.DrawPolygon(&q, l.begin(), (int)l.size()); } }
    void line(std::initializer_list<PointF> l, unsigned o, float t) { Pen q(c(o), t); q.SetLineJoin(LineJoinRound); q.SetStartCap(LineCapRound); q.SetEndCap(LineCapRound); g.DrawLines(&q, l.begin(), (int)l.size()); }
    void oval(float x, float y, float w, float h, unsigned f, unsigned o = 0xFFFFFFFF, float t = 1.4f) { SolidBrush b(c(f)); g.FillEllipse(&b, x, y, w, h); if (o != 0xFFFFFFFF) { Pen q(c(o), t); g.DrawEllipse(&q, x, y, w, h); } }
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
void drawArt(Graphics& g, Art a, float x, float y, float size, bool on) {
    GraphicsState st = g.Save(); g.SetSmoothingMode(SmoothingModeAntiAlias); g.TranslateTransform(x, y); g.ScaleTransform(size / 32, size / 32); P p{ g, on };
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
    case A_VIEW: { GraphicsPath q; q.AddBezier(2.f, 16.f, 8.f, 5.f, 24.f, 5.f, 30.f, 16.f); q.AddBezier(30.f, 16.f, 24.f, 27.f, 8.f, 27.f, 2.f, 16.f); SolidBrush b(p.c(0xFFFFFF)); g.FillPath(&b, &q); Pen k(p.c(0x34495E), 1.8f); g.DrawPath(&k, &q); p.oval(10, 10, 12, 12, 0x2F9FD0, 0x1B6385); p.oval(13.5f, 13.5f, 5, 5, 0x16222C); p.oval(17, 12, 2.6f, 2.6f, 0xFFFFFF); break; }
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
    g.Restore(st);
}
Art artFor(Kind k) { static const Art t[] = { A_UP, A_FOLDER, A_FILEPROG, A_FILEPIC, A_FILETEXT, A_FILESOUND, A_FILEARC, A_FILEDATA }; return k == K_FOLDER ? A_OPEN : t[k]; }
