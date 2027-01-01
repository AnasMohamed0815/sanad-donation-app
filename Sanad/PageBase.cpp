#include "PageBase.h"
#include "Resources.h"
#include <cmath>
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")
#include <cwctype>

using namespace Gdiplus;

// ===================================================================== free helpers
std::unique_ptr<Bitmap> BitmapFromBytes(const std::vector<char>& b) {
    if (b.empty()) return nullptr;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, b.size());
    if (!hg) return nullptr;
    void* p = GlobalLock(hg); memcpy(p, b.data(), b.size()); GlobalUnlock(hg);
    IStream* st = nullptr;
    if (CreateStreamOnHGlobal(hg, TRUE, &st) != S_OK) { GlobalFree(hg); return nullptr; }
    std::unique_ptr<Bitmap> out;
    {
        Bitmap src(st);
        if (src.GetLastStatus() == Ok) {      // copy so the bitmap no longer depends on the stream
            out.reset(new Bitmap((INT)src.GetWidth(), (INT)src.GetHeight(), PixelFormat32bppPARGB));
            Graphics g(out.get());
            g.DrawImage(&src, 0, 0, (INT)src.GetWidth(), (INT)src.GetHeight());
        }
    }
    st->Release();
    return out;
}

Color StatusColor(const std::wstring& k) {
    if (k == L"available" || k == L"accepted" || k == L"approved" || k == L"received" || k == L"completed" || k == L"active") return Theme::Olive;
    if (k == L"pending") return Theme::Gold;
    if (k == L"reserved") return Theme::Teal;
    if (k == L"rejected" || k == L"cancelled" || k == L"blocked" || k == L"expired") return Theme::Danger;
    return Theme::Muted;
}
static std::wstring Lookup(const char* prefix, const std::wstring& k) {
    std::string n = prefix;
    for (wchar_t c : k) n += (char)c;
    return Loc::Strings().count(n) ? Loc::T(n.c_str()) : k;
}
std::wstring StatusText(const std::wstring& k) { return Lookup("status_", k); }
std::wstring LookupText(const char* prefix, const std::wstring& k) { return k.empty() ? std::wstring(L"-") : Lookup(prefix, k); }
std::wstring CatText(const std::wstring& k) { return k.empty() ? L"-" : Lookup("cat_", k); }
std::wstring ShortId(const std::wstring& id) { return L"#" + (id.size() > 8 ? id.substr(0, 8) : id); }
std::wstring DateOnly(const std::wstring& s) { return s.size() >= 10 ? s.substr(0, 10) : s; }
std::wstring DateTimeShort(const std::wstring& s) { return s.size() >= 16 ? s.substr(0, 10) + L" " + s.substr(11, 5) : s; }
std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? L"" : s.substr(a, b - a + 1);
}
bool IsUuidStr(const std::wstring& s) {
    if (s.size() != 36) return false;
    for (wchar_t c : s) if (!(iswxdigit(c) || c == L'-')) return false;
    return true;
}

// ===================================================================== window plumbing
bool PageBase::Register(HINSTANCE hInst) {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = Proc; wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SanadPage";
    return RegisterClassExW(&wc) != 0;
}

HWND PageBase::Create(HWND parent, HINSTANCE hInst) {
    hInst_ = hInst;
    hWhite_ = CreateSolidBrush(Theme::Rgb(Theme::Card));
    hBg_ = CreateSolidBrush(Theme::Rgb(Theme::Bg));
    hwnd_ = CreateWindowExW(0, L"SanadPage", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 100, 100,
        parent, nullptr, hInst, this);
    BuildFonts();
    OnCreate();
    ApplyTheme();
    return hwnd_;
}

PageBase::~PageBase() {
    if (hFont_) DeleteObject(hFont_);
    if (hWhite_) DeleteObject(hWhite_);
    if (hBg_) DeleteObject(hBg_);
}

