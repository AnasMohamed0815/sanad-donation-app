#pragma once
#include "Common.h"
#include "AppCore.h"
#include "Supabase.h"

class DashboardPage {
public:
    // Raised when the user clicks something that belongs to another page.
    std::function<void(PageId, const std::wstring& arg)> onNavigate;
    // Raised after the user picks another language.
    std::function<void()> onLanguageChanged;

    static bool Register(HINSTANCE hInst);
    HWND Create(HWND parent, HINSTANCE hInst);
    HWND Hwnd() const { return hwnd_; }
    void ApplyTheme();                           // after Theme::Apply()
    void Reload();                               // re-fetch data from Supabase

private:
    struct Hit { int id; Gdiplus::RectF r; };
    struct TopGeo { Gdiplus::RectF search, lang, bell, avatar; };

    static LRESULT CALLBACK WndProcStatic(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    LRESULT WndProc(HWND, UINT, WPARAM, LPARAM);

    void  BuildFonts();
    void  LayoutEdit();
    void  OnPaint(HDC hdc);
    float DrawContent(Gdiplus::Graphics& g);
    void  DrawTopBar(Gdiplus::Graphics& g);
    void  DrawSidebar(Gdiplus::Graphics& g);
    void  DrawNavItem(Gdiplus::Graphics& g, int i, Gdiplus::RectF r);
    void  DrawDonationCard(Gdiplus::Graphics& g, Gdiplus::RectF r, int idx);
    void  DrawScrollbar(Gdiplus::Graphics& g);
    void  DrawPullIndicator(Gdiplus::Graphics& g);
    void  TriggerPullRefresh();
    TopGeo Top() const;

    // drawing helpers - take LEFT-TO-RIGHT coordinates and mirror them automatically for Arabic
    float S(float v) const { return v * scale_; }
    Gdiplus::RectF M(Gdiplus::RectF r) const;
    void FillRR(Gdiplus::Graphics&, Gdiplus::RectF, float rad, const Gdiplus::Color&);
    void StrokeRR(Gdiplus::Graphics&, Gdiplus::RectF, float rad, const Gdiplus::Color&, float w = 1.f);
    void ShadowRR(Gdiplus::Graphics&, Gdiplus::RectF, float rad);
    void Circle(Gdiplus::Graphics&, Gdiplus::RectF, const Gdiplus::Color&);
    void Txt(Gdiplus::Graphics&, const std::wstring&, const Gdiplus::Font&, const Gdiplus::Color&,
        Gdiplus::RectF, int align = 0, bool wrap = false);   // align: 0 leading, 1 centre, 2 trailing
    void Icon(Gdiplus::Graphics&, const wchar_t* glyph, const Gdiplus::Font&, const Gdiplus::Color&, Gdiplus::RectF);

    void AddHit(int id, Gdiplus::RectF r, bool scrollable);
    int  HitTest(POINT p) const;
    void UpdateHover();
    void Activate(int id);
    void ShowLanguageMenu();
    void SetLanguage(int lang);
    void SubmitSearch();
    void Go(PageId p, const std::wstring& arg = L"") { if (onNavigate) onNavigate(p, arg); }

    HWND hwnd_ = nullptr, hEdit_ = nullptr;
    HINSTANCE hInst_ = nullptr;
    HFONT hEditFont_ = nullptr;
    HBRUSH hEditBrush_ = nullptr;

    float scale_ = 1.f, W_ = 1200.f, H_ = 800.f, scrollY_ = 0.f, maxScroll_ = 0.f, contentH_ = 0.f;
    bool rtl_ = false, loading_ = true, tracking_ = false;
    int hover_ = 0, pressed_ = 0;
    POINT mouse_ = { -1, -1 };
    float pull_ = 0;                                  // pull-to-refresh distance
    int wheelPulls_ = 0, dragY_ = 0;
    bool dragPull_ = false, pullBusy_ = false;
    DWORD pullStart_ = 0;
    std::vector<Hit> hits_;

    DashboardData data_;
    std::unique_ptr<Gdiplus::Bitmap> logo_, avatar_;
    std::vector<std::unique_ptr<Gdiplus::Bitmap>> donationImgs_;

    std::unique_ptr<Gdiplus::Font> fTitle_, fH2_, fBody_, fBodyB_, fSmall_, fSmallB_, fNum_, fCard_,
        fIcon_, fIconL_, fIconXL_, fEmoji_;
};