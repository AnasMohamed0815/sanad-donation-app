#include "DashboardPage.h"
#include "Loc.h"
#include "Theme.h"
#include <uxtheme.h>
#pragma comment(lib, "uxtheme.lib")

using namespace Gdiplus;
using Theme::Alpha;
using Theme::Mix;

namespace {
    constexpr UINT WM_APP_DATA = WM_APP + 1;

    enum : int {
        ID_NAV = 100, ID_LANG = 110, ID_BELL = 111, ID_AVATAR = 112, ID_QA = 120,
        ID_VIEWALL = 130, ID_STAT = 140, ID_DON = 200
    };

    const PageId kNavPages[8] = { PageId::Home, PageId::FindDonations, PageId::AddDonation, PageId::MyActivity,
                                  PageId::Notifications, PageId::Profile, PageId::Settings, PageId::Exit };
    struct NavDef { const wchar_t* icon; const char* key; };
    // Segoe MDL2 Assets glyphs (built into Windows 10/11)
    const NavDef kNav[8] = {
        { L"\uE80F", "nav_home" },{ L"\uE721", "nav_find" },{ L"\uE710", "nav_add" },
        { L"\uE81C", "nav_activity" },{ L"\uEA8F", "nav_notif" },{ L"\uE77B", "nav_profile" },
        { L"\uE713", "nav_settings" },{ L"\uE7E8", "nav_exit" } };

    struct CatInfo { const wchar_t* key; const char* locKey; Color color; const wchar_t* emoji; };
    CatInfo Cat(const std::wstring& k) {
        const CatInfo t[] = {
            { L"food",      "cat_food",      Theme::Gold,            L"\U0001F372" },
            { L"clothes",   "cat_clothes",   Theme::Teal,            L"\U0001F455" },
            { L"books",     "cat_books",     Color(86, 114, 150),    L"\U0001F4DA" },
            { L"furniture", "cat_furniture", Color(176, 120, 74),    L"\U0001F6CB" },
            { L"blankets",  "cat_blankets",  Theme::Olive,           L"\U0001F9E3" },
            { L"other",     "cat_other",     Color(150, 118, 150),   L"\U0001F381" } };
        for (auto& c : t) if (k == c.key) return c;
        return t[5];
    }

    std::unique_ptr<Bitmap> BitmapFromMemory(const std::vector<char>& d) {
        if (d.empty()) return nullptr;
        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, d.size());
        if (!hg) return nullptr;
        memcpy(GlobalLock(hg), d.data(), d.size());
        GlobalUnlock(hg);
        IStream* st = nullptr;
        if (FAILED(CreateStreamOnHGlobal(hg, TRUE, &st))) { GlobalFree(hg); return nullptr; }
        std::unique_ptr<Bitmap> out;
        {
            Bitmap src(st);
            if (src.GetLastStatus() == Ok && (unsigned long long)src.GetWidth() * src.GetHeight() < 16000000ULL)
                out.reset(src.Clone(0, 0, (INT)src.GetWidth(), (INT)src.GetHeight(), PixelFormat32bppPARGB));
        }
        st->Release();
        return out;
    }

    std::unique_ptr<Bitmap> LoadLogo() { return LoadLogoFile(); }   // embedded in the exe, with an assets-folder fallback

    void RRPath(GraphicsPath& p, RectF r, float rad) {
        float d = std::min(rad * 2.f, std::min(r.Width, r.Height));
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
        p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
        p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
    }

    void DrawCover(Graphics& g, Bitmap* b, RectF dest) {      // "object-fit: cover"
        float iw = (float)b->GetWidth(), ih = (float)b->GetHeight();
        float sc = std::max(dest.Width / iw, dest.Height / ih);
        float sw = dest.Width / sc, sh = dest.Height / sc;
        g.DrawImage(b, dest, (iw - sw) / 2, (ih - sh) / 2, sw, sh, UnitPixel);
    }
}

// ---------------------------------------------------------------- window plumbing
bool DashboardPage::Register(HINSTANCE hInst) {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProcStatic;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SanadDashboardPage";
    return RegisterClassExW(&wc) != 0;
}

HWND DashboardPage::Create(HWND parent, HINSTANCE hInst) {
    hInst_ = hInst;
    return CreateWindowExW(0, L"SanadDashboardPage", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, 800, 600, parent, nullptr, hInst, this);
}