LRESULT CALLBACK PageBase::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    PageBase* self;
    if (m == WM_NCCREATE) {
        self = (PageBase*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = h;
    }
    else self = (PageBase*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return self ? self->Msg(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK PageBase::EditSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    bool multi = (GetWindowLongPtrW(h, GWL_STYLE) & ES_MULTILINE) != 0;      // Enter inserts a new line in text areas
    if (!multi && m == WM_KEYDOWN && w == VK_RETURN) { PostMessageW(GetParent(h), WM_APP + 4, 0, (LPARAM)h); return 0; }
    if (!multi && m == WM_CHAR && w == VK_RETURN) return 0;
    return DefSubclassProc(h, m, w, l);
}

void PageBase::BuildFonts() {
    scale_ = GetDpiForWindow(hwnd_) / 96.f;
    P_.scale = scale_;
    auto mk = [&](const wchar_t* fam, float px, int st) { return std::make_unique<Font>(fam, px * scale_, st, UnitPixel); };
    fTitle_ = mk(L"Segoe UI", 26, FontStyleBold);
    fH2_ = mk(L"Segoe UI", 17, FontStyleBold);
    fBody_ = mk(L"Segoe UI", 14, FontStyleRegular);
    fBodyB_ = mk(L"Segoe UI", 14, FontStyleBold);
    fSmall_ = mk(L"Segoe UI", 12, FontStyleRegular);
    fSmallB_ = mk(L"Segoe UI", 12, FontStyleBold);
    fNum_ = mk(L"Segoe UI", 26, FontStyleBold);
    fIcon_ = mk(L"Segoe MDL2 Assets", 16, FontStyleRegular);
    fIconL_ = mk(L"Segoe MDL2 Assets", 22, FontStyleRegular);
    if (hFont_) DeleteObject(hFont_);
    hFont_ = CreateFontW(-(int)(14 * scale_), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    for (auto& c : ctls_) SendMessageW(c.h, WM_SETFONT, (WPARAM)hFont_, TRUE);
}

void PageBase::ApplyLang() {
    P_.rtl = Loc::IsRtl();
    for (auto& c : ctls_) {
        LONG_PTR ex = GetWindowLongPtrW(c.h, GWL_EXSTYLE), f = WS_EX_RIGHT | WS_EX_RTLREADING;
        ex = P_.rtl ? (ex | f) : (ex & ~f);
        SetWindowLongPtrW(c.h, GWL_EXSTYLE, ex);
        SetWindowPos(c.h, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        c.last = RECT{ 0, 0, 0, 0 };
    }
}

void PageBase::ResetCtls() {
    for (auto& cc : ctls_) { ShowWindow(cc.h, SW_HIDE); cc.vis = false; cc.last = RECT{ 0, 0, 0, 0 }; }
    placed_.clear();
}

void PageBase::ApplyTheme() {
    if (hWhite_) DeleteObject(hWhite_);
    if (hBg_) DeleteObject(hBg_);
    hWhite_ = CreateSolidBrush(Theme::Rgb(Theme::Card));
    hBg_ = CreateSolidBrush(Theme::Rgb(Theme::Bg));
    bool dark = Theme::IsDark();
    for (auto& cc : ctls_) {
        wchar_t cls[32] = {}; GetClassNameW(cc.h, cls, 32);
        bool edit = !_wcsicmp(cls, L"Edit");
        SetWindowTheme(cc.h, dark ? (edit ? L"DarkMode_Explorer" : L"DarkMode_CFD") : nullptr, nullptr);
        SendMessageW(cc.h, WM_THEMECHANGED, 0, 0);
    }
    Invalidate();
}

void PageBase::Open() {
    ResetCtls();
    scrollY_ = 0; hover_ = pressed_ = 0;
    ApplyLang(); OnLang(); OnOpen();
    Invalidate();
}

void PageBase::Async(std::function<std::function<void()>()> work, bool latest) {
    size_t tok = latest ? ++latestTok_ : 0;
    HWND h = hwnd_;
    std::thread([h, tok, latest, work = std::move(work)] {
        auto* apply = new std::function<void()>(work());
        if (!PostMessageW(h, latest ? WM_APP + 1 : WM_APP + 2, (WPARAM)tok, (LPARAM)apply)) delete apply;
    }).detach();
}

void PageBase::Toast(const std::wstring& t, bool err) {
    toast_ = t; toastErr_ = err;
    SetTimer(hwnd_, 1, 3200, nullptr);
    Invalidate();
}

bool PageBase::Confirm(const std::wstring& t) {
    return MessageBoxW(GetAncestor(hwnd_, GA_ROOT), t.c_str(), L"Sanad",
        MB_YESNO | MB_ICONQUESTION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0)) == IDYES;
}

std::wstring PageBase::GetText(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring s((size_t)n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize((size_t)n);
    return s;
}

// ===================================================================== native controls that scroll with the page
HWND PageBase::AddEdit(int flags, int maxLen) {
    DWORD st = WS_CHILD;
    if (flags & EF_MULTILINE) st |= ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL; else st |= ES_AUTOHSCROLL;
    if (flags & EF_PASSWORD) { st |= ES_PASSWORD; if (maxLen == 120) maxLen = 64; }
    if (flags & EF_NUMBER) st |= ES_NUMBER;
    HWND h = CreateWindowExW(0, L"EDIT", L"", st, 0, 0, 10, 10, hwnd_, nullptr, hInst_, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)hFont_, TRUE);
    SendMessageW(h, EM_LIMITTEXT, maxLen, 0);
    SetWindowSubclass(h, EditSub, 1, 0);
    ctls_.push_back({ h, RECT{ 0, 0, 0, 0 }, false, false });
    return h;
}

HWND PageBase::AddDate() {
    HWND h = CreateWindowExW(0, DATETIMEPICK_CLASSW, L"", WS_CHILD | DTS_SHORTDATECENTURYFORMAT, 0, 0, 10, 10, hwnd_, nullptr, hInst_, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)hFont_, TRUE);
    ctls_.push_back({ h, RECT{ 0, 0, 0, 0 }, false, false });
    return h;
}

HWND PageBase::AddCombo() {
    HWND h = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 0, 10, 10,
        hwnd_, nullptr, hInst_, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)hFont_, TRUE);
    ctls_.push_back({ h, RECT{ 0, 0, 0, 0 }, false, true });
    return h;
}

