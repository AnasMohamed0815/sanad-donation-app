#include "FindDonationsPage.h"
#include <uxtheme.h>
#pragma comment(lib, "uxtheme.lib")
#include "Governorates.h"
#include "Loc.h"
#include "Theme.h"

using namespace Gdiplus;
using Theme::Alpha;
using Theme::Mix;

namespace {
    constexpr UINT WM_APP_RESULT = WM_APP + 10;
    constexpr UINT WM_APP_AREAS = WM_APP + 11;

    enum : int { ID_BACK = 1, ID_SEARCH = 2, ID_RESET = 3, ID_PREV = 4, ID_NEXT = 5, ID_CARD = 100 };

    const wchar_t* kCatKeys[7] = { L"", L"food", L"clothes", L"books", L"furniture", L"blankets", L"appliances" };
    const wchar_t* kStatusKeys[4] = { L"", L"available", L"reserved", L"completed" };
    const char* kLabelKeys[5] = { "lbl_category", "lbl_gov", "lbl_area", "lbl_status", "lbl_sort" };

    struct CatInfo { const wchar_t* key; const char* locKey; Color color; const wchar_t* emoji; };
    CatInfo Cat(const std::wstring& k) {
        const CatInfo t[] = {
            { L"food",       "cat_food",       Theme::Gold,          L"\U0001F372" },
            { L"clothes",    "cat_clothes",    Theme::Teal,          L"\U0001F455" },
            { L"books",      "cat_books",      Color(86, 114, 150),  L"\U0001F4DA" },
            { L"furniture",  "cat_furniture",  Color(176, 120, 74),  L"\U0001F6CB" },
            { L"blankets",   "cat_blankets",   Theme::Olive,         L"\U0001F9E3" },
            { L"appliances", "cat_appliances", Color(96, 124, 160),  L"\U0001F50C" },
            { L"other",      "cat_other",      Color(150, 118, 150), L"\U0001F381" } };
        for (auto& c : t) if (k == c.key) return c;
        return t[6];
    }

    Color StatusColor(const std::wstring& s) {
        if (s == L"available") return Theme::Olive;
        if (s == L"reserved")  return Theme::Gold;
        return Color(120, 130, 135);
    }
    std::wstring StatusText(const std::wstring& s) {
        if (s == L"available") return Loc::T("status_available");
        if (s == L"reserved")  return Loc::T("status_reserved");
        if (s == L"completed") return Loc::T("status_completed");
        return s;
    }

