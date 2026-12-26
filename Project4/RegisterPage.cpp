#include "RegisterPage.h"
#include "Auth.h"
#include "Governorates.h"
#include "Validate.h"

using namespace Gdiplus;

namespace { enum { kBack = 10, kCreate, kClear, kLogin, kShowPw, kAgree, kTerms }; }

void RegisterPage::OnCreate() {
    eName_ = AddEdit(); eEmail_ = AddEdit(); ePhone_ = AddEdit(); eArea_ = AddEdit();
    ePw_ = AddEdit(true); eConf_ = AddEdit(true);
    cGov_ = AddCombo(); cLang_ = AddCombo();
    logo_ = LoadLogoFile();
}

void RegisterPage::OnLang() {
    int gsel = std::max(0, (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0));
    SendMessageW(cGov_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)Tr("select_gov").c_str());
    for (const Gov& gv : Governorates()) SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)GovName(gv.key).c_str());
    SendMessageW(cGov_, CB_SETCURSEL, gsel, 0);

    SendMessageW(cLang_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cLang_, CB_ADDSTRING, 0, (LPARAM)L"\u0627\u0644\u0639\u0631\u0628\u064A\u0629");
    SendMessageW(cLang_, CB_ADDSTRING, 0, (LPARAM)L"English");
    SendMessageW(cLang_, CB_ADDSTRING, 0, (LPARAM)L"Fran\u00E7ais");
    SendMessageW(cLang_, CB_SETCURSEL, Loc::Current() == Lang::Ar ? 0 : Loc::Current() == Lang::Fr ? 2 : 1, 0);
}

void RegisterPage::OnCombo(HWND c) {
    if (c != cLang_) return;
    int i = (int)SendMessageW(cLang_, CB_GETCURSEL, 0, 0);         // the whole app switches language immediately
    Loc::Set(i == 0 ? Lang::Ar : i == 2 ? Lang::Fr : Lang::En);
    ApplyLang(); OnLang(); Invalidate();
    if (onLanguageChanged) onLanguageChanged();
}

void RegisterPage::ClearForm() {
    for (HWND h : { eName_, eEmail_, ePhone_, eArea_, ePw_, eConf_ }) SetWindowTextW(h, L"");
    SendMessageW(cGov_, CB_SETCURSEL, 0, 0);
    agree_ = false; showPw_ = false;
    for (HWND h : { ePw_, eConf_ }) { SendMessageW(h, EM_SETPASSWORDCHAR, 0x25CF, 0); InvalidateRect(h, nullptr, TRUE); }
    Invalidate();
}

void RegisterPage::DoRegister() {
    if (busy_) return;
    std::wstring name = Trim(GetText(eName_)), email = Trim(GetText(eEmail_)), phone = Trim(GetText(ePhone_)), area = Trim(GetText(eArea_));
    std::wstring pw = GetText(ePw_), cf = GetText(eConf_);
    int gi = (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0), li = (int)SendMessageW(cLang_, CB_GETCURSEL, 0, 0);

    if (name.empty() || name.size() > 80) { Toast(Tr("name_required"), true); return; }
    if (!Val::Email(email)) { Toast(Tr("bad_email"), true); return; }
    if (!Val::Phone(phone)) { Toast(Tr("bad_phone"), true); return; }
    if (gi <= 0 || gi > (int)Governorates().size()) { Toast(Tr("gov_required"), true); return; }
    if (area.size() > 60) area.resize(60);
    if (!Val::StrongPw(pw)) { Toast(Tr("pw_rules"), true); return; }
    if (pw != cf) { Toast(Tr("pw_mismatch"), true); return; }
    if (!agree_) { Toast(Tr("terms_required"), true); return; }

    std::wstring gov = Governorates()[gi - 1].key, lang = li == 0 ? L"ar" : li == 2 ? L"fr" : L"en";
    SecureZeroMemory(&cf[0], cf.size() * sizeof(wchar_t));
    busy_ = true; Invalidate();
    Async([this, email, pw = std::move(pw), name, phone, gov, area, lang]() mutable -> std::function<void()> {
        AuthData d = AuthSignUp(email, pw, name, phone, gov, area, lang);
        SecureZeroMemory(&pw[0], pw.size() * sizeof(wchar_t));
        return [this, d, email] {
            busy_ = false;
            if (!d.ok) { Toast(d.errKey ? Tr(d.errKey) : d.error, true); Invalidate(); return; }
            ClearForm();
            if (d.needConfirm) {                                  // normal case: confirm the e-mail, then log in
                MessageBoxW(GetAncestor(hwnd_, GA_ROOT), Tr("reg_confirm").c_str(), L"Sanad", MB_OK | MB_ICONINFORMATION |
                    (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0));
                if (onNavigate) onNavigate(PageId::Login, email);
            }
            else { ApplyAuth(d); if (onLoggedIn) onLoggedIn(); }
        };
    }, false);
}