void PageBase::Place(HWND h, RectF r) {
    RectF m = P_.M(r);
    float top = m.Y + HdrH() - scrollY_;
    placed_[h] = RECT{ (LONG)lroundf(m.X), (LONG)lroundf(top), (LONG)lroundf(m.X + m.Width), (LONG)lroundf(top + m.Height) };
}

void PageBase::ApplyPlacement() {
    float hh = HdrH();
    struct Op { HWND h; RECT r; bool show, move, combo; };
    std::vector<Op> ops;
    for (auto& cc : ctls_) {
        auto it = placed_.find(cc.h);
        bool show = false; RECT r = {};
        if (it != placed_.end()) { r = it->second; show = r.top >= hh && r.bottom <= H_; }
        if (show) {
            bool move = !EqualRect(&r, &cc.last), reveal = !cc.vis;
            if (move || reveal) ops.push_back({ cc.h, r, true, move, cc.combo });
            cc.last = r; cc.vis = true;
        }
        else if (cc.vis) { ops.push_back({ cc.h, r, false, false, false }); cc.vis = false; }
    }
    if (ops.empty()) return;
    HDWP dwp = BeginDeferWindowPos((int)ops.size());
    for (auto& o : ops) {
        UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS;
        if (!o.show) { if (dwp) dwp = DeferWindowPos(dwp, o.h, nullptr, 0, 0, 0, 0, fl | SWP_NOMOVE | SWP_NOSIZE | SWP_HIDEWINDOW); else ShowWindow(o.h, SW_HIDE); continue; }
        int w = o.r.right - o.r.left, hgt = o.combo ? (int)S(260) : o.r.bottom - o.r.top;
        if (dwp) dwp = DeferWindowPos(dwp, o.h, nullptr, o.r.left, o.r.top, w, hgt, fl | SWP_SHOWWINDOW);
        else SetWindowPos(o.h, nullptr, o.r.left, o.r.top, w, hgt, fl | SWP_SHOWWINDOW);
    }
    if (dwp) EndDeferWindowPos(dwp);
    for (auto& o : ops) if (o.show && o.combo) SendMessageW(o.h, CB_SETITEMHEIGHT, (WPARAM)-1, (LPARAM)(o.r.bottom - o.r.top - 6));
}

