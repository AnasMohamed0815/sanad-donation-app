#include "SplashWindow.h"
#include "AppCore.h"
#include "Loc.h"
#include "Theme.h"

using namespace Gdiplus;

namespace {
    constexpr UINT_PTR kTimerId = 1;
    constexpr DWORD kFadeMs = 450;

    std::unique_ptr<Bitmap> LoadLogo() { return LoadLogoFile(); }   // embedded in the exe, with an assets-folder fallback

    void RRPath(GraphicsPath& p, RectF r, float rad) {
        float d = std::min(rad * 2.f, std::min(r.Width, r.Height));
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
        p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
        p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
    }
}

bool SplashWindow::Register(HINSTANCE hInst) {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = Proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SanadSplash";
    return RegisterClassExW(&wc) != 0;
}

HWND SplashWindow::Create(HINSTANCE hInst) {
    scale_ = GetDpiForSystem() / 96.0f;
    int w = (int)(520 * scale_), h = (int)(560 * scale_);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;
    hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, L"SanadSplash", L"Sanad",
        WS_POPUP, x, y, w, h, nullptr, nullptr, hInst, this);
    if (hwnd_) { ShowWindow(hwnd_, SW_SHOW); UpdateWindow(hwnd_); }
    return hwnd_;
}

LRESULT CALLBACK SplashWindow::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    SplashWindow* self;
    if (m == WM_NCCREATE) {
        self = (SplashWindow*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = h;
    }
    else self = (SplashWindow*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return self ? self->OnMessage(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT SplashWindow::OnMessage(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        logo_ = LoadLogo();
        RECT rc; GetWindowRect(h, &rc);
        int rad = (int)(36 * scale_);
        SetWindowRgn(h, CreateRoundRectRgn(0, 0, rc.right - rc.left + 1, rc.bottom - rc.top + 1, rad, rad), TRUE);
        SetLayeredWindowAttributes(h, 0, 0, LWA_ALPHA);
        start_ = GetTickCount();
        SetTimer(h, kTimerId, 16, nullptr);
        return 0;
    }
    case WM_TIMER: if (w == kTimerId) Tick(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); Paint(dc); EndPaint(h, &ps); return 0; }
    case WM_DESTROY:
        KillTimer(h, kTimerId);
        if (!finished_) { finished_ = true; if (onFinished) onFinished(); }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void SplashWindow::Tick() {
    DWORD t = GetTickCount() - start_;
    float a;
    if (t < kFadeMs)                         a = (float)t / kFadeMs;                         // fade in
    else if (t < minDurationMs)              a = 1.f;                                        // stay
    else if (t < minDurationMs + kFadeMs)    a = 1.f - (float)(t - minDurationMs) / kFadeMs; // fade out
    else { KillTimer(hwnd_, kTimerId); DestroyWindow(hwnd_); return; }
    SetLayeredWindowAttributes(hwnd_, 0, (BYTE)(a * 255), LWA_ALPHA);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SplashWindow::Paint(HDC hdc) {
    RECT rc; GetClientRect(hwnd_, &rc);
    float W = (float)rc.right, H = (float)rc.bottom;
    auto S = [&](float v) { return v * scale_; };

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.Clear(Theme::Cream);

        // logo
        float ls = S(380);
        RectF lr((W - ls) / 2, S(34), ls, ls);
        if (logo_) Theme::DrawLogo(g, logo_.get(), lr);
        else {
            Font f(L"Segoe UI", S(64), FontStyleBold, UnitPixel);
            StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
            SolidBrush b(Theme::Teal);
            g.DrawString(Loc::T("app_name").c_str(), -1, &f, lr, &sf, &b);
        }

        // progress bar
        DWORD t = GetTickCount() - start_;
        float p = std::min(1.f, (float)t / (float)minDurationMs);
        p = 1.f - (1.f - p) * (1.f - p);                       // ease-out
        RectF track(S(110), H - S(112), W - S(220), S(8));
        { GraphicsPath tp; RRPath(tp, track, S(4)); SolidBrush tb(Theme::Border); g.FillPath(&tb, &tp); }
        float fw = std::max(S(8), track.Width * p);
        RectF fill(Loc::IsRtl() ? track.GetRight() - fw : track.X, track.Y, fw, track.Height);
        {
            GraphicsPath fp; RRPath(fp, fill, S(4));
            LinearGradientBrush fb(fill, Theme::Gold, Theme::Teal, LinearGradientModeHorizontal);
            g.FillPath(&fb, &fp);
        }

        // texts
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        sf.SetFormatFlags(StringFormatFlagsNoWrap | (Loc::IsRtl() ? StringFormatFlagsDirectionRightToLeft : 0));
        Font f1(L"Segoe UI", S(14), FontStyleRegular, UnitPixel);
        Font f2(L"Segoe UI", S(12), FontStyleRegular, UnitPixel);
        SolidBrush muted(Theme::Muted), faint(Theme::Alpha(Theme::Muted, 170));
        g.DrawString(Loc::T("loading").c_str(), -1, &f1, RectF(0, H - S(92), W, S(26)), &sf, &muted);
        std::wstring ver = Loc::T("version") + L" " + Config::AppVersion;
        g.DrawString(ver.c_str(), -1, &f2, RectF(0, H - S(50), W, S(22)), &sf, &faint);

        Pen border(Theme::Border, 1.f);
        g.DrawRectangle(&border, 0.f, 0.f, W - 1, H - 1);
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
}