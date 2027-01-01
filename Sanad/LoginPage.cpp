#include "LoginPage.h"
#include "Auth.h"
#include "Validate.h"

using namespace Gdiplus;

namespace { enum { kLogin = 10, kForgot, kRegister, kRemember, kEye, kTerms, kPrivacy }; }

void LoginPage::OnCreate() {
    eEmail_ = AddEdit(); ePw_ = AddEdit(true); cLang_ = AddCombo();
    SendMessageW(ePw_, EM_SETLIMITTEXT, 64, 0);
    logo_ = LoadLogoFile();
    remember_ = AppSettings::staySignedIn;                       // default of the "Remember me" box comes from Settings
    std::wstring e, r;
    if (RememberLoad(e, r)) SetWindowTextW(eEmail_, e.c_str());     // pre-fill the saved e-mail
}

void LoginPage::SetEmail(const std::wstring& e) { if (!e.empty()) SetWindowTextW(eEmail_, e.c_str()); SetWindowTextW(ePw_, L""); }

void LoginPage::OnLang() {
    SendMessageW(cLang_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cLang_, CB_ADDSTRING, 0, (LPARAM)L"\u0627\u0644\u0639\u0631\u0628\u064A\u0629");
    SendMessageW(cLang_, CB_ADDSTRING, 0, (LPARAM)L"English");
    SendMessageW(cLang_, CB_ADDSTRING, 0, (LPARAM)L"Fran\u00E7ais");
    SendMessageW(cLang_, CB_SETCURSEL, Loc::Current() == Lang::Ar ? 0 : Loc::Current() == Lang::Fr ? 2 : 1, 0);
}

void LoginPage::OnCombo(HWND c) {
    if (c != cLang_) return;
    int i = (int)SendMessageW(cLang_, CB_GETCURSEL, 0, 0);
    Loc::Set(i == 0 ? Lang::Ar : i == 2 ? Lang::Fr : Lang::En);
    ApplyLang(); OnLang(); Invalidate();
    if (onLanguageChanged) onLanguageChanged();
}

void LoginPage::TryAutoLogin() {
    std::wstring e, r;
    if (!RememberLoad(e, r)) return;
    busy_ = true; Invalidate();
    Async([this, e, r]() -> std::function<void()> {
        AuthData d = AuthRefresh(r);
        return [this, d, e] {
            busy_ = false;
            if (d.ok) {
                ApplyAuth(d);
                RememberSave(d.email.empty() ? e : d.email, d.refresh);      // refresh tokens rotate: keep the new one
                if (onLoggedIn) onLoggedIn();
            }
            else RememberClear();                                             // expired / revoked
            Invalidate();
        };
    }, false);
}

void LoginPage::DoLogin() {
    if (busy_) return;
    if (GetTickCount64() < lockUntil_) { Toast(Tr("locked_wait"), true); return; }
    std::wstring email = Trim(GetText(eEmail_)), pw = GetText(ePw_);
    if (!Val::Email(email)) { Toast(Tr("bad_email"), true); return; }
    if (pw.empty()) { Toast(Tr("pw_required"), true); return; }
    busy_ = true; Invalidate();
    bool rem = remember_ && AppSettings::staySignedIn;
    Async([this, email, pw = std::move(pw), rem]() mutable -> std::function<void()> {
        AuthData d = AuthSignIn(email, pw);
        SecureZeroMemory(&pw[0], pw.size() * sizeof(wchar_t));
        return [this, d, email, rem] {
            busy_ = false;
            if (d.ok) {
                failCount_ = 0;
                ApplyAuth(d);
                if (rem) RememberSave(email, d.refresh); else RememberClear();
                SetWindowTextW(ePw_, L"");
                if (onLoggedIn) onLoggedIn();
            }
            else {
                if (++failCount_ >= 5) { failCount_ = 0; lockUntil_ = GetTickCount64() + 30000; }   // slow down password guessing
                Toast(d.errKey ? Tr(d.errKey) : d.error, true);
            }
            Invalidate();
        };
    }, false);
}

void LoginPage::Forgot() {
    if (onNavigate) onNavigate(PageId::ResetPassword, Trim(GetText(eEmail_)));
}

void LoginPage::ShowInfo(const char* titleKey, const char* textKey) {
    MessageBoxW(GetAncestor(hwnd_, GA_ROOT), Tr(textKey).c_str(), Tr(titleKey).c_str(),
        MB_OK | MB_ICONINFORMATION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0));
}

