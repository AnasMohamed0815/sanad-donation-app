// Draw.h - shared GDI+ drawing helpers. All rectangles are given LEFT-TO-RIGHT and mirrored automatically for Arabic.
#pragma once
#include "Common.h"
#include "Theme.h"

class Painter {
public:
    float scale = 1.f, width = 0.f;
    bool rtl = false;

    float S(float v) const { return v * scale; }
    Gdiplus::RectF M(Gdiplus::RectF r) const { if (rtl) r.X = width - r.X - r.Width; return r; }

    static void RRPath(Gdiplus::GraphicsPath& p, Gdiplus::RectF r, float rad) {
        float d = std::min(rad * 2.f, std::min(r.Width, r.Height));
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
        p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
        p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
    }
    void FillRR(Gdiplus::Graphics& g, Gdiplus::RectF r, float rad, const Gdiplus::Color& c) const {
        Gdiplus::GraphicsPath p; RRPath(p, M(r), rad); Gdiplus::SolidBrush b(c); g.FillPath(&b, &p);
    }
    void StrokeRR(Gdiplus::Graphics& g, Gdiplus::RectF r, float rad, const Gdiplus::Color& c, float w = 1.f) const {
        Gdiplus::GraphicsPath p; RRPath(p, M(r), rad); Gdiplus::Pen pen(c, w); g.DrawPath(&pen, &p);
    }
    void ShadowRR(Gdiplus::Graphics& g, Gdiplus::RectF r, float rad) const {
        for (int i = 1; i <= 4; ++i) {
            float e = S(2.f) * i;
            FillRR(g, Gdiplus::RectF(r.X - e, r.Y - e + S(4), r.Width + 2 * e, r.Height + 2 * e), rad + e, Theme::Shadow());
        }
    }
    void Circle(Gdiplus::Graphics& g, Gdiplus::RectF r, const Gdiplus::Color& c) const {
        Gdiplus::SolidBrush b(c); g.FillEllipse(&b, M(r));
    }
    // align: 0 leading, 1 centre, 2 trailing
    void Txt(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, const Gdiplus::Color& c,
        Gdiplus::RectF r, int align = 0, bool wrap = false) const {
        Gdiplus::StringFormat sf;
        sf.SetAlignment(align == 0 ? Gdiplus::StringAlignmentNear : align == 1 ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentFar);
        sf.SetLineAlignment(wrap ? Gdiplus::StringAlignmentNear : Gdiplus::StringAlignmentCenter);
        int fl = 0;
        if (rtl) fl |= Gdiplus::StringFormatFlagsDirectionRightToLeft;
        if (!wrap) fl |= Gdiplus::StringFormatFlagsNoWrap;
        sf.SetFormatFlags(fl);
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        Gdiplus::SolidBrush b(c);
        g.DrawString(s.c_str(), -1, &f, M(r), &sf, &b);
    }
    void Icon(Gdiplus::Graphics& g, const wchar_t* glyph, const Gdiplus::Font& f, const Gdiplus::Color& c, Gdiplus::RectF r) const {
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsNoClip);
        Gdiplus::SolidBrush b(c);
        g.DrawString(glyph, -1, &f, M(r), &sf, &b);
    }
    // "object-fit: cover" - dest must already be mirrored (absolute coordinates)
    static void DrawCover(Gdiplus::Graphics& g, Gdiplus::Bitmap* b, Gdiplus::RectF dest) {
        float iw = (float)b->GetWidth(), ih = (float)b->GetHeight();
        float sc = std::max(dest.Width / iw, dest.Height / ih);
        float sw = dest.Width / sc, sh = dest.Height / sc;
        g.DrawImage(b, dest, (iw - sw) / 2, (ih - sh) / 2, sw, sh, Gdiplus::UnitPixel);
    }
};