LRESULT CALLBACK DashboardPage::WndProcStatic(HWND h, UINT m, WPARAM w, LPARAM l) {
    DashboardPage* self;
    if (m == WM_NCCREATE) {
        self = (DashboardPage*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = h;
    }
    else self = (DashboardPage*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return self ? self->WndProc(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK DashboardPage::EditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {
    auto* self = (DashboardPage*)ref;
    if (m == WM_KEYDOWN && w == VK_RETURN) { self->SubmitSearch(); return 0; }
    if (m == WM_CHAR && w == VK_RETURN) return 0;                       // no "ding"
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, EditProc, 1);
    return DefSubclassProc(h, m, w, l);
}

LRESULT DashboardPage::WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        scale_ = GetDpiForWindow(h) / 96.0f;
        BuildFonts();
        hEditBrush_ = CreateSolidBrush(Theme::Rgb(Theme::Card));
        hEdit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            0, 0, 10, 10, h, (HMENU)1, hInst_, nullptr);
        SendMessageW(hEdit_, EM_SETLIMITTEXT, 100, 0);
        SetWindowSubclass(hEdit_, EditProc, 1, (DWORD_PTR)this);
        logo_ = LoadLogo();
        LayoutEdit();
        Reload();
        return 0;
    case WM_SIZE:
        W_ = (float)LOWORD(l); H_ = (float)HIWORD(l);
        LayoutEdit();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_DPICHANGED_AFTERPARENT:
        scale_ = GetDpiForWindow(h) / 96.0f; BuildFonts(); LayoutEdit();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); OnPaint(dc); EndPaint(h, &ps); return 0; }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, Theme::Rgb(Theme::Text)); SetBkColor((HDC)w, Theme::Rgb(Theme::Card));
        return (LRESULT)hEditBrush_;
    case WM_MOUSEMOVE:
        mouse_.x = GET_X_LPARAM(l); mouse_.y = GET_Y_LPARAM(l);
        if (!tracking_) { TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking_ = true; }
        UpdateHover();
        if (dragPull_) {                                          // drag the page down at the top = pull to refresh
            float dy = (float)(mouse_.y - dragY_);
            pull_ = dy > 0 ? std::min(S(130), dy * 0.55f) : 0.f;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSELEAVE: tracking_ = false; mouse_ = { -1, -1 }; UpdateHover(); return 0;
    case WM_LBUTTONDOWN:
        SetFocus(h); pressed_ = hover_; SetCapture(h);
        if (!hover_ && scrollY_ <= 0.5f && !pullBusy_) { dragPull_ = true; dragY_ = GET_Y_LPARAM(l); }
        return 0;
    case WM_LBUTTONUP: {
        ReleaseCapture();
        if (dragPull_) {
            dragPull_ = false;
            if (pull_ >= S(70)) TriggerPullRefresh(); else { pull_ = pullBusy_ ? pull_ : 0.f; InvalidateRect(h, nullptr, FALSE); }
        }
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        int id = pressed_; pressed_ = 0;
        if (id && id == HitTest(p)) Activate(id);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT && hover_) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_MOUSEWHEEL: {
        float d = (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA;
        if (d > 0 && scrollY_ <= 0.5f && !pullBusy_) {            // wheel up while already at the top = pull to refresh
            if (++wheelPulls_ >= 3) { wheelPulls_ = 0; TriggerPullRefresh(); }
            else { pull_ = S(28) * wheelPulls_; SetTimer(h, 5, 700, nullptr); }
        }
        else if (d < 0) wheelPulls_ = 0;
        scrollY_ = std::max(0.f, std::min(maxScroll_, scrollY_ - d * S(70)));
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_APP_DATA: {
        std::unique_ptr<DashboardData> d((DashboardData*)l);
        data_ = std::move(*d);
        avatar_ = BitmapFromMemory(data_.avatar);
        donationImgs_.clear();
        for (auto& x : data_.latest) donationImgs_.push_back(BitmapFromMemory(x.image));
        loading_ = false;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_TIMER:
        if (w == 5) { KillTimer(h, 5); wheelPulls_ = 0; if (!pullBusy_) pull_ = 0; InvalidateRect(h, nullptr, FALSE); }
        else if (w == 6) {                                        // spinner animation; stop when the new data has arrived
            if (!loading_ && GetTickCount() - pullStart_ > 700) { KillTimer(h, 6); pullBusy_ = false; pull_ = 0; }
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(h, 5); KillTimer(h, 6);
        if (hEditFont_) DeleteObject(hEditFont_);
        if (hEditBrush_) DeleteObject(hEditBrush_);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void DashboardPage::ApplyTheme() {
    if (hEditBrush_) DeleteObject(hEditBrush_);
    hEditBrush_ = CreateSolidBrush(Theme::Rgb(Theme::Card));
    if (hEdit_) { SetWindowTheme(hEdit_, Theme::IsDark() ? L"DarkMode_Explorer" : nullptr, nullptr); InvalidateRect(hEdit_, nullptr, TRUE); }
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void DashboardPage::TriggerPullRefresh() {
    if (pullBusy_) return;
    pullBusy_ = true; pull_ = S(64); pullStart_ = GetTickCount();
    KillTimer(hwnd_, 5);
    SetTimer(hwnd_, 6, 30, nullptr);
    Reload();
}

void DashboardPage::DrawPullIndicator(Graphics& g) {
    if (pull_ < S(8) && !pullBusy_) return;
    float topH = S(80), X0 = S(250), d = S(40);
    float cxm = X0 + (W_ - X0) / 2, cym = topH + std::max(pull_, S(24)) / 2.f;
    cxm = rtl_ ? W_ - cxm : cxm;
    float prog = std::min(1.f, pull_ / S(70));
    float angle = pullBusy_ ? (float)((GetTickCount() - pullStart_) % 900) / 900.f * 360.f : prog * 270.f;
    SolidBrush shadow(Theme::Shadow());
    g.FillEllipse(&shadow, cxm - d / 2 - 2, cym - d / 2 + 2, d + 4, d + 4);
    SolidBrush bg(Theme::Card);
    g.FillEllipse(&bg, cxm - d / 2, cym - d / 2, d, d);
    Pen ring(prog >= 1.f || pullBusy_ ? Theme::Gold : Theme::Border, S(1.5f)); g.DrawEllipse(&ring, cxm - d / 2, cym - d / 2, d, d);
    GraphicsState st = g.Save();
    g.TranslateTransform(cxm, cym);
    g.RotateTransform(angle);
    StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
    SolidBrush ic(Theme::Teal);
    g.DrawString(L"\uE72C", -1, fIcon_.get(), RectF(-S(16), -S(16), S(32), S(32)), &sf, &ic);
    g.Restore(st);
}

void DashboardPage::Reload() {
    loading_ = true;
    InvalidateRect(hwnd_, nullptr, FALSE);
    Session s = Session::Get();
    HWND h = hwnd_;
    std::thread([s, h] {
        auto* d = new DashboardData(LoadDashboard(s));
        if (!PostMessageW(h, WM_APP_DATA, 0, (LPARAM)d)) delete d;
        }).detach();
}

void DashboardPage::BuildFonts() {
    auto mk = [&](const wchar_t* fam, float px, int style) {
        return std::make_unique<Font>(fam, px * scale_, style, UnitPixel);
        };
    fTitle_ = mk(L"Segoe UI", 26, FontStyleBold);   fH2_ = mk(L"Segoe UI", 19, FontStyleBold);
    fBody_ = mk(L"Segoe UI", 14, FontStyleRegular); fBodyB_ = mk(L"Segoe UI", 14, FontStyleBold);
    fSmall_ = mk(L"Segoe UI", 12.5f, FontStyleRegular); fSmallB_ = mk(L"Segoe UI", 12, FontStyleBold);
    fNum_ = mk(L"Segoe UI", 30, FontStyleBold);     fCard_ = mk(L"Segoe UI", 15, FontStyleBold);
    fIcon_ = mk(L"Segoe MDL2 Assets", 18, FontStyleRegular);
    fIconL_ = mk(L"Segoe MDL2 Assets", 26, FontStyleRegular);
    fIconXL_ = mk(L"Segoe MDL2 Assets", 100, FontStyleRegular);
    fEmoji_ = mk(L"Segoe UI Emoji", 58, FontStyleRegular);
    if (hEditFont_) DeleteObject(hEditFont_);
    hEditFont_ = CreateFontW(-(int)S(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    if (hEdit_) SendMessageW(hEdit_, WM_SETFONT, (WPARAM)hEditFont_, TRUE);
}

DashboardPage::TopGeo DashboardPage::Top() const {
    const float pad = S(28), topH = S(80), X0 = S(250);
    TopGeo t;
    float av = S(48), bs = S(46), lw = S(104), lh = S(44), sh = S(48);
    t.avatar = RectF(W_ - pad - av, (topH - av) / 2, av, av);
    t.bell = RectF(t.avatar.X - S(12) - bs, (topH - bs) / 2, bs, bs);
    t.lang = RectF(t.bell.X - S(12) - lw, (topH - lh) / 2, lw, lh);
    float sx = X0 + pad;
    t.search = RectF(sx, (topH - sh) / 2, std::max(S(120), t.lang.X - S(16) - sx), sh);
    return t;
}

void DashboardPage::LayoutEdit() {
    if (!hEdit_) return;
    rtl_ = Loc::IsRtl();
    TopGeo t = Top();
    float h = S(24);
    RectF r(t.search.X + S(48), t.search.Y + (t.search.Height - h) / 2, t.search.Width - S(48) - S(18), h);
    r = M(r);
    LONG_PTR ex = GetWindowLongPtrW(hEdit_, GWL_EXSTYLE);
    if (rtl_) ex |= (WS_EX_RIGHT | WS_EX_RTLREADING); else ex &= ~(LONG_PTR)(WS_EX_RIGHT | WS_EX_RTLREADING);
    SetWindowLongPtrW(hEdit_, GWL_EXSTYLE, ex);
    SetWindowPos(hEdit_, nullptr, (int)r.X, (int)r.Y, (int)r.Width, (int)r.Height, SWP_NOZORDER | SWP_FRAMECHANGED);
    SendMessageW(hEdit_, EM_SETCUEBANNER, FALSE, (LPARAM)Loc::T("search_ph").c_str());
}

// ---------------------------------------------------------------- drawing helpers
RectF DashboardPage::M(RectF r) const { if (rtl_) r.X = W_ - r.X - r.Width; return r; }

void DashboardPage::FillRR(Graphics& g, RectF r, float rad, const Color& c) {
    GraphicsPath p; RRPath(p, M(r), rad); SolidBrush b(c); g.FillPath(&b, &p);
}
void DashboardPage::StrokeRR(Graphics& g, RectF r, float rad, const Color& c, float w) {
    GraphicsPath p; RRPath(p, M(r), rad); Pen pen(c, w); g.DrawPath(&pen, &p);
}
void DashboardPage::ShadowRR(Graphics& g, RectF r, float rad) {
    for (int i = 1; i <= 4; ++i) {
        float e = S(2.f) * i;
        FillRR(g, RectF(r.X - e, r.Y - e + S(4), r.Width + 2 * e, r.Height + 2 * e), rad + e, Color(9, 43, 79, 86));
    }
}
void DashboardPage::Circle(Graphics& g, RectF r, const Color& c) { SolidBrush b(c); g.FillEllipse(&b, M(r)); }

void DashboardPage::Txt(Graphics& g, const std::wstring& s, const Font& f, const Color& c, RectF r, int align, bool wrap) {
    StringFormat sf;
    sf.SetAlignment(align == 0 ? StringAlignmentNear : align == 1 ? StringAlignmentCenter : StringAlignmentFar);
    sf.SetLineAlignment(wrap ? StringAlignmentNear : StringAlignmentCenter);
    int fl = 0;
    if (rtl_) fl |= StringFormatFlagsDirectionRightToLeft;
    if (!wrap) fl |= StringFormatFlagsNoWrap;
    sf.SetFormatFlags(fl);
    sf.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush b(c);
    g.DrawString(s.c_str(), -1, &f, M(r), &sf, &b);
}

void DashboardPage::Icon(Graphics& g, const wchar_t* glyph, const Font& f, const Color& c, RectF r) {
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
    SolidBrush b(c);
    g.DrawString(glyph, -1, &f, M(r), &sf, &b);
}

void DashboardPage::AddHit(int id, RectF r, bool scrollable) {
    if (scrollable) {                       // keep scrolled-away parts from stealing clicks from the top bar
        float top = S(80);
        if (r.Y < top) { r.Height -= (top - r.Y); r.Y = top; }
        if (r.Y + r.Height > H_) r.Height = H_ - r.Y;
        if (r.Height <= 0) return;
    }
    hits_.push_back({ id, M(r) });
}

int DashboardPage::HitTest(POINT p) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it)
        if (it->r.Contains((REAL)p.x, (REAL)p.y)) return it->id;
    return 0;
}

void DashboardPage::UpdateHover() {
    int id = HitTest(mouse_);
    if (id != hover_) { hover_ = id; InvalidateRect(hwnd_, nullptr, FALSE); }
}

// ---------------------------------------------------------------- painting
void DashboardPage::OnPaint(HDC hdc) {
    RECT rc; GetClientRect(hwnd_, &rc);
    W_ = (float)rc.right; H_ = (float)rc.bottom;
    if (W_ < 1 || H_ < 1) return;
    float sc = GetDpiForWindow(hwnd_) / 96.0f;
    if (sc != scale_) { scale_ = sc; BuildFonts(); LayoutEdit(); }
    rtl_ = Loc::IsRtl();

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        hits_.clear();
        g.Clear(Theme::Bg);

        contentH_ = DrawContent(g);
        float viewH = H_ - S(80);
        maxScroll_ = std::max(0.f, contentH_ - viewH);
        DrawTopBar(g);
        DrawSidebar(g);
        DrawPullIndicator(g);
        DrawScrollbar(g);
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);

    if (scrollY_ > maxScroll_) { scrollY_ = maxScroll_; InvalidateRect(hwnd_, nullptr, FALSE); }
    int hv = HitTest(mouse_);
    if (hv != hover_) { hover_ = hv; InvalidateRect(hwnd_, nullptr, FALSE); }
}

float DashboardPage::DrawContent(Graphics& g) {
    const float X0 = S(250), pad = S(28), topH = S(80), gap = S(16);
    const float cx = X0 + pad, cw = W_ - X0 - 2 * pad;
    float y = topH + S(8) - scrollY_ + pull_;

    // ---------- hero / welcome banner
    {
        RectF r(cx, y, cw, S(140));
        ShadowRR(g, r, S(22));
        GraphicsPath p; RRPath(p, M(r), S(22));
        LinearGradientBrush br(M(r), Theme::Deep, Theme::DeepLight, LinearGradientModeHorizontal);
        g.FillPath(&br, &p);
        g.SetClip(&p);
        Circle(g, RectF(cx + cw - S(190), y - S(50), S(240), S(240)), Alpha(Theme::Gold, 34));
        Circle(g, RectF(cx + cw - S(300), y + S(70), S(140), S(140)), Alpha(Theme::Gold, 20));
        Icon(g, L"\uEB51", *fIconXL_, Alpha(Theme::Gold, 225), RectF(cx + cw - S(190), y + S(8), S(150), S(124)));
        Icon(g, L"\uEB51", *fIconL_, Alpha(Theme::Cream, 120), RectF(cx + cw - S(250), y + S(24), S(40), S(40)));
        g.ResetClip();

        std::wstring name = data_.fullName.substr(0, data_.fullName.find(L' '));
        if (name.empty()) name = Loc::T("guest");
        float tw = std::max(S(100), cw - S(240));
        Txt(g, Loc::T("welcome", name), *fTitle_, Theme::White, RectF(cx + S(28), y + S(26), tw, S(42)));
        Txt(g, Loc::T("welcome_sub"), *fBody_, Alpha(Theme::Cream, 225), RectF(cx + S(28), y + S(74), tw, S(52)), 0, true);
    }
    y += S(140) + S(26);

    // ---------- statistics cards
    int cols = cw >= S(720) ? 4 : 2;
    float cardW = (cw - gap * (cols - 1)) / cols;
    {
        struct St { const wchar_t* icon; Color col; const char* key; int val; };
        St st[4] = { { L"\uE719", Theme::Gold,  "st_available", data_.available },
                     { L"\uEB51", Theme::Teal,  "st_mydon",     data_.myDonations },
                     { L"\uE7C3", Theme::Olive, "st_myreq",     data_.myRequests },
                     { L"\uE73E", Theme::Brown, "st_completed", data_.completed } };
        float cardH = S(112);
        for (int i = 0; i < 4; ++i) {
            RectF r(cx + (i % cols) * (cardW + gap), y + (i / cols) * (cardH + gap), cardW, cardH);
            bool hv = hover_ == ID_STAT + i;
            ShadowRR(g, r, S(18)); FillRR(g, r, S(18), Theme::Card);
            if (hv) StrokeRR(g, r, S(18), Alpha(st[i].col, 200), S(1.5f));
            RectF ic(r.X + S(18), r.Y + S(18), S(46), S(46));
            Circle(g, ic, Alpha(st[i].col, 40));
            Icon(g, st[i].icon, *fIcon_, st[i].col, ic);
            std::wstring v = st[i].val >= 0 ? std::to_wstring(st[i].val) : (loading_ ? L"\u2026" : L"\u2014");
            Txt(g, v, *fNum_, Theme::Teal, RectF(ic.GetRight() + S(8), r.Y + S(14), r.Width - S(18) - S(46) - S(8) - S(18), S(50)), 2);
            Txt(g, Loc::T(st[i].key), *fBody_, Theme::Muted, RectF(r.X + S(18), r.Y + S(74), r.Width - S(36), S(26)));
            AddHit(ID_STAT + i, r, true);
        }
        int rows = (4 + cols - 1) / cols;
        y += rows * (cardH + gap) - gap + S(30);
    }

    // ---------- quick actions
    Txt(g, Loc::T("quick"), *fH2_, Theme::Text, RectF(cx, y, cw, S(30)));
    y += S(42);
    {
        struct Qa { const wchar_t* icon; Color col; const char* key; };
        Qa qa[4] = { { L"\uE721", Theme::Deep,  "nav_find" },{ L"\uE710", Theme::Gold, "nav_add" },
                     { L"\uE7C3", Theme::Olive, "st_myreq" },{ L"\uEB51", Theme::Brown, "st_mydon" } };
        float bh = S(68);
        for (int i = 0; i < 4; ++i) {
            RectF r(cx + (i % cols) * (cardW + gap), y + (i / cols) * (bh + gap), cardW, bh);
            bool hv = hover_ == ID_QA + i;
            ShadowRR(g, r, S(16));
            FillRR(g, r, S(16), hv ? Mix(qa[i].col, Theme::White, 0.14f) : qa[i].col);
            RectF ic(r.X + S(16), r.Y + (bh - S(40)) / 2, S(40), S(40));
            Circle(g, ic, Alpha(Theme::White, 55));
            Icon(g, qa[i].icon, *fIcon_, Theme::White, ic);
            Txt(g, Loc::T(qa[i].key), *fBodyB_, Theme::White, RectF(ic.GetRight() + S(12), r.Y, r.Width - S(40) - S(44), bh));
            AddHit(ID_QA + i, r, true);
        }
        int rows = (4 + cols - 1) / cols;
        y += rows * (bh + gap) - gap + S(34);
    }

    // ---------- latest donations
    {
        float bw = S(210), bh = S(40);
        Txt(g, Loc::T("latest"), *fH2_, Theme::Text, RectF(cx, y, std::max(S(80), cw - bw - S(12)), S(34)));
        RectF vb(cx + cw - bw, y - S(3), bw, bh);
        bool hv = hover_ == ID_VIEWALL;
        FillRR(g, vb, S(20), hv ? Theme::Deep : Theme::Card);
        StrokeRR(g, vb, S(20), Theme::Teal, S(1.5f));
        Color tc = hv ? Theme::White : Theme::Teal;
        Txt(g, Loc::T("view_all"), *fBodyB_, tc, RectF(vb.X + S(16), vb.Y, bw - S(52), bh));
        Icon(g, rtl_ ? L"\uE72B" : L"\uE72A", *fIcon_, tc, RectF(vb.GetRight() - S(38), vb.Y, S(26), bh));
        AddHit(ID_VIEWALL, vb, true);
        y += S(52);
    }
    {
        int dcols = std::max(1, (int)((cw + gap) / (S(240) + gap)));
        float dw = (cw - gap * (dcols - 1)) / dcols, dh = S(332);
        int n = std::min((int)data_.latest.size(), dcols * 2);
        if (n == 0) {
            RectF r(cx, y, cw, S(130));
            FillRR(g, r, S(18), Theme::Card); StrokeRR(g, r, S(18), Theme::Border);
            std::wstring msg = loading_ ? Loc::T("loading") : (!data_.ok && !data_.error.empty() ? Loc::T("offline") : Loc::T("empty"));
            Txt(g, msg, *fBody_, Theme::Muted, r, 1);
            y += S(130) + S(8);
        }
        else {
            for (int i = 0; i < n; ++i)
                DrawDonationCard(g, RectF(cx + (i % dcols) * (dw + gap), y + (i / dcols) * (dh + gap), dw, dh), i);
            int rows = (n + dcols - 1) / dcols;
            y += rows * (dh + gap) - gap + S(8);
        }
    }

    // ---------- footer
    y += S(24);
    {
        Pen pen(Theme::Border, 1.f);
        RectF l = M(RectF(cx, y, cw, 1));
        g.DrawLine(&pen, l.X, l.Y, l.GetRight(), l.Y);
        SYSTEMTIME st; GetLocalTime(&st);
        std::wstring a = Loc::T("footer", std::to_wstring(st.wYear), Loc::T("app_name"));
        std::wstring b = Loc::T("version") + L" " + Config::AppVersion;
        Txt(g, a, *fSmall_, Theme::Muted, RectF(cx, y + S(10), cw, S(22)), 1);
        Txt(g, b, *fSmall_, Alpha(Theme::Muted, 190), RectF(cx, y + S(32), cw, S(22)), 1);
        y += S(64);
    }
    return y + scrollY_ - pull_;
}

void DashboardPage::DrawDonationCard(Graphics& g, RectF r, int idx) {
    const Donation& d = data_.latest[idx];
    const CatInfo& ci = Cat(d.category);
    bool hv = hover_ == ID_DON + idx;
    ShadowRR(g, r, S(18)); FillRR(g, r, S(18), Theme::Card);

    // image (or a coloured placeholder) clipped to the rounded card
    {
        GraphicsPath p; RRPath(p, M(r), S(18)); g.SetClip(&p);
        RectF mi = M(RectF(r.X, r.Y, r.Width, S(150)));
        if (idx < (int)donationImgs_.size() && donationImgs_[idx]) DrawCover(g, donationImgs_[idx].get(), mi);
        else {
            LinearGradientBrush br(mi, ci.color, Mix(ci.color, Theme::White, 0.5f), LinearGradientModeVertical);
            g.FillRectangle(&br, mi);
            Circle(g, RectF(r.X + r.Width - S(80), r.Y - S(30), S(130), S(130)), Alpha(Theme::White, 40));
            Circle(g, RectF(r.X - S(30), r.Y + S(80), S(100), S(100)), Alpha(Theme::White, 28));
            Icon(g, ci.emoji, *fEmoji_, Alpha(Theme::White, 240), RectF(r.X, r.Y, r.Width, S(150)));
        }
        g.ResetClip();
    }

    // category chip
    std::wstring cat = Loc::T(ci.locKey);
    RectF bb; g.MeasureString(cat.c_str(), -1, fSmallB_.get(), PointF(0, 0), &bb);
    float chipW = std::min(bb.Width + S(24), r.Width - S(28));
    RectF chip(r.X + S(14), r.Y + S(162), chipW, S(24));
    FillRR(g, chip, S(12), Alpha(ci.color, 38));
    Txt(g, cat, *fSmallB_, ci.color, chip, 1);

    // name, quantity, location
    Txt(g, d.title, *fCard_, Theme::Text, RectF(r.X + S(14), r.Y + S(192), r.Width - S(28), S(26)));
    Circle(g, RectF(r.X + S(16), r.Y + S(228), S(8), S(8)), Theme::Gold);
    Txt(g, Loc::T("qty") + L": " + std::to_wstring(d.quantity), *fSmall_, Theme::Muted,
        RectF(r.X + S(32), r.Y + S(220), r.Width - S(46), S(24)));
    Icon(g, L"\uE707", *fSmall_, Theme::Olive, RectF(r.X + S(11), r.Y + S(244), S(18), S(24)));
    Txt(g, d.city, *fSmall_, Theme::Muted, RectF(r.X + S(32), r.Y + S(244), r.Width - S(46), S(24)));

    // View Details button
    RectF bt(r.X + S(14), r.GetBottom() - S(14) - S(38), r.Width - S(28), S(38));
    FillRR(g, bt, S(12), hv ? Theme::Deep : Theme::Card);
    StrokeRR(g, bt, S(12), Theme::Teal, S(1.5f));
    Txt(g, Loc::T("details"), *fBodyB_, hv ? Theme::White : Theme::Teal, bt, 1);
    AddHit(ID_DON + idx, r, true);
}

void DashboardPage::DrawTopBar(Graphics& g) {
    TopGeo t = Top();
    SolidBrush bg(Theme::Bg);
    g.FillRectangle(&bg, M(RectF(S(250), 0, W_ - S(250), S(80))));
    if (scrollY_ > 1) {
        Pen pen(Theme::Border, 1.f);
        RectF l = M(RectF(S(250), S(80) - 1, W_ - S(250), 1));
        g.DrawLine(&pen, l.X, l.Y, l.GetRight(), l.Y);
    }
    // search pill (the real EDIT control sits on top of it)
    ShadowRR(g, t.search, S(24));
    FillRR(g, t.search, S(24), Theme::Card);
    StrokeRR(g, t.search, S(24), Theme::Border);
    Icon(g, L"\uE721", *fIcon_, Theme::Muted, RectF(t.search.X + S(10), t.search.Y, S(36), t.search.Height));

    // language selector
    {
        bool hv = hover_ == ID_LANG;
        FillRR(g, t.lang, S(22), hv ? Theme::HoverBg : Theme::Card);
        StrokeRR(g, t.lang, S(22), Theme::Border);
        Icon(g, L"\uE774", *fIcon_, Theme::Teal, RectF(t.lang.X + S(8), t.lang.Y, S(30), t.lang.Height));
        Txt(g, Loc::Code(), *fBodyB_, Theme::Teal, RectF(t.lang.X + S(40), t.lang.Y, S(34), t.lang.Height), 1);
        Icon(g, L"\uE70D", *fSmall_, Theme::Muted, RectF(t.lang.GetRight() - S(30), t.lang.Y, S(22), t.lang.Height));
        AddHit(ID_LANG, t.lang, false);
    }
    // notifications bell
    {
        bool hv = hover_ == ID_BELL;
        ShadowRR(g, t.bell, S(23));
        Circle(g, t.bell, hv ? Theme::HoverBg : Theme::Card);
        Icon(g, L"\uEA8F", *fIcon_, Theme::Teal, t.bell);
        if (data_.unread > 0) {
            RectF bd(t.bell.GetRight() - S(18), t.bell.Y - S(2), S(20), S(20));
            Circle(g, bd, Theme::Danger);
            Txt(g, data_.unread > 9 ? L"9+" : std::to_wstring(data_.unread), *fSmallB_, Theme::White, bd, 1);
        }
        AddHit(ID_BELL, t.bell, false);
    }
    // avatar
    {
        ShadowRR(g, t.avatar, S(24));
        Circle(g, t.avatar, Theme::Gold);
        RectF m = M(t.avatar);
        if (avatar_) {
            GraphicsPath p; p.AddEllipse(m); g.SetClip(&p);
            DrawCover(g, avatar_.get(), m);
            g.ResetClip();
        }
        else {
            std::wstring ini = data_.fullName.empty() ? L"S" : std::wstring(1, (wchar_t)towupper(data_.fullName[0]));
            Txt(g, ini, *fCard_, Theme::White, t.avatar, 1);
        }
        Pen ring(Theme::Card, S(2.5f)); g.DrawEllipse(&ring, m);
        AddHit(ID_AVATAR, t.avatar, false);
    }
}

void DashboardPage::DrawSidebar(Graphics& g) {
    const float X0 = S(250);
    SolidBrush b(Theme::Cream);
    g.FillRectangle(&b, M(RectF(0, 0, X0, H_)));
    { Pen p(Theme::Border, 1.f); RectF l = M(RectF(X0 - 1, 0, 1, H_)); g.DrawLine(&p, l.X + .5f, 0.f, l.X + .5f, H_); }

    float ls = S(190);
    RectF lr((X0 - ls) / 2, S(14), ls, ls);
    if (logo_) Theme::DrawLogo(g, logo_.get(), M(lr));
    else Txt(g, Loc::T("app_name"), *fTitle_, Theme::Teal, lr, 1);

    float y = S(216);
    for (int i = 0; i < 7; ++i) DrawNavItem(g, i, RectF(S(16), y + i * S(52), X0 - S(32), S(46)));

    Pen p(Theme::Border, 1.f);
    RectF l = M(RectF(S(24), H_ - S(74), X0 - S(48), 1));
    g.DrawLine(&p, l.X, l.Y, l.GetRight(), l.Y);
    DrawNavItem(g, 7, RectF(S(16), H_ - S(62), X0 - S(32), S(46)));
}

void DashboardPage::DrawNavItem(Graphics& g, int i, RectF r) {
    bool active = (i == 0), hv = hover_ == ID_NAV + i, logout = (i == 7);
    if (active) FillRR(g, r, S(14), Theme::Deep);
    else if (hv) FillRR(g, r, S(14), Theme::HoverBg);
    Color tc = active ? Theme::White : logout ? Theme::Danger : Theme::Text;
    Color ic = active ? Theme::Gold : logout ? Theme::Danger : Theme::Teal;
    Icon(g, kNav[i].icon, *fIcon_, ic, RectF(r.X + S(12), r.Y, S(30), r.Height));
    Txt(g, Loc::T(kNav[i].key), *fBodyB_, tc, RectF(r.X + S(50), r.Y, r.Width - S(50) - S(44), r.Height));
    if (i == 4 && data_.unread > 0) {
        RectF bd(r.GetRight() - S(40), r.Y + (r.Height - S(22)) / 2, S(26), S(22));
        FillRR(g, bd, S(11), Theme::Gold);
        Txt(g, data_.unread > 9 ? L"9+" : std::to_wstring(data_.unread), *fSmallB_, Theme::White, bd, 1);
    }
    AddHit(ID_NAV + i, r, false);
}

void DashboardPage::DrawScrollbar(Graphics& g) {
    if (maxScroll_ <= 0) return;
    float top = S(86), track = H_ - top - S(6);
    float th = std::max(S(40), track * (H_ - S(80)) / contentH_);
    float ty = top + (track - th) * (scrollY_ / maxScroll_);
    FillRR(g, RectF(W_ - S(8), ty, S(5), th), S(2.5f), Alpha(Theme::Teal, 90));
}

// ---------------------------------------------------------------- actions
void DashboardPage::Activate(int id) {
    if (id >= ID_NAV && id < ID_NAV + 8) {
        PageId p = kNavPages[id - ID_NAV];
        if (p == PageId::Home) { scrollY_ = 0; Reload(); }
        else Go(p);
        return;
    }
    if (id >= ID_DON && id < ID_DON + 100) {
        size_t i = (size_t)(id - ID_DON);
        if (i < data_.latest.size()) Go(PageId::DonationDetails, data_.latest[i].id);
        return;
    }
    switch (id) {
    case ID_LANG:    ShowLanguageMenu(); break;
    case ID_BELL:    Go(PageId::Notifications); break;
    case ID_AVATAR:  Go(PageId::Profile); break;
    case ID_VIEWALL: Go(PageId::FindDonations); break;
    case ID_STAT + 0: Go(PageId::FindDonations); break;
    case ID_STAT + 1: Go(PageId::MyActivity, L"donations"); break;
    case ID_STAT + 2: Go(PageId::MyActivity, L"requests"); break;
    case ID_STAT + 3: Go(PageId::MyActivity, L"completed"); break;
    case ID_QA + 0:  Go(PageId::FindDonations); break;
    case ID_QA + 1:  Go(PageId::AddDonation); break;
    case ID_QA + 2:  Go(PageId::MyActivity, L"requests"); break;
    case ID_QA + 3:  Go(PageId::MyActivity, L"donations"); break;
    }
}

void DashboardPage::SubmitSearch() {
    wchar_t buf[128] = {};
    GetWindowTextW(hEdit_, buf, 128);
    std::wstring q(buf);
    size_t a = q.find_first_not_of(L" \t"), b = q.find_last_not_of(L" \t");
    q = (a == std::wstring::npos) ? L"" : q.substr(a, b - a + 1);
    Go(PageId::FindDonations, q);       // the Find Donations page applies the filter
}

void DashboardPage::ShowLanguageMenu() {
    HMENU menu = CreatePopupMenu();
    Lang cur = Loc::Current();
    AppendMenuW(menu, MF_STRING | (cur == Lang::En ? MF_CHECKED : 0), 1, L"English");
    AppendMenuW(menu, MF_STRING | (cur == Lang::Ar ? MF_CHECKED : 0), 2, L"\u0627\u0644\u0639\u0631\u0628\u064A\u0629");
    AppendMenuW(menu, MF_STRING | (cur == Lang::Fr ? MF_CHECKED : 0), 3, L"Fran\u00E7ais");
    RectF r = M(Top().lang);
    POINT pt = { (int)(rtl_ ? r.GetRight() : r.X), (int)r.GetBottom() + 4 };
    ClientToScreen(hwnd_, &pt);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | (rtl_ ? TPM_RIGHTALIGN : TPM_LEFTALIGN), pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
    if (cmd) SetLanguage((int)cmd);
}

void DashboardPage::SetLanguage(int c) {
    Loc::Set(c == 2 ? Lang::Ar : c == 3 ? Lang::Fr : Lang::En);
    rtl_ = Loc::IsRtl();
    LayoutEdit();
    InvalidateRect(hwnd_, nullptr, FALSE);
    if (onLanguageChanged) onLanguageChanged();
}