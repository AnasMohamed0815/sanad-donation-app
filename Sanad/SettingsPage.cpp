#include "SettingsPage.h"
#include "Auth.h"

using namespace Gdiplus;

namespace { enum { kLang = 10, kTheme = 20, kNotifApp = 30, kNotifMail, kStay, kPw, kTerms, kPrivacy, kReset }; }

void SettingsPage::SyncServer() {
    Session s = Session::Get();
    if (!s.IsLoggedIn() || !IsUuidStr(s.userId)) return;
    const char* lang = Loc::Current() == Lang::Ar ? "ar" : Loc::Current() == Lang::Fr ? "fr" : "en";
    std::string body = std::string("{\"preferred_language\":\"") + lang + "\",\"theme\":\"" + (Theme::IsDark() ? "dark" : "light") +
        "\",\"email_notifications\":" + JBool(AppSettings::notifEmail) + ",\"app_notifications\":" + JBool(AppSettings::notifApp) + "}";
    Async([this, s, body]() -> std::function<void()> {
        ApiResult r = RestSend(s, L"PATCH", L"profiles?id=eq." + s.userId, body);
        return [this, r] { if (!r.ok) Toast(r.error, true); };
    }, false);
}

void SettingsPage::SetLanguage(int i) {
    Loc::Set(i == 0 ? Lang::En : i == 1 ? Lang::Ar : Lang::Fr);
    AppSettings::Save();
    ApplyLang(); Invalidate();
    if (onLanguageChanged) onLanguageChanged();
    SyncServer();
}

void SettingsPage::SetTheme(int i) {
    AppSettings::theme = i == 0 ? AppSettings::ThemeMode::Light : i == 1 ? AppSettings::ThemeMode::Dark : AppSettings::ThemeMode::System;
    AppSettings::Save();
    Theme::Apply(AppSettings::ResolveDark());
    if (onThemeChanged) onThemeChanged();
    SyncServer();
}

void SettingsPage::ResetAll() {
    if (!Confirm(Tr("confirm_action"))) return;
    AppSettings::notifApp = AppSettings::notifEmail = AppSettings::staySignedIn = true;
    Loc::Set(Lang::En);
    AppSettings::theme = AppSettings::ThemeMode::Light;
    AppSettings::Save();
    Theme::Apply(false);
    ApplyLang();
    if (onThemeChanged) onThemeChanged();
    if (onLanguageChanged) onLanguageChanged();
    SyncServer();
    Toast(Tr("reset_done"));
}

void SettingsPage::OnHit(int id) {
    if (id >= kLang && id < kLang + 3) { SetLanguage(id - kLang); return; }
    if (id >= kTheme && id < kTheme + 3) { SetTheme(id - kTheme); return; }
    switch (id) {
    case kNotifApp: AppSettings::notifApp = !AppSettings::notifApp; AppSettings::Save(); SyncServer(); Invalidate(); break;
    case kNotifMail: AppSettings::notifEmail = !AppSettings::notifEmail; AppSettings::Save(); SyncServer(); Invalidate(); break;
    case kStay:
        AppSettings::staySignedIn = !AppSettings::staySignedIn; AppSettings::Save();
        if (!AppSettings::staySignedIn) RememberClear();          // forget the saved login of this device right away
        Invalidate(); break;
    case kPw: if (onNavigate) onNavigate(PageId::Profile, L""); break;
    case kTerms: MessageBoxW(GetAncestor(hwnd_, GA_ROOT), Tr("terms_text").c_str(), Tr("terms_link").c_str(), MB_OK | MB_ICONINFORMATION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0)); break;
    case kPrivacy: MessageBoxW(GetAncestor(hwnd_, GA_ROOT), Tr("privacy_text").c_str(), Tr("privacy_link").c_str(), MB_OK | MB_ICONINFORMATION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0)); break;
    case kReset: ResetAll(); break;
    }
}