void PageBase::Field(Graphics& g, HWND e, RectF box, float rightPad, bool multiline) {
    bool foc = GetFocus() == e, ro = (GetWindowLongPtrW(e, GWL_STYLE) & ES_READONLY) != 0;
    P_.FillRR(g, box, S(10), ro ? Theme::Bg : Theme::Card);
    P_.StrokeRR(g, box, S(10), foc ? Theme::Gold : Theme::Border, foc ? 2.f : 1.f);
    if (multiline) Place(e, RectF(box.X + S(12), box.Y + S(10), box.Width - S(24) - rightPad, box.Height - S(20)));
    else Place(e, RectF(box.X + S(12), box.Y + (box.Height - S(20)) / 2, box.Width - S(24) - rightPad, S(20)));
}

// ===================================================================== messages
LRESULT PageBase::Msg(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_SHOWWINDOW: if (w) { ResetCtls(); Invalidate(); } break;       // never show native controls at stale positions
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); OnPaint(dc); EndPaint(h, &ps); return 0; }
    case WM_SIZE: Invalidate(); return 0;
    case WM_DPICHANGED_AFTERPARENT: BuildFonts(); Invalidate(); return 0;
    case WM_MOUSEMOVE: {
        mouse_ = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        if (!tracking_) { TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking_ = true; }
        int id = HitTest(mouse_);
        if (id != hover_) { hover_ = id; Invalidate(); }
        return 0;
    }
    case WM_MOUSELEAVE: tracking_ = false; hover_ = 0; mouse_ = { -1, -1 }; Invalidate(); return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT && hover_) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_LBUTTONDOWN:
        SetFocus(h);
        pressed_ = HitTest({ GET_X_LPARAM(l), GET_Y_LPARAM(l) });
        SetCapture(h); Invalidate(); return 0;
    case WM_LBUTTONUP: {
        ReleaseCapture();
        int id = HitTest({ GET_X_LPARAM(l), GET_Y_LPARAM(l) }), pr = pressed_;
        pressed_ = 0; Invalidate();
        if (id && id == pr) {
            if (id == 1) { if (onBack) onBack(); }
            else if (id == 2) OnRefresh();
            else OnHit(id);
        }
        return 0;
    }
    case WM_MOUSEWHEEL:
        scrollY_ -= (float)GET_WHEEL_DELTA_WPARAM(w) / 120.f * S(64.f);
        scrollY_ = std::max(0.f, std::min(scrollY_, maxScroll_));
        Invalidate(); UpdateWindow(h); return 0;
    case WM_COMMAND: {
        int code = HIWORD(w); HWND c = (HWND)l;
        if (!c) break;
        if (code == CBN_SELCHANGE) { OnCombo(c); Invalidate(); }
        else if (code == EN_CHANGE) { OnEdit(c); Invalidate(); }
        else if (code == EN_SETFOCUS || code == EN_KILLFOCUS) Invalidate();
        return 0;
    }
    case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC: case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)w;
        bool ro = (GetWindowLongPtrW((HWND)l, GWL_STYLE) & ES_READONLY) != 0;
        SetTextColor(dc, Theme::Rgb(Theme::Text));
        SetBkColor(dc, Theme::Rgb(ro ? Theme::Bg : Theme::Card));
        return (LRESULT)(ro ? hBg_ : hWhite_);
    }
    case WM_TIMER: if (w == 1) { KillTimer(h, 1); toast_.clear(); Invalidate(); } return 0;
    case WM_APP + 1: case WM_APP + 2: {
        std::unique_ptr<std::function<void()>> p((std::function<void()>*)l);
        if (m == WM_APP + 2 || (size_t)w == latestTok_) (*p)();
        return 0;
    }
    case WM_APP + 4: OnEnter((HWND)l); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ===================================================================== painting
