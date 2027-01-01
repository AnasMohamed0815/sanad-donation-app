// main.cpp - host window + tiny page manager (Splash -> Dashboard / Find / Activity / Notifications / Profile / Admin)
#include "Common.h"
#include <sal.h>
#include "DashboardPage.h"
#include "FindDonationsPage.h"
#include "ActivityPage.h"
#include "NotificationsPage.h"
#include "ProfilePage.h"
#include "AdminPage.h"
#include "LoginPage.h"
#include "RegisterPage.h"
#include "DonationDetailsPage.h"
#include "AddDonationPage.h"
#include "RequestDonationPage.h"
#include "SettingsPage.h"
#include "ResetPasswordPage.h"
#include "Settings.h"
#include "Resources.h"
#include <dwmapi.h>
#include "Auth.h"
#include "SplashWindow.h"
#include "Loc.h"
#include "AppCore.h"

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static HWND               g_main = nullptr;
static DashboardPage* g_dash = nullptr;
static FindDonationsPage* g_find = nullptr;
static ActivityPage* g_act = nullptr;
static NotificationsPage* g_notif = nullptr;
static ProfilePage* g_prof = nullptr;
static AdminPage* g_admin = nullptr;
static LoginPage* g_login = nullptr;
static RegisterPage* g_reg = nullptr;
static DonationDetailsPage* g_det = nullptr;
static AddDonationPage* g_add = nullptr;
static RequestDonationPage* g_req = nullptr;
static SettingsPage* g_set = nullptr;
static ResetPasswordPage* g_rst = nullptr;
static std::wstring g_lastDonation;                           // donation shown last (the Request page goes back to it)