void SettingsPage::Toggle(Graphics& g, int id, RectF row, const std::wstring& title, const std::wstring& sub, bool on) {
    AddHit(id, row, true);
    bool hov = hover_ == id;
    if (hov) P_.FillRR(g, row, S(12), Theme::HoverBg);
    P_.Txt(g, title, *fBodyB_, Theme::Text, RectF(row.X + S(12), row.Y + S(8), row.Width - S(100), S(26)), 0);
    if (!sub.empty()) P_.Txt(g, sub, *fSmall_, Theme::Muted, RectF(row.X + S(12), row.Y + S(34), row.Width - S(100), S(22)), 0);
    RectF tr(row.GetRight() - S(12) - S(52), row.Y + (row.Height - S(28)) / 2, S(52), S(28));
    P_.FillRR(g, tr, S(14), on ? Theme::Deep : Theme::Border);
    float kx = on ? tr.GetRight() - S(26) : tr.X + S(2);
    P_.Circle(g, RectF(kx, tr.Y + S(2), S(24), S(24)), Theme::White);
}

void SettingsPage::Mock(Graphics& g, RectF r, bool dark) {
    Color bg = dark ? Color(15, 21, 24) : Color(248, 243, 233), side = dark ? Color(23, 31, 35) : Color(252, 246, 232),
        card = dark ? Color(29, 39, 44) : Color(255, 255, 255), bar = dark ? Color(48, 106, 118) : Color(43, 79, 86),
        line = dark ? Color(110, 124, 124) : Color(190, 184, 170), gold = dark ? Color(236, 182, 96) : Color(224, 162, 72);
    P_.FillRR(g, r, S(10), bg);
    P_.FillRR(g, RectF(r.X, r.Y, r.Width * 0.24f, r.Height), S(10), side);
    float cx = r.X + r.Width * 0.30f, cw = r.Width * 0.64f;
    P_.FillRR(g, RectF(cx, r.Y + r.Height * 0.14f, cw * 0.55f, r.Height * 0.12f), S(4), bar);
    P_.FillRR(g, RectF(cx, r.Y + r.Height * 0.34f, cw, r.Height * 0.52f), S(6), card);
    P_.FillRR(g, RectF(cx + cw * 0.08f, r.Y + r.Height * 0.44f, cw * 0.55f, r.Height * 0.06f), S(2), line);
    P_.FillRR(g, RectF(cx + cw * 0.08f, r.Y + r.Height * 0.56f, cw * 0.38f, r.Height * 0.06f), S(2), line);
    P_.FillRR(g, RectF(cx + cw * 0.08f, r.Y + r.Height * 0.70f, cw * 0.30f, r.Height * 0.09f), S(4), gold);
}