void PageBase::AddHit(int id, RectF r, bool scroll) { hits_.push_back({ id, P_.M(r), scroll }); }

int PageBase::HitTest(POINT p) const {
    float hh = HdrH();
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        float y = (float)p.y;
        if (it->scroll) { if (p.y < hh) continue; y = p.y - hh + scrollY_; }
        if (it->r.Contains((float)p.x, y)) return it->id;
    }
    return 0;
}

void PageBase::OnPaint(HDC hdc) {
    RECT rc; GetClientRect(hwnd_, &rc);
    W_ = (float)rc.right; H_ = (float)rc.bottom;
    if (W_ < 2 || H_ < 2) return;
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.Clear(Theme::Bg);
        P_.scale = scale_; P_.width = W_; P_.rtl = Loc::IsRtl();
        hits_.clear(); placed_.clear();
        DrawFixed(g);
        scrollY_ = std::max(0.f, std::min(scrollY_, maxScroll_));

        float hh = HdrH();
        g.SetClip(RectF(0, hh, W_, H_ - hh));
        g.TranslateTransform(0, hh - scrollY_);
        float bottom = DrawBody(g, S(24));
        g.ResetTransform(); g.ResetClip();
        contentH_ = bottom + S(32);
        float nm = std::max(0.f, contentH_ - (H_ - hh));
        bool changed = nm != maxScroll_;
        maxScroll_ = nm;

        DrawHeader(g);
        DrawScrollbar(g);
        DrawToast(g);
        if (changed) Invalidate();
    }
    ApplyPlacement();                                         // move the native edits / combos first, then show the new frame
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
    int nh = HitTest(mouse_);
    if (nh != hover_) { hover_ = nh; Invalidate(); }
}

void PageBase::FillR(Graphics& g, RectF r, const Color& c) { SolidBrush b(c); g.FillRectangle(&b, P_.M(r)); }

void PageBase::Card(Graphics& g, RectF r) {
    P_.ShadowRR(g, r, S(14));
    P_.FillRR(g, r, S(14), Theme::Card);
    P_.StrokeRR(g, r, S(14), Theme::Border);
}

float PageBase::TextW(Graphics& g, const std::wstring& s, const Font& f) {
    RectF b; g.MeasureString(s.c_str(), -1, &f, PointF(0, 0), &b);
    return b.Width;
}

void PageBase::DrawHeader(Graphics& g) {
    if (!ShowHeader()) return;
    float hh = HdrH(), rw = S(180);
    FillR(g, RectF(0, 0, W_, hh), Theme::Bg);
    FillR(g, RectF(0, hh - 3, W_, 3), Theme::Gold);
    Btn(g, 1, RectF(S(32), S(19), S(190), S(42)), L"\xE72B", Tr(BackKey()), 1, true, false);
    if (ShowRefresh()) Btn(g, 2, RectF(W_ - S(32) - rw, S(19), rw, S(42)), L"\xE72C", Tr(RefreshKey()), 0, true, false);
    P_.Txt(g, Tr(TitleKey()), *fTitle_, Theme::Teal, RectF(S(244), 0, W_ - S(244) - rw - S(64), hh), 0);
}