// Full screen without title bar / borders (like F11 in a browser). F11 toggles back to a normal maximized window.
static bool g_full = false;
static WINDOWPLACEMENT g_wp = { sizeof(WINDOWPLACEMENT) };
static void SetFullscreen(bool on) {
    if (on) {
        if (!g_full) GetWindowPlacement(g_main, &g_wp);
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfoW(MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongPtrW(g_main, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN);
        SetWindowPos(g_main, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    else {
        SetWindowLongPtrW(g_main, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN);
        SetWindowPos(g_main, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
        ShowWindow(g_main, SW_SHOWMAXIMIZED);
    }
    g_full = on;
}

static std::vector<HWND> AllPages() {
    return { g_dash->Hwnd(), g_find->Hwnd(), g_act->Hwnd(), g_notif->Hwnd(), g_prof->Hwnd(), g_admin->Hwnd(), g_login->Hwnd(), g_reg->Hwnd(), g_det->Hwnd(), g_add->Hwnd(), g_req->Hwnd(), g_set->Hwnd(), g_rst->Hwnd() };
}

static void LayoutPages(int w, int h) {
    if (!g_dash || !g_rst) return;                              // window is being created
    for (HWND p : AllPages()) if (p) MoveWindow(p, 0, 0, w, h, TRUE);
}

static void ShowOnly(HWND page) {
    SetWindowPos(page, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);   // new page on top first ...
    for (HWND p : AllPages()) if (p != page) ShowWindow(p, SW_HIDE);                                         // ... then hide every other page
    RedrawWindow(page, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

// The dashboard / find page build some strings (search placeholder) on WM_SIZE: poke them after a language change.
static void RefreshDashLanguage() {
    if (!g_dash) return;
    RECT rc; GetClientRect(g_dash->Hwnd(), &rc);
    SendMessageW(g_dash->Hwnd(), WM_SIZE, SIZE_RESTORED, MAKELPARAM(rc.right, rc.bottom));
}

// Applies the current Theme palette to the window, the title bar and every page.
static void ApplyThemeAll() {
    HBRUSH nb = CreateSolidBrush(Theme::Rgb(Theme::Bg));
    HBRUSH old = (HBRUSH)SetClassLongPtrW(g_main, GCLP_HBRBACKGROUND, (LONG_PTR)nb);
    if (old) DeleteObject(old);
    BOOL dark = Theme::IsDark() ? TRUE : FALSE;
    DwmSetWindowAttribute(g_main, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    DwmSetWindowAttribute(g_main, 19, &dark, sizeof(dark));                  // Windows 10 before 20H1
    g_dash->ApplyTheme(); g_find->ApplyTheme();
    for (PageBase* p : std::initializer_list<PageBase*>{ g_act, g_notif, g_prof, g_admin, g_login, g_reg, g_det, g_add, g_req, g_set, g_rst }) p->ApplyTheme();
    RefreshDashLanguage();
    RedrawWindow(g_main, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

static void UpdateTitle(PageId id) {
    const char* key = "nav_home";
    switch (id) {
    case PageId::FindDonations: key = "nav_find"; break;
    case PageId::MyActivity: key = "title_activity"; break;
    case PageId::Notifications: key = "title_notif"; break;
    case PageId::Profile: key = "title_profile"; break;
    case PageId::Settings: key = "title_settings"; break;
    case PageId::Admin: key = "title_admin"; break;
    case PageId::Login: key = "title_login"; break;
    case PageId::Register: key = "title_register"; break;
    case PageId::ResetPassword: key = "title_reset"; break;
    case PageId::DonationDetails: key = "title_details"; break;
    case PageId::AddDonation: key = "title_add"; break;
    case PageId::RequestDonation: key = "title_request"; break;
    default: break;
    }
    std::wstring t = Loc::T("app_name") + L" - " + Loc::T(key);
    SetWindowTextW(g_main, t.c_str());
    LONG_PTR ex = GetWindowLongPtrW(g_main, GWL_EXSTYLE);          // flip the title bar for Arabic
    if (Loc::IsRtl()) ex |= WS_EX_RIGHT | WS_EX_RTLREADING; else ex &= ~(LONG_PTR)(WS_EX_RIGHT | WS_EX_RTLREADING);
    SetWindowLongPtrW(g_main, GWL_EXSTYLE, ex);
}

static void ShowPage(PageId id, const std::wstring& arg);

// ---- navigation history: "Back" returns to the page you really came from (not always the search page) ----
struct NavEntry { PageId id; std::wstring arg; };
static std::vector<NavEntry> g_stack;
static NavEntry g_cur = { PageId::Login, L"" };
static bool g_curValid = false;

static HWND PageHwnd(PageId id) {
    switch (id) {
    case PageId::Home: return g_dash->Hwnd();
    case PageId::FindDonations: return g_find->Hwnd();
    case PageId::MyActivity: return g_act->Hwnd();
    case PageId::Notifications: return g_notif->Hwnd();
    case PageId::Profile: return g_prof->Hwnd();
    case PageId::Settings: return g_set->Hwnd();
    case PageId::Admin: return g_admin->Hwnd();
    case PageId::Login: return g_login->Hwnd();
    case PageId::Register: return g_reg->Hwnd();
    case PageId::ResetPassword: return g_rst->Hwnd();
    case PageId::DonationDetails: return g_det->Hwnd();
    case PageId::AddDonation: return g_add->Hwnd();
    case PageId::RequestDonation: return g_req->Hwnd();
    default: return nullptr;
    }
}

// The page manager: show the page that matches `id`.  Add one `case` per new page.
static void ShowPageImpl(PageId id, const std::wstring& arg) {
    switch (id) {
    case PageId::Home:
        ShowOnly(g_dash->Hwnd());
        g_dash->Reload();                                          // always fresh numbers / latest donations
        UpdateTitle(id);
        return;
    case PageId::FindDonations:
        ShowOnly(g_find->Hwnd());
        g_find->Open(arg);
        UpdateTitle(id);
        return;
    case PageId::MyActivity:
        ShowOnly(g_act->Hwnd()); g_act->SetTab(arg); g_act->Open(); UpdateTitle(id);
        return;
    case PageId::Notifications:
        ShowOnly(g_notif->Hwnd()); g_notif->Open(); UpdateTitle(id);
        return;
    case PageId::Profile:
        ShowOnly(g_prof->Hwnd()); g_prof->Open(); UpdateTitle(id);
        return;
    case PageId::Settings:
        ShowOnly(g_set->Hwnd()); g_set->Open(); UpdateTitle(id);
        return;
    case PageId::Exit:
        if (MessageBoxW(g_main, Loc::T("exit_confirm").c_str(), L"Sanad",
            MB_YESNO | MB_ICONQUESTION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0)) == IDYES) DestroyWindow(g_main);
        return;
    case PageId::Admin:
        // UI gate only; the real protection is the server (RLS / admin_* functions). Demo mode (no login) is allowed.
        if (Session::Get().IsLoggedIn() && !Session::Get().isAdmin) {
            MessageBoxW(g_main, Loc::T("access_denied").c_str(), L"Sanad", MB_OK | MB_ICONWARNING | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0));
            return;
        }
        ShowOnly(g_admin->Hwnd()); g_admin->Open(); UpdateTitle(id);
        return;
    case PageId::DonationDetails:
        g_lastDonation = arg; g_det->SetDonation(arg);
        ShowOnly(g_det->Hwnd()); g_det->Open(); UpdateTitle(id);
        return;
    case PageId::AddDonation:
        g_add->SetMode(arg);                                       // "" = new donation, "edit:<id>" = edit
        ShowOnly(g_add->Hwnd()); g_add->Open(); UpdateTitle(id);
        return;
    case PageId::RequestDonation:
        g_lastDonation = arg; g_req->SetDonation(arg);
        ShowOnly(g_req->Hwnd()); g_req->Open(); UpdateTitle(id);
        return;
    case PageId::Login:
        ShowOnly(g_login->Hwnd()); g_login->Open(); g_login->SetEmail(arg); UpdateTitle(id);
        return;
    case PageId::ResetPassword:
        ShowOnly(g_rst->Hwnd()); g_rst->Open(); g_rst->SetEmail(arg); UpdateTitle(id);
        return;
    case PageId::Register:
        ShowOnly(g_reg->Hwnd()); g_reg->Open(); UpdateTitle(id);
        return;
    case PageId::Logout:
        if (MessageBoxW(g_main, Loc::T("logout_confirm").c_str(), L"Sanad",
            MB_YESNO | MB_ICONQUESTION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0)) == IDYES) {
            Session::Get() = Session{};
            RememberClear();                                        // no silent auto-login after an explicit logout
            ShowPage(PageId::Login, L"");
        }
        return;
    default: {                                                      // pages that are not built yet
        std::wstring msg = L"Navigate to PageId #" + std::to_wstring((int)id) +
            (arg.empty() ? std::wstring() : L"\nArgument: " + arg);
        MessageBoxW(g_main, msg.c_str(), L"Sanad (stub)", MB_OK | MB_ICONINFORMATION);
        return;
    }
    }
}

static void ShowPage(PageId id, const std::wstring& arg) {
    NavEntry prev = g_cur; bool prevValid = g_curValid;
    ShowPageImpl(id, arg);
    HWND h = PageHwnd(id);
    if (!h || !IsWindowVisible(h)) return;                             // refused (e.g. admin gate) or a dialog like logout / exit
    if (id == PageId::Home || id == PageId::Login || id == PageId::Register || id == PageId::ResetPassword) g_stack.clear();
    else if (prevValid && !(prev.id == id && prev.arg == arg) && prev.id != PageId::Login && prev.id != PageId::Register && prev.id != PageId::ResetPassword) {
        bool formDone = (prev.id == PageId::AddDonation || prev.id == PageId::RequestDonation) && id == PageId::MyActivity;   // after submitting a form
        if (!formDone && !(g_stack.size() && g_stack.back().id == prev.id && g_stack.back().arg == prev.arg)) {
            g_stack.push_back(prev);
            if (g_stack.size() > 30) g_stack.erase(g_stack.begin());
        }
    }
    g_cur = { id, arg }; g_curValid = true;
}

static void GoBack() {
    if (g_stack.empty()) { ShowPage(PageId::Home, L""); return; }
    NavEntry e = g_stack.back(); g_stack.pop_back();
    ShowPageImpl(e.id, e.arg);                                         // no history change: we are going backwards
    g_cur = e; g_curValid = true;
}

static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: LayoutPages(LOWORD(l), HIWORD(l)); return 0;
    case WM_GETMINMAXINFO: {
        UINT dpi = GetDpiForWindow(h);
        auto* mm = (MINMAXINFO*)l;
        mm->ptMinTrackSize.x = MulDiv(1100, dpi, 96);
        mm->ptMinTrackSize.y = MulDiv(720, dpi, 96);
        return 0;
    }
    case WM_DPICHANGED: {
        RECT* r = (RECT*)l;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_TIMER:                                                // dashboard refreshes by itself every minute (other people's changes)
        if (w == 1 && g_dash && IsWindowVisible(g_dash->Hwnd()) && Session::Get().IsLoggedIn()) g_dash->Reload();
        return 0;
    case WM_DESTROY: KillTimer(h, 1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(_In_ HINSTANCE hInst, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int nShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_DATE_CLASSES };
    InitCommonControlsEx(&icc);

    AppSettings::Load();                                            // saved language + theme (before any window exists)

    Gdiplus::GdiplusStartupInput gsi; ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &gsi, nullptr);
    {
        // TEMP: until the Login page exists everything runs in DEMO mode (fake data).
        // After a successful login fill the session and the pages load real data:
        //   Session::Get().userId = L"<uuid>"; accessToken = L"<jwt>"; email = L"<email>";

        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = MainProc; wc.hInstance = hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = CreateSolidBrush(Theme::Rgb(Theme::Bg));
        wc.lpszClassName = L"SanadMainWindow";
        wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_SANAD));
        if (!wc.hIcon) wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
        wc.hIconSm = wc.hIcon;
        RegisterClassExW(&wc);
        DashboardPage::Register(hInst);
        FindDonationsPage::Register(hInst);
        PageBase::Register(hInst);                                  // shared by Activity / Notifications / Profile / Admin
        SplashWindow::Register(hInst);

        g_main = CreateWindowExW(0, L"SanadMainWindow", L"Sanad", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
            CW_USEDEFAULT, CW_USEDEFAULT, 1360, 860, nullptr, nullptr, hInst, nullptr);
        SetTimer(g_main, 1, 60000, nullptr);
        // pages live on the heap (together they are too big for the stack); destroyed at the end of this block, before GdiplusShutdown
        auto dashP = std::make_unique<DashboardPage>();      DashboardPage& dash = *dashP;
        auto findP = std::make_unique<FindDonationsPage>();  FindDonationsPage& find = *findP;
        auto actP = std::make_unique<ActivityPage>();        ActivityPage& act = *actP;
        auto notifP = std::make_unique<NotificationsPage>(); NotificationsPage& notif = *notifP;
        auto profP = std::make_unique<ProfilePage>();        ProfilePage& prof = *profP;
        auto adminP = std::make_unique<AdminPage>();         AdminPage& admin = *adminP;
        auto loginP = std::make_unique<LoginPage>();         LoginPage& login = *loginP;
        auto regP = std::make_unique<RegisterPage>();        RegisterPage& reg = *regP;
        auto detP = std::make_unique<DonationDetailsPage>(); DonationDetailsPage& det = *detP;
        auto addP = std::make_unique<AddDonationPage>();     AddDonationPage& add = *addP;
        auto reqP = std::make_unique<RequestDonationPage>(); RequestDonationPage& req = *reqP;
        auto setP = std::make_unique<SettingsPage>();        SettingsPage& set = *setP;
        auto rstP = std::make_unique<ResetPasswordPage>();   ResetPasswordPage& rst = *rstP;
        g_dash = &dash; g_find = &find; g_act = &act; g_notif = &notif; g_prof = &prof; g_admin = &admin; g_login = &login; g_reg = &reg; g_det = &det; g_add = &add; g_req = &req; g_set = &set; g_rst = &rst;

        auto nav = [](PageId id, const std::wstring& arg) { ShowPage(id, arg); };
        dash.onLanguageChanged = [] { UpdateTitle(PageId::Home); };
        dash.onNavigate = nav;
        auto back = [] { GoBack(); };
        find.onNavigate = nav; find.onBack = back;
        for (PageBase* p : std::initializer_list<PageBase*>{ &act, &notif, &prof, &admin }) { p->onNavigate = nav; p->onBack = back; }
        prof.onLanguageChanged = [] { UpdateTitle(PageId::Profile); if (g_dash) g_dash->Reload(); };

        det.onNavigate = nav; det.onBack = back;
        add.onNavigate = nav; add.onBack = back;
        req.onNavigate = nav; req.onBack = back;

        rst.onNavigate = nav; rst.onBack = [] { ShowPage(PageId::Login, L""); };
        rst.onLanguageChanged = [] { UpdateTitle(PageId::ResetPassword); };
        set.onNavigate = nav; set.onBack = back;
        set.onThemeChanged = [] { ApplyThemeAll(); };
        set.onLanguageChanged = [] { UpdateTitle(PageId::Settings); RefreshDashLanguage(); };

        auto loggedIn = [] { ApplyThemeAll(); ShowPage(PageId::Home, L""); };      // account theme / language, fresh data      // fresh data for the signed-in user
        login.onNavigate = nav; login.onLoggedIn = loggedIn; login.onLanguageChanged = [] { UpdateTitle(PageId::Login); };
        reg.onNavigate = nav; reg.onLoggedIn = loggedIn;    reg.onLanguageChanged = [] { UpdateTitle(PageId::Register); };

        dash.Create(g_main, hInst);
        find.Create(g_main, hInst);
        act.Create(g_main, hInst);
        notif.Create(g_main, hInst);
        prof.Create(g_main, hInst);
        admin.Create(g_main, hInst);
        login.Create(g_main, hInst);
        reg.Create(g_main, hInst);
        det.Create(g_main, hInst);
        add.Create(g_main, hInst);
        req.Create(g_main, hInst);
        set.Create(g_main, hInst);
        rst.Create(g_main, hInst);
        ApplyThemeAll();                                            // dark title bar + native controls for the saved theme
        ShowOnly(login.Hwnd());                                     // the app starts on the Login page
        login.Open();
        UpdateTitle(PageId::Login);

        RECT rc; GetClientRect(g_main, &rc);
        LayoutPages(rc.right, rc.bottom);

        // The main window stays hidden (the dashboard keeps loading behind the scenes) until the splash ends.
        SplashWindow splash;
        splash.onFinished = [] {
            SetFullscreen(true);                                    // full screen on start (F11 = normal window)
            UpdateWindow(g_main);
            SetForegroundWindow(g_main);
            };
        splash.Create(hInst);
        login.TryAutoLogin();                                       // "Remember me": silent sign-in while the splash is showing

        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_F11 && IsWindowVisible(g_main)) { SetFullscreen(!g_full); continue; }
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        g_dash = nullptr; g_find = nullptr; g_act = nullptr; g_notif = nullptr; g_prof = nullptr; g_admin = nullptr; g_login = nullptr; g_reg = nullptr; g_det = nullptr; g_add = nullptr; g_req = nullptr; g_set = nullptr; g_rst = nullptr;
    }   // pages (and their GDI+ objects) are destroyed BEFORE GdiplusShutdown
    Gdiplus::GdiplusShutdown(token);
    return 0;
}