float SettingsPage::DrawBody(Graphics& g, float y) {
    float cw = std::min(W_ - S(64), S(860)), x = (W_ - cw) / 2, pad = S(28), ix = x + pad, iw = cw - 2 * pad, gap = S(14);
    auto head = [&](const char* t, const char* sub, float cy) {
        P_.Txt(g, Tr(t), *fH2_, Theme::Text, RectF(ix, cy, iw, S(30)), 0);
        P_.Txt(g, Tr(sub), *fSmall_, Theme::Muted, RectF(ix, cy + S(30), iw, S(22)), 0);
    };

    // ---------------- language
    float h = S(206);
    Card(g, RectF(x, y, cw, h));
    head("set_language", "set_language_sub", y + S(18));
    {
        const wchar_t* names[3] = { L"English", L"\u0627\u0644\u0639\u0631\u0628\u064A\u0629", L"Fran\u00E7ais" };
        const wchar_t* codes[3] = { L"EN", L"AR", L"FR" };
        int cur = Loc::Current() == Lang::En ? 0 : Loc::Current() == Lang::Ar ? 1 : 2;
        float tw = (iw - 2 * gap) / 3, ty = y + S(84);
        for (int i = 0; i < 3; ++i) {
            RectF t(ix + i * (tw + gap), ty, tw, S(86));
            bool on = i == cur, hov = hover_ == kLang + i;
            AddHit(kLang + i, t, true);
            P_.FillRR(g, t, S(14), on ? Theme::Alpha(Theme::Deep, 40) : hov ? Theme::HoverBg : Theme::Card);
            P_.StrokeRR(g, t, S(14), on ? Theme::Deep : Theme::Border, on ? 2.f : 1.f);
            RectF ic(t.X + S(16), t.Y + (t.Height - S(44)) / 2, S(44), S(44));
            P_.Circle(g, ic, on ? Theme::Deep : Theme::HoverBg);
            P_.Txt(g, codes[i], *fBodyB_, on ? Theme::White : Theme::Teal, ic, 1);
            P_.Txt(g, names[i], *fBodyB_, Theme::Text, RectF(ic.GetRight() + S(12), t.Y, t.Width - S(44) - S(16) - S(12) - S(40), t.Height), 0);
            if (on) P_.Icon(g, L"\xE73E", *fIcon_, Theme::Teal, RectF(t.GetRight() - S(38), t.Y, S(28), t.Height));
        }
    }
    y += h + S(18);

    // ---------------- appearance
    h = S(290);
    Card(g, RectF(x, y, cw, h));
    head("set_appearance", "set_appearance_sub", y + S(18));
    {
        const char* keys[3] = { "theme_light", "theme_dark", "theme_system" };
        int cur = (int)AppSettings::theme;
        float tw = (iw - 2 * gap) / 3, ty = y + S(84);
        for (int i = 0; i < 3; ++i) {
            RectF t(ix + i * (tw + gap), ty, tw, S(186));
            bool on = i == cur, hov = hover_ == kTheme + i;
            AddHit(kTheme + i, t, true);
            P_.FillRR(g, t, S(14), hov && !on ? Theme::HoverBg : Theme::Card);
            P_.StrokeRR(g, t, S(14), on ? Theme::Deep : Theme::Border, on ? 2.f : 1.f);
            RectF m(t.X + S(14), t.Y + S(14), t.Width - S(28), S(110));
            if (i == 0) Mock(g, m, false);
            else if (i == 1) Mock(g, m, true);
            else {
                Mock(g, m, false);
                GraphicsState st = g.Save();
                RectF mm = P_.M(RectF(m.X + m.Width / 2, m.Y, m.Width / 2, m.Height));
                g.SetClip(mm, CombineModeIntersect);
                Mock(g, m, true);
                g.Restore(st);
            }
            P_.Txt(g, Tr(keys[i]), *fBodyB_, Theme::Text, RectF(t.X + S(14), t.Y + S(132), t.Width - S(60), S(40)), 0);
            if (on) {
                RectF ck(t.GetRight() - S(14) - S(24), t.Y + S(140), S(24), S(24));
                P_.Circle(g, ck, Theme::Deep);
                P_.Icon(g, L"\xE73E", *fSmall_, Theme::White, ck);
            }
        }
    }
    y += h + S(18);

    // ---------------- notifications
    h = S(206);
    Card(g, RectF(x, y, cw, h));
    head("set_notifs", "set_notifs_sub", y + S(18));
    Toggle(g, kNotifApp, RectF(ix - S(6), y + S(78), iw + S(12), S(60)), Tr("notif_app"), L"", AppSettings::notifApp);
    Toggle(g, kNotifMail, RectF(ix - S(6), y + S(138), iw + S(12), S(60)), Tr("notif_email"), L"", AppSettings::notifEmail);
    y += h + S(18);

    // ---------------- privacy & security
    h = S(212);
    Card(g, RectF(x, y, cw, h));
    P_.Txt(g, Tr("set_security"), *fH2_, Theme::Text, RectF(ix, y + S(18), iw, S(30)), 0);
    Toggle(g, kStay, RectF(ix - S(6), y + S(62), iw + S(12), S(64)), Tr("stay_signed"), Tr("stay_signed_sub"), AppSettings::staySignedIn);
    Btn(g, kPw, RectF(ix, y + S(142), std::min(iw, S(300)), S(48)), L"\xE72E", Tr("change_pw_link"), 1);
    y += h + S(18);

    // ---------------- about
    h = S(190);
    Card(g, RectF(x, y, cw, h));
    P_.Txt(g, Tr("set_about"), *fH2_, Theme::Text, RectF(ix, y + S(18), iw, S(30)), 0);
    P_.Txt(g, Tr("app_name") + L"  -  " + Tr("app_version") + L" " + Config::AppVersion, *fBody_, Theme::Muted, RectF(ix, y + S(54), iw, S(26)), 0);
    {
        float lx = ix, ly = y + S(96);
        float w1 = TextW(g, Tr("terms_link"), *fBodyB_) + S(20), w2 = TextW(g, Tr("privacy_link"), *fBodyB_) + S(20);
        Link(g, kTerms, RectF(lx, ly, w1, S(34)), Tr("terms_link"), 0);
        Link(g, kPrivacy, RectF(lx + w1 + S(24), ly, w2, S(34)), Tr("privacy_link"), 0);
        Btn(g, kReset, RectF(ix + iw - S(230), y + S(120), S(230), S(46)), L"\xE777", Tr("set_reset"), 2);
    }
    return y + h;
}