void PageBase::DrawScrollbar(Graphics& g) {
    if (maxScroll_ <= 0) return;
    float hh = HdrH(), track = H_ - hh - S(16), th = std::max(S(40), track * (H_ - hh) / contentH_);
    float ty = hh + S(8) + (track - th) * (scrollY_ / maxScroll_);
    P_.FillRR(g, RectF(W_ - S(10), ty, S(5), th), S(2.5f), Theme::Alpha(Theme::Teal, 90));
}

void PageBase::DrawToast(Graphics& g) {
    if (toast_.empty()) return;
    float tw = std::min(W_ - S(80), TextW(g, toast_, *fBodyB_) + S(56)), th = S(46);
    RectF r((W_ - tw) / 2, H_ - S(86), tw, th);
    P_.ShadowRR(g, r, S(14));
    P_.FillRR(g, r, S(14), toastErr_ ? Theme::Danger : Theme::Deep);
    P_.Txt(g, toast_, *fBodyB_, Theme::White, r, 1);
}

void PageBase::Btn(Graphics& g, int id, RectF r, const wchar_t* glyph, const std::wstring& text, int style, bool enabled, bool scroll) {
    if (enabled) AddHit(id, r, scroll);
    bool hov = enabled && hover_ == id, prs = hov && pressed_ == id;
    Color bg, fg, bd;
    if (!enabled) { bg = Theme::HoverBg; fg = Theme::Muted; bd = Theme::Border; }
    else if (style == 0) { bg = hov ? Theme::DeepLight : Theme::Deep; fg = Theme::White; bd = bg; }
    else if (style == 2) { bg = hov ? Theme::Danger : Theme::Card; fg = hov ? Theme::White : Theme::Danger; bd = Theme::Danger; }
    else { bg = hov ? Theme::HoverBg : Theme::Card; fg = Theme::Teal; bd = Theme::Border; }
    if (prs) r.Y += S(1);
    P_.FillRR(g, r, S(10), bg);
    if (style != 0 || !enabled) P_.StrokeRR(g, r, S(10), bd);
    float iw = glyph ? S(24) : 0.f;
    float tw = std::min(TextW(g, text, *fBodyB_) + S(4), r.Width - iw - S(12));
    float x = r.X + (r.Width - iw - tw) / 2;
    if (glyph) P_.Icon(g, glyph, *fIcon_, fg, RectF(x, r.Y, S(18), r.Height));
    P_.Txt(g, text, *fBodyB_, fg, RectF(x + iw, r.Y, tw + S(2), r.Height), 0);
}

float PageBase::Tabs(Graphics& g, int idBase, float x, float y, const std::vector<std::wstring>& names, int sel) {
    float h = S(42);
    for (size_t i = 0; i < names.size(); ++i) {
        int id = idBase + (int)i;
        float w = TextW(g, names[i], *fBodyB_) + S(44);
        RectF r(x, y, w, h);
        AddHit(id, r, true);
        bool on = (int)i == sel;
        if (on) P_.FillRR(g, r, S(12), Theme::Deep);
        else if (hover_ == id) P_.FillRR(g, r, S(12), Theme::HoverBg);
        P_.Txt(g, names[i], *fBodyB_, on ? Theme::White : Theme::Text, r, 1);
        x += w + S(8);
    }
    return x;
}

void PageBase::Pill(Graphics& g, RectF cell, const std::wstring& t, Color c) {
    float ph = S(26), pw = std::min(cell.Width, TextW(g, t, *fSmallB_) + S(26));
    RectF p(cell.X, cell.Y + (cell.Height - ph) / 2, pw, ph);
    P_.FillRR(g, p, ph / 2, Theme::Alpha(c, 34));
    P_.Txt(g, t, *fSmallB_, c, p, 1);
}