void RegisterPage::OnHit(int id) {
    switch (id) {
    case kBack: if (onNavigate) onNavigate(PageId::Home, L""); break;
    case kCreate: DoRegister(); break;
    case kClear: ClearForm(); break;
    case kLogin: if (onNavigate) onNavigate(PageId::Login, GetText(eEmail_)); break;
    case kShowPw:
        showPw_ = !showPw_;
        for (HWND h : { ePw_, eConf_ }) { SendMessageW(h, EM_SETPASSWORDCHAR, showPw_ ? 0 : 0x25CF, 0); InvalidateRect(h, nullptr, TRUE); }
        Invalidate(); break;
    case kAgree: agree_ = !agree_; Invalidate(); break;
    case kTerms:
        MessageBoxW(GetAncestor(hwnd_, GA_ROOT), Tr("terms_text").c_str(), Tr("terms_link").c_str(),
            MB_OK | MB_ICONINFORMATION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0));
        break;
    }
}

float RegisterPage::DrawBody(Graphics& g, float y) {
    float sw = sideW_ > 0 ? sideW_ : S(300), mw = W_ - sw;
    float cw = std::min(mw - S(48), S(860)), x = sw + (mw - cw) / 2, pad = S(32), ix = x + pad, iw = cw - 2 * pad;
    float colW = (iw - S(24)) / 2, c2 = ix + colW + S(24);
    float cardH = S(800), total = S(150) + cardH + S(50);
    y = std::max(S(20), (H_ - total) / 2 - S(8));

    Btn(g, kBack, RectF(x, y, S(190), S(42)), L"\xE72B", Tr("back_home"), 1);
    y += S(56);
    P_.Txt(g, Tr("create_title"), *fTitle_, Theme::Teal, RectF(x, y, cw, S(48)), 0);
    P_.Txt(g, Tr("create_sub"), *fBody_, Theme::Muted, RectF(x, y + S(50), cw, S(28)), 0);
    y += S(96);

    Card(g, RectF(x, y, cw, cardH));
    float cy = y + S(26);
    P_.FillRR(g, RectF(ix, cy, S(80), S(4)), S(2), Theme::Gold);
    P_.Txt(g, Tr("sec_personal"), *fSmallB_, Theme::Gold, RectF(ix, cy + S(10), iw, S(22)), 0);
    cy += S(44);
    auto lbl = [&](const char* k, float lx) { P_.Txt(g, Tr(k), *fSmallB_, Theme::Muted, RectF(lx, cy, colW, S(20)), 0); };

    lbl("full_name", ix);  Field(g, eName_, RectF(ix, cy + S(22), colW, S(48)));
    lbl("email", c2);      Field(g, eEmail_, RectF(c2, cy + S(22), colW, S(48)));
    cy += S(90);
    lbl("phone", ix);      Field(g, ePhone_, RectF(ix, cy + S(22), colW, S(48)));
    lbl("lbl_gov", c2);    Place(cGov_, RectF(c2, cy + S(24), colW, S(44)));
    cy += S(90);
    lbl("area_city", ix);  Field(g, eArea_, RectF(ix, cy + S(22), colW, S(48)));
    lbl("pref_lang", c2);  Place(cLang_, RectF(c2, cy + S(24), colW, S(44)));
    cy += S(100);

    P_.Txt(g, Tr("sec_account"), *fSmallB_, Theme::Gold, RectF(ix, cy, iw, S(22)), 0);
    cy += S(30);
    lbl("password", ix);   Field(g, ePw_, RectF(ix, cy + S(22), colW, S(48)));
    lbl("conf_pw", c2);    Field(g, eConf_, RectF(c2, cy + S(22), colW, S(48)));
    cy += S(82);
    P_.Txt(g, Tr("pw_rules"), *fSmall_, Theme::Muted, RectF(ix, cy, iw, S(22)), 0);
    cy += S(32);
    CheckBox(g, kShowPw, RectF(ix, cy, iw, S(34)), showPw_, Tr("show_pw"));
    cy += S(42);
    {   // "I agree to the  Terms & Conditions"
        float te = 0;
        CheckBox(g, kAgree, RectF(ix, cy, S(40) + TextW(g, Tr("agree_prefix"), *fBody_), S(34)), agree_, Tr("agree_prefix"), &te);
        Link(g, kTerms, RectF(te, cy, std::max(S(140), iw - (te - ix)), S(34)), Tr("terms_link"), 0);
    }
    cy += S(56);
    float bw = (iw - S(16)) * 0.62f;
    Btn(g, kCreate, RectF(ix, cy, bw, S(54)), L"\xE77B", busy_ ? Tr("loading") : Tr("create_btn"), 0, !busy_);
    Btn(g, kClear, RectF(ix + bw + S(16), cy, iw - bw - S(16), S(54)), L"\xE894", Tr("clear_btn"), 1, !busy_);
    cy += S(54) + S(16);
    Btn(g, kLogin, RectF(ix, cy, iw, S(48)), nullptr, Tr("have_account") + L" " + Tr("login_link"), 1);

    P_.Txt(g, Tr("kind_footer2"), *fSmall_, Theme::Muted, RectF(x, y + cardH + S(14), cw, S(24)), 1);
    return y + cardH + S(50);
}