void LoginPage::OnHit(int id) {
    switch (id) {
    case kLogin: DoLogin(); break;
    case kForgot: Forgot(); break;
    case kRegister: if (onNavigate) onNavigate(PageId::Register, GetText(eEmail_)); break;
    case kRemember: remember_ = !remember_; Invalidate(); break;
    case kEye:
        showPw_ = !showPw_;
        SendMessageW(ePw_, EM_SETPASSWORDCHAR, showPw_ ? 0 : 0x25CF, 0);
        InvalidateRect(ePw_, nullptr, TRUE);
        Invalidate(); break;
    case kTerms: ShowInfo("terms_link", "terms_text"); break;
    case kPrivacy: ShowInfo("privacy_link", "privacy_text"); break;
    }
}

float LoginPage::DrawBody(Graphics& g, float y) {
    float sw = sideW_ > 0 ? sideW_ : S(300), mw = W_ - sw;
    float cw = std::min(mw - S(48), S(560)), x = sw + (mw - cw) / 2, pad = S(32), ix = x + pad, iw = cw - 2 * pad;
    float cardH = S(560), total = S(110) + cardH + S(60);
    y = std::max(S(24), (H_ - total) / 2 - S(8));

    P_.Txt(g, Tr("login_title") + L"!", *fTitle_, Theme::Teal, RectF(x, y, cw, S(48)), 0);
    P_.Txt(g, Tr("login_sub"), *fBody_, Theme::Muted, RectF(x, y + S(50), cw, S(30)), 0);
    y += S(100);

    Card(g, RectF(x, y, cw, cardH));
    float cy = y + S(28);
    P_.FillRR(g, RectF(ix, cy, S(80), S(4)), S(2), Theme::Gold);
    P_.Txt(g, Tr("acct_login"), *fSmallB_, Theme::Gold, RectF(ix, cy + S(10), iw, S(22)), 0);
    cy += S(46);

    P_.Txt(g, Tr("email"), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
    Field(g, eEmail_, RectF(ix, cy + S(22), iw, S(48)));
    cy += S(86);
    P_.Txt(g, Tr("password"), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
    RectF pb(ix, cy + S(22), iw, S(48));
    Field(g, ePw_, pb, S(40));
    {   // eye icon (slashed = hidden)
        RectF er(pb.GetRight() - S(42), pb.Y, S(38), pb.Height);
        AddHit(kEye, er, true);
        Color ec = hover_ == kEye ? Theme::Teal : Theme::Muted;
        P_.Icon(g, L"\xE7B3", *fIconL_, ec, er);
        if (!showPw_) {
            RectF m = P_.M(er); Pen pen(ec, S(2));
            g.DrawLine(&pen, m.X + S(9), m.GetBottom() - S(12), m.GetRight() - S(9), m.Y + S(12));
        }
    }
    cy += S(88);
    CheckBox(g, kRemember, RectF(ix, cy, iw * 0.5f, S(34)), remember_, Tr("remember_me"));
    Link(g, kForgot, RectF(ix + iw * 0.45f, cy, iw * 0.55f, S(34)), Tr("forgot_pw"), 2);
    cy += S(52);
    Btn(g, kLogin, RectF(ix, cy, iw, S(54)), L"\xE72E", busy_ ? Tr("loading") : Tr("login_btn"), 0, !busy_);
    cy += S(54) + S(16);
    Btn(g, kRegister, RectF(ix, cy, iw, S(48)), nullptr, Tr("no_account") + L" " + Tr("register_link"), 1);
    cy += S(48) + S(20);
    P_.FillRR(g, RectF(ix, cy, iw, 1), 0.5f, Theme::Border);
    cy += S(16);
    P_.Txt(g, Tr("pref_lang"), *fSmallB_, Theme::Muted, RectF(ix, cy + S(2), iw - S(200), S(36)), 0);
    Place(cLang_, RectF(ix + iw - S(190), cy, S(190), S(40)));
    cy += S(52);
    float half = iw / 2 - S(10);
    Link(g, kTerms, RectF(ix, cy, half, S(28)), Tr("terms_link"), 2);
    P_.Txt(g, L"\u2022", *fBody_, Theme::Muted, RectF(ix + iw / 2 - S(10), cy, S(20), S(28)), 1);
    Link(g, kPrivacy, RectF(ix + iw / 2 + S(10), cy, half, S(28)), Tr("privacy_link"), 0);

    P_.Txt(g, Tr("kind_footer"), *fSmall_, Theme::Muted, RectF(x, y + cardH + S(14), cw, S(24)), 1);
    return y + cardH + S(50);
}