void PageBase::Stat(Graphics& g, RectF r, const wchar_t* glyph, const std::wstring& label, const std::wstring& val, Color accent) {
    Card(g, r);
    float d = S(46);
    RectF ic(r.X + S(16), r.Y + (r.Height - d) / 2, d, d);
    P_.Circle(g, ic, Theme::Alpha(accent, 38));
    P_.Icon(g, glyph, *fIconL_, accent, ic);
    float tx = ic.GetRight() + S(12), tw = r.GetRight() - tx - S(10);
    P_.Txt(g, val, *fNum_, Theme::Text, RectF(tx, r.Y + r.Height * 0.12f, tw, r.Height * 0.48f), 0);
    P_.Txt(g, label, *fSmall_, Theme::Muted, RectF(tx, r.Y + r.Height * 0.58f, tw, r.Height * 0.3f), 0);
}

float PageBase::Notice(Graphics& g, float x, float y, float w, const std::wstring& t, bool err) {
    RectF r(x, y, w, S(90));
    Card(g, r);
    P_.Txt(g, t, *fBodyB_, err ? Theme::Danger : Theme::Muted, r, 1);
    return y + S(90);
}

float PageBase::Table(Graphics& g, float x, float y, float w, const std::vector<TCol>& cols, const std::vector<TRow>& rows,
    int sel, int idBase, const std::wstring& emptyText) {
    float hdr = S(46), rh = S(50), pad = S(16);
    float bodyH = rows.empty() ? S(80) : rows.size() * rh;
    Card(g, RectF(x, y, w, hdr + bodyH));
    FillR(g, RectF(x + 1, y + 1, w - 2, hdr), Theme::HoverBg);
    float total = 0; for (auto& c : cols) total += c.w;
    float avail = w - 2 * pad;
    float cx = x + pad;
    std::vector<float> xs, ws;
    for (auto& c : cols) { float cw = avail * c.w / total; xs.push_back(cx); ws.push_back(cw); cx += cw; }
    for (size_t i = 0; i < cols.size(); ++i)
        P_.Txt(g, cols[i].title, *fSmallB_, Theme::Teal, RectF(xs[i], y, ws[i] - S(8), hdr), 0);
    if (rows.empty()) {
        P_.Txt(g, emptyText, *fBody_, Theme::Muted, RectF(x, y + hdr, w, S(80)), 1);
        return y + hdr + bodyH;
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        float ry = y + hdr + i * rh;
        int id = idBase + (int)i;
        AddHit(id, RectF(x, ry, w, rh), true);
        if (i % 2 == 1 && (int)i != sel && hover_ != id) FillR(g, RectF(x + 1, ry, w - 2, rh), Theme::Alpha(Theme::HoverBg, 90));
        if ((int)i == sel) FillR(g, RectF(x + 1, ry, w - 2, rh), Theme::Alpha(Theme::Gold, 48));
        else if (hover_ == id) FillR(g, RectF(x + 1, ry, w - 2, rh), Theme::Cream);
        if (i > 0) FillR(g, RectF(x + pad, ry, w - 2 * pad, 1), Theme::Border);
        const TRow& r = rows[i];
        for (size_t c = 0; c < cols.size() && c < r.cells.size(); ++c) {
            RectF cell(xs[c], ry, ws[c] - S(10), rh);
            if ((int)c == r.pillCol) Pill(g, cell, r.cells[c], r.pill);
            else P_.Txt(g, r.cells[c], c == 1 ? *fBodyB_ : *fBody_, Theme::Text, cell, 0);
        }
    }
    return y + hdr + bodyH;
}