    // days from today until "YYYY-MM-DD" (negative = already expired)
    int DaysUntil(const std::wstring& ymd) {
        if (ymd.size() < 10) return 99999;
        SYSTEMTIME a = {}, n;
        a.wYear = (WORD)_wtoi(ymd.substr(0, 4).c_str());
        a.wMonth = (WORD)_wtoi(ymd.substr(5, 2).c_str());
        a.wDay = (WORD)_wtoi(ymd.substr(8, 2).c_str());
        GetLocalTime(&n); n.wHour = n.wMinute = n.wSecond = n.wMilliseconds = 0;
        FILETIME fa, fn;
        if (!SystemTimeToFileTime(&a, &fa) || !SystemTimeToFileTime(&n, &fn)) return 99999;
        ULARGE_INTEGER ua, un;
        ua.LowPart = fa.dwLowDateTime; ua.HighPart = fa.dwHighDateTime;
        un.LowPart = fn.dwLowDateTime; un.HighPart = fn.dwHighDateTime;
        return (int)(((long long)ua.QuadPart - (long long)un.QuadPart) / 864000000000LL);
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
}

// ---------------------------------------------------------------- window plumbing
bool FindDonationsPage::Register(HINSTANCE hInst) {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProcStatic;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SanadFindDonationsPage";
    return RegisterClassExW(&wc) != 0;
}

HWND FindDonationsPage::Create(HWND parent, HINSTANCE hInst) {
    hInst_ = hInst;
    return CreateWindowExW(0, L"SanadFindDonationsPage", L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, 800, 600, parent, nullptr, hInst, this);
}

LRESULT CALLBACK FindDonationsPage::WndProcStatic(HWND h, UINT m, WPARAM w, LPARAM l) {
    FindDonationsPage* self;
    if (m == WM_NCCREATE) {
        self = (FindDonationsPage*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = h;
    }
    else self = (FindDonationsPage*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return self ? self->WndProc(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK FindDonationsPage::EditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {
    auto* self = (FindDonationsPage*)ref;
    if (m == WM_KEYDOWN && w == VK_RETURN) { self->ApplySearch(); return 0; }
    if (m == WM_CHAR && w == VK_RETURN) return 0;
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, EditProc, 1);
    return DefSubclassProc(h, m, w, l);
}

LRESULT FindDonationsPage::WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        P_.scale = GetDpiForWindow(h) / 96.0f;
        BuildFonts();
        hWhite_ = CreateSolidBrush(Theme::Rgb(Theme::Card));
        hSearch_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, h, (HMENU)1, hInst_, nullptr);
        SendMessageW(hSearch_, EM_SETLIMITTEXT, 60, 0);
        SetWindowSubclass(hSearch_, EditProc, 1, (DWORD_PTR)this);
        for (int i = 0; i < 5; ++i)
            hCombo_[i] = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_HASSTRINGS,
                0, 0, 100, 200, h, (HMENU)(INT_PTR)(10 + i), hInst_, nullptr);
        BuildFonts();                       // apply fonts to the freshly created controls
        FillCombos();
        return 0;
    case WM_SIZE:
        W_ = (float)LOWORD(l); H_ = (float)HIWORD(l); P_.width = W_;
        PositionControls();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_DPICHANGED_AFTERPARENT:
        P_.scale = GetDpiForWindow(h) / 96.0f; BuildFonts(); PositionControls();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); OnPaint(dc); EndPaint(h, &ps); return 0; }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, Theme::Rgb(Theme::Text)); SetBkColor((HDC)w, Theme::Rgb(Theme::Card));
        return (LRESULT)hWhite_;
    case WM_COMMAND:
        if (HIWORD(w) == CBN_SELCHANGE)
            for (int i = 0; i < 5; ++i)
                if ((HWND)l == hCombo_[i]) { sel_[i] = (int)SendMessageW(hCombo_[i], CB_GETCURSEL, 0, 0); OnFilterChanged(i); }
        return 0;
    case WM_MOUSEMOVE:
        mouse_.x = GET_X_LPARAM(l); mouse_.y = GET_Y_LPARAM(l);
        if (!tracking_) { TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking_ = true; }
        UpdateHover();
        return 0;
    case WM_MOUSELEAVE: tracking_ = false; mouse_ = { -1, -1 }; UpdateHover(); return 0;
    case WM_LBUTTONDOWN: SetFocus(h); pressed_ = hover_; SetCapture(h); return 0;
    case WM_LBUTTONUP: {
        ReleaseCapture();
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
        scrollY_ = std::max(0.f, std::min(maxScroll_, scrollY_ - d * S(70)));
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_APP_RESULT: {
        std::unique_ptr<DonationPage> r((DonationPage*)l);
        if (w != seq_) return 0;                               // a newer search already started
        result_ = std::move(*r);
        images_.clear();
        for (auto& d : result_.items) images_.push_back(BitmapFromMemory(d.image));
        loading_ = false;
        if (result_.ok && result_.items.empty() && result_.total > 0 && query_.page > 0) {   // page no longer exists
            query_.page = Pages() - 1; Fetch(); return 0;
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_APP_AREAS: {
        std::unique_ptr<std::vector<std::wstring>> v((std::vector<std::wstring>*)l);
        if (w != areaSeq_) return 0;
        areas_ = std::move(*v);
        FillCombo(2);
        return 0;
    }
    case WM_DESTROY:
        if (hCtlFont_) DeleteObject(hCtlFont_);
        if (hWhite_) DeleteObject(hWhite_);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- layout & controls
FindDonationsPage::Lay FindDonationsPage::Compute() const {
    Lay L;
    const float pad = S(32), gap = S(12);
    L.back = RectF(pad, S(16), S(196), S(44));
    L.titleIcon = RectF(L.back.GetRight() + S(20), S(16), S(44), S(44));
    float tx = L.titleIcon.GetRight() + S(12);
    L.title = RectF(tx, S(14), std::max(S(100), W_ - pad - tx), S(48));
    float btnW = S(150);
    L.searchBar = RectF(pad, S(76), std::max(S(100), W_ - 2 * pad - btnW - gap), S(48));
    L.searchBtn = RectF(L.searchBar.GetRight() + gap, S(76), btnW, S(48));

    const float fy = S(140), rowH = S(68);
    float availW = W_ - 2 * pad;
    int n = std::min(6, std::max(1, (int)((availW + gap) / (S(158) + gap))));
    float slotW = (availW - gap * (n - 1)) / n;
    for (int i = 0; i < 6; ++i) {
        float x = pad + (i % n) * (slotW + gap), y = fy + (i / n) * rowH;
        if (i < 5) { L.label[i] = RectF(x, y, slotW, S(20)); L.combo[i] = RectF(x, y + S(22), slotW, S(34)); }
        else         L.reset = RectF(x, y + S(22), slotW, S(34));
    }
    L.headerH = fy + ((6 + n - 1) / n) * rowH + S(4);
    return L;
}

void FindDonationsPage::BuildFonts() {
    auto mk = [&](const wchar_t* fam, float px, int style) { return std::make_unique<Font>(fam, px * P_.scale, style, UnitPixel); };
    fTitle_ = mk(L"Segoe UI", 26, FontStyleBold);     fBody_ = mk(L"Segoe UI", 14, FontStyleRegular);
    fBodyB_ = mk(L"Segoe UI", 14, FontStyleBold);     fSmall_ = mk(L"Segoe UI", 12.5f, FontStyleRegular);
    fSmallB_ = mk(L"Segoe UI", 12, FontStyleBold);    fCard_ = mk(L"Segoe UI", 15, FontStyleBold);
    fIcon_ = mk(L"Segoe MDL2 Assets", 18, FontStyleRegular);
    fIconL_ = mk(L"Segoe MDL2 Assets", 22, FontStyleRegular);
    fEmoji_ = mk(L"Segoe UI Emoji", 54, FontStyleRegular);
    if (hCtlFont_) DeleteObject(hCtlFont_);
    hCtlFont_ = CreateFontW(-(int)S(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    if (hSearch_) SendMessageW(hSearch_, WM_SETFONT, (WPARAM)hCtlFont_, TRUE);
    for (int i = 0; i < 5; ++i) if (hCombo_[i]) {
        SendMessageW(hCombo_[i], WM_SETFONT, (WPARAM)hCtlFont_, TRUE);
        SendMessageW(hCombo_[i], CB_SETITEMHEIGHT, (WPARAM)-1, (LPARAM)(int)S(26));   // height of the closed field
        SendMessageW(hCombo_[i], CB_SETITEMHEIGHT, 0, (LPARAM)(int)S(28));            // height of the list rows
    }
}

void FindDonationsPage::PositionControls() {
    if (!hSearch_) return;
    P_.rtl = Loc::IsRtl();
    Lay L = Compute();

    float eh = S(24);
    RectF e = P_.M(RectF(L.searchBar.X + S(48), L.searchBar.Y + (L.searchBar.Height - eh) / 2, L.searchBar.Width - S(48) - S(16), eh));
    LONG_PTR ex = GetWindowLongPtrW(hSearch_, GWL_EXSTYLE);
    if (P_.rtl) ex |= (WS_EX_RIGHT | WS_EX_RTLREADING); else ex &= ~(LONG_PTR)(WS_EX_RIGHT | WS_EX_RTLREADING);
    SetWindowLongPtrW(hSearch_, GWL_EXSTYLE, ex);
    SetWindowPos(hSearch_, nullptr, (int)e.X, (int)e.Y, (int)e.Width, (int)e.Height, SWP_NOZORDER | SWP_FRAMECHANGED);
    SendMessageW(hSearch_, EM_SETCUEBANNER, FALSE, (LPARAM)Loc::T("search_ph").c_str());

    for (int i = 0; i < 5; ++i) {
        RectF r = P_.M(L.combo[i]);
        LONG_PTR cx = GetWindowLongPtrW(hCombo_[i], GWL_EXSTYLE);
        if (P_.rtl) cx |= WS_EX_LAYOUTRTL; else cx &= ~(LONG_PTR)WS_EX_LAYOUTRTL;
        SetWindowLongPtrW(hCombo_[i], GWL_EXSTYLE, cx);
        // the height given here is the height of the dropped-down list; the closed control shrinks to one row
        SetWindowPos(hCombo_[i], nullptr, (int)r.X, (int)r.Y, (int)r.Width, (int)S(300), SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
}

void FindDonationsPage::FillCombo(int i) {
    std::vector<std::wstring> v;
    switch (i) {
    case 0: v = { Loc::T("all_cat"), Loc::T("cat_food"), Loc::T("cat_clothes"), Loc::T("cat_books"),
                  Loc::T("cat_furniture"), Loc::T("cat_blankets"), Loc::T("cat_appliances") }; break;
    case 1: v.push_back(Loc::T("all_gov"));
        for (const Gov& g : Governorates()) v.push_back(GovName(g.key)); break;
    case 2: v.push_back(Loc::T("all_area"));
        for (auto& a : areas_) v.push_back(a); break;
    case 3: v = { Loc::T("all_status"), Loc::T("status_available"), Loc::T("status_reserved"), Loc::T("status_completed") }; break;
    case 4: v = { Loc::T("sort_newest"), Loc::T("sort_oldest"), Loc::T("sort_qty_desc"), Loc::T("sort_qty_asc"),
                  Loc::T("sort_name"), Loc::T("sort_expiry") }; break;
    }
    HWND c = hCombo_[i];
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    for (auto& s : v) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)s.c_str());
    if (sel_[i] < 0 || sel_[i] >= (int)v.size()) sel_[i] = 0;
    SendMessageW(c, CB_SETCURSEL, (WPARAM)sel_[i], 0);
    if (i == 2) EnableWindow(c, sel_[1] > 0);          // the area list needs a governorate first
}

void FindDonationsPage::FillCombos() { for (int i = 0; i < 5; ++i) FillCombo(i); }

void FindDonationsPage::ReadFilters() {
    query_.category = kCatKeys[std::min(sel_[0], 6)];
    query_.governorate = (sel_[1] > 0 && sel_[1] <= (int)Governorates().size()) ? Governorates()[sel_[1] - 1].key : L"";
    query_.area = (sel_[2] > 0 && sel_[2] <= (int)areas_.size()) ? areas_[sel_[2] - 1] : L"";
    query_.status = kStatusKeys[std::min(sel_[3], 3)];
    query_.sort = sel_[4];
}

void FindDonationsPage::OnFilterChanged(int i) {
    if (i == 1) {                                   // governorate changed: reload its areas
        sel_[2] = 0; areas_.clear(); FillCombo(2);
        if (sel_[1] > 0) LoadAreasAsync();
    }
    ReadFilters();
    query_.page = 0; scrollY_ = 0;
    Fetch();
}

void FindDonationsPage::ApplySearch() {
    wchar_t buf[128] = {};
    GetWindowTextW(hSearch_, buf, 128);
    query_.search = buf;
    query_.page = 0; scrollY_ = 0;
    Fetch();
}

void FindDonationsPage::ResetFilters() {
    SetWindowTextW(hSearch_, L"");
    int d[5] = { 0, 0, 0, 1, 0 };
    for (int i = 0; i < 5; ++i) sel_[i] = d[i];
    areas_.clear(); ++areaSeq_;
    FillCombos();
    query_ = DonationQuery();
    ReadFilters();
    scrollY_ = 0;
    Fetch();
}

void FindDonationsPage::ApplyTheme() {
    if (hWhite_) DeleteObject(hWhite_);
    hWhite_ = CreateSolidBrush(Theme::Rgb(Theme::Card));
    bool dark = Theme::IsDark();
    if (hSearch_) SetWindowTheme(hSearch_, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
    for (HWND c : hCombo_) if (c) SetWindowTheme(c, dark ? L"DarkMode_CFD" : nullptr, nullptr);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, TRUE);
}

void FindDonationsPage::Open(const std::wstring& initialSearch) {
    P_.rtl = Loc::IsRtl();
    int d[5] = { 0, 0, 0, 1, 0 };
    for (int i = 0; i < 5; ++i) sel_[i] = d[i];
    areas_.clear(); ++areaSeq_;
    FillCombos();                                   // also re-translates the lists
    PositionControls();
    SetWindowTextW(hSearch_, initialSearch.c_str());
    query_ = DonationQuery();
    query_.search = initialSearch;
    ReadFilters();
    scrollY_ = 0;
    Fetch();
}

void FindDonationsPage::Fetch() {
    loading_ = true;
    size_t seq = ++seq_;
    Session s = Session::Get();
    DonationQuery q = query_;
    HWND h = hwnd_;
    std::thread([s, q, h, seq] {
        auto* r = new DonationPage(SearchDonations(s, q));
        if (!PostMessageW(h, WM_APP_RESULT, (WPARAM)seq, (LPARAM)r)) delete r;
        }).detach();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void FindDonationsPage::LoadAreasAsync() {
    if (sel_[1] <= 0 || sel_[1] > (int)Governorates().size()) return;
    std::wstring gov = Governorates()[sel_[1] - 1].key;
    size_t seq = ++areaSeq_;
    Session s = Session::Get();
    HWND h = hwnd_;
    std::thread([s, gov, h, seq] {
        auto* v = new std::vector<std::wstring>(LoadAreas(s, gov));
        if (!PostMessageW(h, WM_APP_AREAS, (WPARAM)seq, (LPARAM)v)) delete v;
        }).detach();
}

// ---------------------------------------------------------------- hit testing
void FindDonationsPage::AddHit(int id, RectF r, bool scrollable) {
    if (scrollable) {
        if (r.Y < headerH_) { r.Height -= (headerH_ - r.Y); r.Y = headerH_; }
        if (r.Y + r.Height > H_) r.Height = H_ - r.Y;
        if (r.Height <= 0) return;
    }
    hits_.push_back({ id, P_.M(r) });
}
int FindDonationsPage::HitTest(POINT p) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it)
        if (it->r.Contains((REAL)p.x, (REAL)p.y)) return it->id;
    return 0;
}
void FindDonationsPage::UpdateHover() {
    int id = HitTest(mouse_);
    if (id != hover_) { hover_ = id; InvalidateRect(hwnd_, nullptr, FALSE); }
}

void FindDonationsPage::Activate(int id) {
    switch (id) {
    case ID_BACK:   if (onBack) onBack(); return;
    case ID_SEARCH: ApplySearch(); return;
    case ID_RESET:  ResetFilters(); return;
    case ID_PREV:   if (query_.page > 0) { --query_.page; scrollY_ = 0; Fetch(); } return;
    case ID_NEXT:   if (query_.page + 1 < Pages()) { ++query_.page; scrollY_ = 0; Fetch(); } return;
    }
    if (id >= ID_CARD && id < ID_CARD + 100) {
        size_t i = (size_t)(id - ID_CARD);
        if (i < result_.items.size() && onNavigate) onNavigate(PageId::DonationDetails, result_.items[i].id);
    }
}

// ---------------------------------------------------------------- painting
void FindDonationsPage::OnPaint(HDC hdc) {
    RECT rc; GetClientRect(hwnd_, &rc);
    W_ = (float)rc.right; H_ = (float)rc.bottom; P_.width = W_;
    if (W_ < 1 || H_ < 1) return;
    float sc = GetDpiForWindow(hwnd_) / 96.0f;
    if (sc != P_.scale) { P_.scale = sc; BuildFonts(); PositionControls(); }
    if (P_.rtl != Loc::IsRtl()) { P_.rtl = Loc::IsRtl(); PositionControls(); }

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

        Lay L = Compute();
        headerH_ = L.headerH;
        contentH_ = DrawContent(g, L);
        maxScroll_ = std::max(0.f, contentH_ - (H_ - L.headerH));
        DrawHeader(g, L);
        DrawScrollbar(g);
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);

    if (scrollY_ > maxScroll_) { scrollY_ = maxScroll_; InvalidateRect(hwnd_, nullptr, FALSE); }
    int hv = HitTest(mouse_);
    if (hv != hover_) { hover_ = hv; InvalidateRect(hwnd_, nullptr, FALSE); }
}

void FindDonationsPage::Button(Graphics& g, int id, RectF r, const wchar_t* glyph, const std::wstring& text, bool primary, bool enabled) {
    bool hv = enabled && hover_ == id;
    Color fill = !enabled ? Theme::HoverBg : primary ? (hv ? Theme::DeepLight : Theme::Deep) : (hv ? Theme::HoverBg : Theme::Card);
    Color fg = !enabled ? Alpha(Theme::Muted, 150) : primary ? Theme::White : Theme::Teal;
    float rad = r.Height / 2;
    if (enabled) P_.ShadowRR(g, r, rad);
    P_.FillRR(g, r, rad, fill);
    if (!primary) P_.StrokeRR(g, r, rad, enabled ? Theme::Border : Theme::HoverBg);
    P_.Icon(g, glyph, *fIcon_, primary ? Theme::Gold : fg, RectF(r.X + S(10), r.Y, S(32), r.Height));
    P_.Txt(g, text, *fBodyB_, fg, RectF(r.X + S(44), r.Y, r.Width - S(54), r.Height));
    if (enabled) AddHit(id, r, false);
}

void FindDonationsPage::DrawHeader(Graphics& g, const Lay& L) {
    SolidBrush bg(Theme::Bg);
    g.FillRectangle(&bg, 0.f, 0.f, W_, L.headerH);
    if (scrollY_ > 1) { Pen p(Theme::Border, 1.f); g.DrawLine(&p, 0.f, L.headerH - 1, W_, L.headerH - 1); }

    // Back to Home
    {
        bool hv = hover_ == ID_BACK;
        P_.ShadowRR(g, L.back, S(22));
        P_.FillRR(g, L.back, S(22), hv ? Theme::HoverBg : Theme::Card);
        P_.StrokeRR(g, L.back, S(22), Theme::Border);
        P_.Icon(g, P_.rtl ? L"\uE72A" : L"\uE72B", *fIcon_, Theme::Teal, RectF(L.back.X + S(10), L.back.Y, S(30), L.back.Height));
        P_.Txt(g, Loc::T("back_home"), *fBodyB_, Theme::Teal, RectF(L.back.X + S(44), L.back.Y, L.back.Width - S(54), L.back.Height));
        AddHit(ID_BACK, L.back, false);
    }
    // Page title
    P_.Circle(g, L.titleIcon, Alpha(Theme::Gold, 70));
    P_.Icon(g, L"\uE721", *fIconL_, Theme::Teal, L.titleIcon);
    P_.Txt(g, Loc::T("nav_find"), *fTitle_, Theme::Teal, L.title);

    // Search bar (the real EDIT control sits on top) + Search button
    P_.ShadowRR(g, L.searchBar, S(24));
    P_.FillRR(g, L.searchBar, S(24), Theme::Card);
    P_.StrokeRR(g, L.searchBar, S(24), Theme::Border);
    P_.Icon(g, L"\uE721", *fIcon_, Theme::Muted, RectF(L.searchBar.X + S(10), L.searchBar.Y, S(36), L.searchBar.Height));
    Button(g, ID_SEARCH, L.searchBtn, L"\uE721", Loc::T("search_btn"), true);

    // filter captions + Reset button (the combo boxes are native controls)
    for (int i = 0; i < 5; ++i) P_.Txt(g, Loc::T(kLabelKeys[i]), *fSmallB_, Theme::Muted, L.label[i]);
    Button(g, ID_RESET, L.reset, L"\uE72C", Loc::T("reset"), false);
}

float FindDonationsPage::DrawContent(Graphics& g, const Lay& L) {
    const float pad = S(32), gap = S(16), cw = W_ - 2 * pad;
    float y = L.headerH + S(10) - scrollY_;

    // results counter
    std::wstring counter = loading_ ? Loc::T("loading") : (result_.ok ? Loc::T("results_count", std::to_wstring(result_.total)) : L"");
    P_.Txt(g, counter, *fBodyB_, Theme::Teal, RectF(pad, y, cw, S(30)));
    y += S(42);

    // donation cards
    int n = (int)result_.items.size();
    if (n == 0) {
        RectF r(pad, y, cw, S(150));
        P_.FillRR(g, r, S(18), Theme::Card); P_.StrokeRR(g, r, S(18), Theme::Border);
        std::wstring msg = loading_ ? Loc::T("loading") : (!result_.ok && !result_.error.empty() ? Loc::T("offline") : Loc::T("no_results"));
        P_.Txt(g, msg, *fBody_, Theme::Muted, r, 1);
        y += S(150) + S(8);
    }
    else {
        int cols = std::max(1, (int)((cw + gap) / (S(250) + gap)));
        float cwid = (cw - gap * (cols - 1)) / cols, ch = S(348);
        for (int i = 0; i < n; ++i)
            DrawCard(g, RectF(pad + (i % cols) * (cwid + gap), y + (i / cols) * (ch + gap), cwid, ch), i);
        y += ((n + cols - 1) / cols) * (ch + gap) - gap + S(8);
    }

    // pagination
    if (result_.ok && result_.total > 0) {
        y += S(20);
        float bw = S(140), lw = S(170), bh = S(44), g2 = S(12);
        float x0 = pad + (cw - (bw * 2 + lw + g2 * 2)) / 2;
        int cur = query_.page, pages = Pages();
        Button(g, ID_PREV, RectF(x0, y, bw, bh), P_.rtl ? L"\uE72A" : L"\uE72B", Loc::T("prev"), false, cur > 0);
        P_.Txt(g, Loc::T("page_of", std::to_wstring(cur + 1), std::to_wstring(pages)), *fBodyB_, Theme::Text,
            RectF(x0 + bw + g2, y, lw, bh), 1);
        Button(g, ID_NEXT, RectF(x0 + bw + lw + 2 * g2, y, bw, bh), P_.rtl ? L"\uE72B" : L"\uE72A", Loc::T("next"), false, cur + 1 < pages);
        y += bh;
    }
    y += S(32);
    return y + scrollY_;
}

void FindDonationsPage::DrawCard(Graphics& g, RectF r, int idx) {
    const DonationItem& d = result_.items[idx];
    const CatInfo& ci = Cat(d.category);
    bool hv = hover_ == ID_CARD + idx;
    P_.ShadowRR(g, r, S(18)); P_.FillRR(g, r, S(18), Theme::Card);
    if (hv) P_.StrokeRR(g, r, S(18), Alpha(Theme::Teal, 120), S(1.5f));

    // image (or coloured placeholder)
    {
        GraphicsPath p; Painter::RRPath(p, P_.M(r), S(18)); g.SetClip(&p);
        RectF img(r.X, r.Y, r.Width, S(140));
        RectF mi = P_.M(img);
        if (idx < (int)images_.size() && images_[idx]) Painter::DrawCover(g, images_[idx].get(), mi);
        else {
            LinearGradientBrush br(mi, ci.color, Mix(ci.color, Theme::White, 0.5f), LinearGradientModeVertical);
            g.FillRectangle(&br, mi);
            P_.Circle(g, RectF(r.X + r.Width - S(80), r.Y - S(30), S(130), S(130)), Alpha(Theme::White, 40));
            P_.Icon(g, ci.emoji, *fEmoji_, Alpha(Theme::White, 240), img);
        }
        g.ResetClip();
    }
    // status badge on the image
    {
        std::wstring st = StatusText(d.status);
        RectF bb; g.MeasureString(st.c_str(), -1, fSmallB_.get(), PointF(0, 0), &bb);
        float w = bb.Width + S(22);
        RectF chip(r.GetRight() - w - S(10), r.Y + S(10), w, S(24));
        P_.FillRR(g, chip, S(12), StatusColor(d.status));
        P_.Txt(g, st, *fSmallB_, Theme::White, chip, 1);
    }
    // category chip
    {
        std::wstring cat = Loc::T(ci.locKey);
        RectF bb; g.MeasureString(cat.c_str(), -1, fSmallB_.get(), PointF(0, 0), &bb);
        RectF chip(r.X + S(14), r.Y + S(150), std::min(bb.Width + S(24), r.Width - S(28)), S(24));
        P_.FillRR(g, chip, S(12), Alpha(ci.color, 38));
        P_.Txt(g, cat, *fSmallB_, ci.color, chip, 1);
    }
    // name, quantity, location, expiry
    P_.Txt(g, d.title, *fCard_, Theme::Text, RectF(r.X + S(14), r.Y + S(180), r.Width - S(28), S(26)));
    P_.Circle(g, RectF(r.X + S(16), r.Y + S(216), S(8), S(8)), Theme::Gold);
    P_.Txt(g, Loc::T("qty") + L": " + std::to_wstring(d.quantity), *fSmall_, Theme::Muted, RectF(r.X + S(32), r.Y + S(208), r.Width - S(46), S(24)));

    std::wstring loc = d.area;
    if (!d.governorate.empty()) loc += (loc.empty() ? L"" : L", ") + GovName(d.governorate);
    if (loc.empty()) loc = d.city;
    P_.Icon(g, L"\uE707", *fSmall_, Theme::Olive, RectF(r.X + S(11), r.Y + S(232), S(18), S(24)));
    P_.Txt(g, loc, *fSmall_, Theme::Muted, RectF(r.X + S(32), r.Y + S(232), r.Width - S(46), S(24)));

    if (d.category == L"food" && !d.expiry.empty()) {            // expiration date: food only
        int days = DaysUntil(d.expiry);
        Color c = days <= 3 ? Theme::Danger : Theme::Muted;
        std::wstring t = days < 0 ? Loc::T("expired") : Loc::T("expires", d.expiry.substr(0, 10));
        P_.Icon(g, L"\uE787", *fSmall_, c, RectF(r.X + S(11), r.Y + S(256), S(18), S(24)));
        P_.Txt(g, t, days <= 3 ? *fSmallB_ : *fSmall_, c, RectF(r.X + S(32), r.Y + S(256), r.Width - S(46), S(24)));
    }

    // View Details
    RectF bt(r.X + S(14), r.GetBottom() - S(14) - S(38), r.Width - S(28), S(38));
    P_.FillRR(g, bt, S(12), hv ? Theme::Deep : Theme::Card);
    P_.StrokeRR(g, bt, S(12), Theme::Teal, S(1.5f));
    P_.Txt(g, Loc::T("details"), *fBodyB_, hv ? Theme::White : Theme::Teal, bt, 1);
    AddHit(ID_CARD + idx, r, true);
}

void FindDonationsPage::DrawScrollbar(Graphics& g) {
    if (maxScroll_ <= 0) return;
    float top = headerH_ + S(6), track = H_ - top - S(6);
    float th = std::max(S(40), track * (H_ - headerH_) / contentH_);
    float ty = top + (track - th) * (scrollY_ / maxScroll_);
    P_.FillRR(g, RectF(W_ - S(8), ty, S(5), th), S(2.5f), Alpha(Theme::Teal, 90));
}