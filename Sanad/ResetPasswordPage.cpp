#include "ResetPasswordPage.h"
#include "Auth.h"
#include "Validate.h"

using namespace Gdiplus;

namespace { enum { kBack = 10, kSend, kReset, kResend, kChange, kShowPw }; }

void ResetPasswordPage::OnCreate() {
    eEmail_ = AddEdit(0, 120); eCode_ = AddEdit(0, 12); eNew_ = AddEdit(EF_PASSWORD); eConf_ = AddEdit(EF_PASSWORD);
    logo_ = LoadLogoFile();
}

void ResetPasswordPage::SetEmail(const std::wstring& e) { SetWindowTextW(eEmail_, e.c_str()); }

void ResetPasswordPage::SendCode() {
    if (busy_) return;
    std::wstring email = Trim(GetText(eEmail_));
    if (!Val::Email(email)) { Toast(Tr("bad_email"), true); return; }
    if (GetTickCount64() - lastSend_ < 60000 && email == email_) { Toast(Tr("reset_wait"), true); return; }   // Supabase allows one mail per minute
    busy_ = true; Invalidate();
    Async([this, email]() -> std::function<void()> {
        int st = AuthSendRecoveryCode(email);
        return [this, st, email] {
            busy_ = false;
            if (st == 200) {
                email_ = email; step_ = 1; lastSend_ = GetTickCount64();
                SetWindowTextW(eCode_, L"");
                Toast(Tr("reset_code_sent"));
            }
            else if (st == 429) Toast(Tr("reset_wait"), true);
            else if (st == 0) Toast(Tr("offline"), true);
            else Toast(Tr("reset_limit"), true);
            Invalidate();
        };
    }, false);
}

void ResetPasswordPage::DoReset() {
    if (busy_) return;
    std::wstring code = Val::Digits(Trim(GetText(eCode_))), pw = GetText(eNew_), cf = GetText(eConf_);
    bool digits = code.size() >= 6 && code.size() <= 10;
    for (wchar_t c : code) if (c < L'0' || c > L'9') digits = false;
    if (!digits) { Toast(Tr("bad_code_fmt"), true); return; }
    if (!Val::StrongPw(pw)) { Toast(Tr("pw_rules"), true); return; }
    if (pw != cf) { Toast(Tr("pw_mismatch"), true); return; }
    SecureZeroMemory(&cf[0], cf.size() * sizeof(wchar_t));
    busy_ = true; Invalidate();
    Async([this, email = email_, code, pw = std::move(pw)]() mutable -> std::function<void()> {
        ResetResult r = AuthResetPassword(email, code, pw);
        SecureZeroMemory(&pw[0], pw.size() * sizeof(wchar_t));
        return [this, r, email] {
            busy_ = false;
            if (r.ok) {
                for (HWND h : { eCode_, eNew_, eConf_ }) SetWindowTextW(h, L"");
                Toast(Tr("pw_updated"));
                if (onNavigate) onNavigate(PageId::Login, email);
            }
            else Toast(r.errKey ? Tr(r.errKey) : r.error, true);
            Invalidate();
        };
    }, false);
}

void ResetPasswordPage::OnHit(int id) {
    switch (id) {
    case kBack: if (onBack) onBack(); break;
    case kSend: case kResend: SendCode(); break;
    case kReset: DoReset(); break;
    case kChange: step_ = 0; Invalidate(); break;
    case kShowPw:
        showPw_ = !showPw_;
        for (HWND h : { eNew_, eConf_ }) { SendMessageW(h, EM_SETPASSWORDCHAR, showPw_ ? 0 : 0x25CF, 0); InvalidateRect(h, nullptr, TRUE); }
        Invalidate(); break;
    }
}

float ResetPasswordPage::DrawBody(Graphics& g, float y) {
    float sw = sideW_ > 0 ? sideW_ : S(300), mw = W_ - sw;
    float cw = std::min(mw - S(48), S(560)), x = sw + (mw - cw) / 2, pad = S(32), ix = x + pad, iw = cw - 2 * pad;
    float cardH = step_ == 0 ? S(330) : S(640), total = S(160) + cardH;
    y = std::max(S(20), (H_ - total) / 2 - S(8));

    Btn(g, kBack, RectF(x, y, S(230), S(42)), L"\xE72B", Tr("back_login"), 1);
    y += S(56);
    P_.Txt(g, Tr("reset_title"), *fTitle_, Theme::Teal, RectF(x, y, cw, S(48)), 0);
    P_.Txt(g, Tr("reset_sub"), *fBody_, Theme::Muted, RectF(x, y + S(50), cw, S(46)), 0, true);
    y += S(104);

    Card(g, RectF(x, y, cw, cardH));
    float cy = y + S(28);
    P_.FillRR(g, RectF(ix, cy, S(80), S(4)), S(2), Theme::Gold);
    P_.Txt(g, Tr("sec_reset"), *fSmallB_, Theme::Gold, RectF(ix, cy + S(10), iw, S(22)), 0);
    cy += S(46);

    if (step_ == 0) {
        P_.Txt(g, Tr("email"), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
        Field(g, eEmail_, RectF(ix, cy + S(22), iw, S(48)));
        cy += S(96);
        Btn(g, kSend, RectF(ix, cy, iw, S(54)), L"\xE715", busy_ ? Tr("loading") : Tr("send_code"), 0, !busy_);
    }
    else {
        P_.Txt(g, Tr("code_sent_to"), *fSmall_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
        P_.Txt(g, email_, *fBodyB_, Theme::Text, RectF(ix, cy + S(22), iw - S(170), S(28)), 0);
        Link(g, kChange, RectF(ix + iw - S(170), cy + S(22), S(170), S(28)), Tr("change_email"), 2);
        cy += S(64);
        P_.Txt(g, Tr("code_lbl"), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
        Field(g, eCode_, RectF(ix, cy + S(22), iw, S(48)));
        cy += S(86);
        P_.Txt(g, Tr("new_pw"), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
        Field(g, eNew_, RectF(ix, cy + S(22), iw, S(48)));
        cy += S(86);
        P_.Txt(g, Tr("conf_pw"), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
        Field(g, eConf_, RectF(ix, cy + S(22), iw, S(48)));
        cy += S(80);
        P_.Txt(g, Tr("pw_rules"), *fSmall_, Theme::Muted, RectF(ix, cy, iw, S(22)), 0);
        cy += S(30);
        CheckBox(g, kShowPw, RectF(ix, cy, iw, S(34)), showPw_, Tr("show_pw"));
        cy += S(48);
        Btn(g, kReset, RectF(ix, cy, iw, S(54)), L"\xE72E", busy_ ? Tr("loading") : Tr("reset_btn"), 0, !busy_);
        cy += S(54) + S(14);
        Link(g, kResend, RectF(ix, cy, iw, S(30)), Tr("resend_code"), 1);
    }
    return y + cardH + S(40);
}