void PageBase::CheckBox(Graphics& g, int id, RectF r, bool on, const std::wstring& t, float* textEnd) {
    AddHit(id, r, true);
    RectF b(r.X, r.Y + (r.Height - S(24)) / 2, S(24), S(24));
    if (on) { P_.FillRR(g, b, S(6), Theme::Deep); P_.Icon(g, L"\xE73E", *fIcon_, Theme::White, b); }
    else { P_.FillRR(g, b, S(6), Theme::Card); P_.StrokeRR(g, b, S(6), Theme::Border, 1.5f); }
    float tw = TextW(g, t, *fBody_) + S(6);
    P_.Txt(g, t, *fBody_, Theme::Text, RectF(b.GetRight() + S(10), r.Y, tw, r.Height), 0);
    if (textEnd) *textEnd = b.GetRight() + S(10) + tw;
}

std::unique_ptr<Bitmap> LoadLogoFile() {
    // 1) embedded in the .exe (Sanad.rc): works on every PC
    if (HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_LOGO), RT_RCDATA)) {
        DWORD sz = SizeofResource(nullptr, r);
        if (HGLOBAL g = LoadResource(nullptr, r)) {
            const char* data = (const char*)LockResource(g);
            if (data && sz) { std::vector<char> v(data, data + sz); if (auto bmp = BitmapFromBytes(v)) return bmp; }
        }
    }
    // 2) assets folder next to the .exe (development)
    wchar_t pth[MAX_PATH]; GetModuleFileNameW(nullptr, pth, MAX_PATH);
    std::wstring dir(pth); dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
    for (const wchar_t* name : { L"assets\\logo.png", L"assets\\sanad_logo.png" }) {
        Bitmap src((dir + name).c_str());
        if (src.GetLastStatus() == Ok)
            return std::unique_ptr<Bitmap>(src.Clone(0, 0, (INT)src.GetWidth(), (INT)src.GetHeight(), PixelFormat32bppPARGB));
    }
    return nullptr;
}

void PageBase::Link(Graphics& g, int id, RectF r, const std::wstring& t, int align) {
    AddHit(id, r, true);
    bool hov = hover_ == id;
    P_.Txt(g, t, *fBodyB_, hov ? Theme::Gold : Theme::Teal, r, align);
    if (hov) {
        float tw = TextW(g, t, *fBodyB_);
        float x = align == 1 ? r.X + (r.Width - tw) / 2 : align == 0 ? r.X : r.GetRight() - tw;
        FillR(g, RectF(x, r.Y + r.Height / 2 + S(10), tw, S(1.5f)), Theme::Gold);
    }
}

// Sidebar of the Login / Register pages (same look as the original Sanad auth designs): logo on cream, gold line, welcome texts.
float PageBase::AuthSide(Graphics& g, Bitmap* logo) {
    float sw = std::min(S(300), W_ * 0.30f);
    FillR(g, RectF(0, 0, sw, H_), Theme::Cream);
    FillR(g, RectF(sw - 1, 0, 1, H_), Theme::Border);
    float ls = std::min(S(190), sw - S(50));
    RectF lr((sw - ls) / 2, S(42), ls, ls);
    if (logo) Theme::DrawLogo(g, logo, P_.M(lr));
    else P_.Txt(g, Tr("app_name"), *fTitle_, Theme::Teal, lr, 1);
    float y = lr.GetBottom() + S(28);
    FillR(g, RectF(S(55), y, sw - S(110), S(3)), Theme::Gold);
    y += S(34);
    float tw = sw - S(56), tx = S(28);
    P_.Txt(g, Tr("auth_side1"), *fBodyB_, Theme::Teal, RectF(tx, y, tw, S(30)), 1);
    P_.Txt(g, Tr("auth_side2"), *fBody_, Theme::Muted, RectF(tx, y + S(36), tw, S(70)), 1, true);
    P_.Txt(g, Tr("auth_side3"), *fSmall_, Theme::Muted, RectF(tx, y + S(124), tw, S(70)), 1, true);
    P_.Txt(g, Tr("auth_tag"), *fBodyB_, Theme::Teal, RectF(tx, H_ - S(70), tw, S(30)), 1);
    return sw;
}
