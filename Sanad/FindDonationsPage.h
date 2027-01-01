// FindDonationsPage.h - Page 4: Find Donations (Win32 + GDI+, native EDIT and COMBOBOX controls)
#pragma once
#include "Common.h"
#include "AppCore.h"
#include "Draw.h"
#include "DonationsApi.h"

class FindDonationsPage {
public:
    std::function<void()> onBack;                                       // "Back to Home"
    std::function<void(PageId, const std::wstring&)> onNavigate;        // e.g. DonationDetails + donation id

    static bool Register(HINSTANCE hInst);
    HWND Create(HWND parent, HINSTANCE hInst);
    HWND Hwnd() const { return hwnd_; }
    void ApplyTheme();                              // after Theme::Apply()
    void Open(const std::wstring& initialSearch);   // call every time the page is shown

private:
    struct Hit { int id; Gdiplus::RectF r; };
    struct Lay {
        Gdiplus::RectF back, titleIcon, title, searchBar, searchBtn, label[5], combo[5], reset;
        float headerH = 0;
    };

    static LRESULT CALLBACK WndProcStatic(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    LRESULT WndProc(HWND, UINT, WPARAM, LPARAM);

    float S(float v) const { return P_.S(v); }
    Lay   Compute() const;
    void  BuildFonts();
    void  PositionControls();
    void  FillCombo(int i);
    void  FillCombos();
    void  OnFilterChanged(int i);
    void  ReadFilters();
    void  ApplySearch();
    void  ResetFilters();
    void  Fetch();
    void  LoadAreasAsync();

    void  OnPaint(HDC hdc);
    void  DrawHeader(Gdiplus::Graphics& g, const Lay& L);
    float DrawContent(Gdiplus::Graphics& g, const Lay& L);
    void  DrawCard(Gdiplus::Graphics& g, Gdiplus::RectF r, int idx);
    void  DrawScrollbar(Gdiplus::Graphics& g);
    void  Button(Gdiplus::Graphics& g, int id, Gdiplus::RectF r, const wchar_t* glyph, const std::wstring& text,
        bool primary, bool enabled = true);

    void AddHit(int id, Gdiplus::RectF r, bool scrollable);
    int  HitTest(POINT p) const;
    void UpdateHover();
    void Activate(int id);
    int  Pages() const { return std::max(1, (result_.total + kPageSize - 1) / kPageSize); }

    HWND hwnd_ = nullptr, hSearch_ = nullptr, hCombo_[5] = {};
    HINSTANCE hInst_ = nullptr;
    HFONT hCtlFont_ = nullptr;
    HBRUSH hWhite_ = nullptr;

    Painter P_;
    float W_ = 1200.f, H_ = 800.f, scrollY_ = 0.f, maxScroll_ = 0.f, contentH_ = 0.f, headerH_ = 0.f;
    bool loading_ = false, tracking_ = false;
    int hover_ = 0, pressed_ = 0;
    POINT mouse_ = { -1, -1 };
    std::vector<Hit> hits_;

    int sel_[5] = { 0, 0, 0, 1, 0 };           // category, governorate, area, status (1 = Available), sort
    std::vector<std::wstring> areas_;
    DonationQuery query_;
    DonationPage result_;
    std::vector<std::unique_ptr<Gdiplus::Bitmap>> images_;
    size_t seq_ = 0, areaSeq_ = 0;             // ignore answers of outdated requests

    std::unique_ptr<Gdiplus::Font> fTitle_, fBody_, fBodyB_, fSmall_, fSmallB_, fCard_, fIcon_, fIconL_, fEmoji_;
};