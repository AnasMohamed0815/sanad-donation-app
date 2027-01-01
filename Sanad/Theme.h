#pragma once
#include "Common.h"

// Sanad colors. Light and Dark palettes - call Theme::Apply(dark) to switch; every page reads these values at paint time.
//   Teal      accent for TEXT / icons / outlines          Deep / DeepLight   fills that carry WHITE text (buttons, hero, active tab)
//   Card      surfaces (cards, input boxes)               Bg                 page background          Cream   sidebars / panels
//   White     always pure white (text/icons on colored fills)
std::unique_ptr<Gdiplus::Bitmap> LoadLogoFile();      // logo from the exe resource (or the assets folder); nullptr if missing

namespace Theme {
    using Gdiplus::Color;

    inline Color Teal(43, 79, 86), TealLight(66, 112, 120);
    inline Color Deep(43, 79, 86), DeepLight(66, 112, 120);
    inline Color Gold(224, 162, 72), Olive(107, 127, 94), Brown(190, 132, 78);
    inline Color Cream(252, 246, 232), Bg(248, 243, 233), Card(255, 255, 255);
    inline Color Text(36, 58, 64), Muted(125, 134, 132), Border(232, 222, 200), HoverBg(241, 231, 208), Danger(190, 84, 64);
    inline const Color White(255, 255, 255);
    inline bool g_dark = false;

    inline bool IsDark() { return g_dark; }

    inline void Apply(bool dark) {
        g_dark = dark;
        if (!dark) {
            Teal = Color(43, 79, 86);       TealLight = Color(66, 112, 120);
            Deep = Color(43, 79, 86);       DeepLight = Color(66, 112, 120);
            Gold = Color(224, 162, 72);     Olive = Color(107, 127, 94);   Brown = Color(190, 132, 78);
            Cream = Color(252, 246, 232);   Bg = Color(248, 243, 233);     Card = Color(255, 255, 255);
            Text = Color(36, 58, 64);       Muted = Color(125, 134, 132);  Border = Color(232, 222, 200);
            HoverBg = Color(241, 231, 208); Danger = Color(190, 84, 64);
        }
        else {
            Teal = Color(124, 192, 203);    TealLight = Color(150, 208, 217);
            Deep = Color(48, 106, 118);     DeepLight = Color(64, 128, 141);
            Gold = Color(236, 182, 96);     Olive = Color(132, 168, 112);  Brown = Color(208, 152, 102);
            Cream = Color(23, 31, 35);      Bg = Color(15, 21, 24);        Card = Color(29, 39, 44);
            Text = Color(232, 238, 237);    Muted = Color(146, 160, 159);  Border = Color(48, 62, 67);
            HoverBg = Color(40, 54, 60);    Danger = Color(230, 116, 98);
        }
    }

    inline Color Alpha(const Color& c, BYTE a) { return Color(a, c.GetR(), c.GetG(), c.GetB()); }
    inline Color Mix(const Color& a, const Color& b, float t) {
        return Color((BYTE)(a.GetR() + (b.GetR() - a.GetR()) * t),
            (BYTE)(a.GetG() + (b.GetG() - a.GetG()) * t),
            (BYTE)(a.GetB() + (b.GetB() - a.GetB()) * t));
    }
    inline COLORREF Rgb(const Color& c) { return RGB(c.GetR(), c.GetG(), c.GetB()); }
    inline Color Shadow() { return g_dark ? Color(70, 0, 0, 0) : Color(9, 43, 79, 86); }

    // The logo artwork has a cream background. In dark mode it is shown on a rounded cream plate so it never looks like a box.
    inline void DrawLogo(Gdiplus::Graphics& g, Gdiplus::Image* img, Gdiplus::RectF r) {
        if (!img) return;
        if (!g_dark) { g.DrawImage(img, r); return; }
        float rad = r.Width * 0.14f, d = rad * 2;
        Gdiplus::GraphicsPath p;
        p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
        p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90); p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90); p.CloseFigure();
        Gdiplus::SolidBrush b(Color(252, 246, 232));
        g.FillPath(&b, &p);
        Gdiplus::GraphicsState st = g.Save();
        g.SetClip(&p, Gdiplus::CombineModeIntersect);
        g.DrawImage(img, r);
        g.Restore(st);
    }
}
