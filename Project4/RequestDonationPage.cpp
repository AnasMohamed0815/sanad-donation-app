#include "RequestDonationPage.h"
#include "Governorates.h"
#include "Validate.h"

using namespace Gdiplus;

namespace { enum { kConfirm = 10, kCancel, kQtyDec, kQtyInc }; }

void RequestDonationPage::OnCreate() {
    eQty_ = AddEdit(EF_NUMBER, 4); eName_ = AddEdit(0, 80); ePhone_ = AddEdit(0, 20);
    eCity_ = AddEdit(0, 60); ePickup_ = AddEdit(0, 150); eMsg_ = AddEdit(EF_MULTILINE, 500);
    cGov_ = AddCombo(); dDate_ = AddDate();
}

void RequestDonationPage::OnLang() {
    int gsel = std::max(0, (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0));
    SendMessageW(cGov_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)Tr("select_opt").c_str());
    for (const Gov& gv : Governorates()) SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)GovName(gv.key).c_str());
    SendMessageW(cGov_, CB_SETCURSEL, gsel, 0);
    ClearErrors();
}

void RequestDonationPage::ClearErrors() { for (auto& e : errors_) e.clear(); }

void RequestDonationPage::OnCombo(HWND c) { if (c == cGov_) errors_[R_GOV].clear(); }

void RequestDonationPage::OnEdit(HWND c) {
    if (c == eQty_) errors_[R_QTY].clear(); else if (c == eName_) errors_[R_NAME].clear(); else if (c == ePhone_) errors_[R_PHONE].clear();
    else if (c == eCity_) errors_[R_CITY].clear(); else if (c == ePickup_) errors_[R_PICKUP].clear(); else if (c == eMsg_) errors_[R_MSG].clear();
}

void RequestDonationPage::ClearForm() {
    SetWindowTextW(eQty_, L"1");
    SetWindowTextW(eName_, pre_.name.c_str()); SetWindowTextW(ePhone_, pre_.phone.c_str()); SetWindowTextW(eCity_, pre_.city.c_str());
    SetWindowTextW(ePickup_, L""); SetWindowTextW(eMsg_, L"");
    int gi = 0, i = 1;
    for (const Gov& gv : Governorates()) { if (pre_.gov == gv.key) gi = i; ++i; }
    SendMessageW(cGov_, CB_SETCURSEL, gi, 0);
    SYSTEMTIME now{}; GetLocalTime(&now);                                  // pickup date: tomorrow .. +60 days
    FILETIME ft; SystemTimeToFileTime(&now, &ft);
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    SYSTEMTIME lim[2] = { now, now };
    u.QuadPart += 60ULL * 864000000000ULL; ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart; FileTimeToSystemTime(&ft, &lim[1]);
    DateTime_SetRange(dDate_, GDTR_MIN | GDTR_MAX, lim);
    SystemTimeToFileTime(&now, &ft); u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime; u.QuadPart += 864000000000ULL;
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart; SYSTEMTIME tm{}; FileTimeToSystemTime(&ft, &tm);
    DateTime_SetSystemtime(dDate_, GDT_VALID, &tm);
    ClearErrors(); Invalidate();
}

void RequestDonationPage::Load() {
    loading_ = true; error_.clear(); Invalidate();
    Session s = Session::Get();
    std::wstring id = id_;
    Async([this, s, id]() -> std::function<void()> {
        Sum d; Pre p; std::wstring err;
        if (!s.IsLoggedIn()) {
            d.id = id.empty() ? L"d-1001" : id; d.title = L"Warm winter blankets"; d.cat = L"blankets"; d.avail = 6; d.donor = L"Nora"; d.donorGov = L"Cairo";
            p.name = L"Ahmed Samir"; p.phone = L"01012345678"; p.gov = L"Giza"; p.city = L"Dokki";
        }
        else if (!IsUuidStr(id)) err = Tr("not_found");
        else {
            ApiResult r = RestGet(s, L"v_donation_details?select=id,title,category,quantity,status,image_url,donor_id,donor_name,governorate,already_requested&id=eq." + id, 1);
            if (!r.ok) err = r.error;
            else if (r.rows.empty() || r.rows[0][L"status"] != L"available") err = Tr("not_found");
            else {
                JsonRow& x = r.rows[0];
                d.id = x[L"id"]; d.title = x[L"title"]; d.cat = x[L"category"]; d.avail = _wtoi(x[L"quantity"].c_str());
                d.donor = x[L"donor_name"]; d.donorGov = x[L"governorate"]; d.imageUrl = x[L"image_url"];
                if (x[L"donor_id"] == s.userId) err = Tr("rerr_own");
                else if (x[L"already_requested"] == L"true") err = Tr("rerr_dup");
                if (d.imageUrl.rfind(L"https://", 0) == 0) {
                    HttpResponse h = HttpRequest(L"GET", d.imageUrl, L"Accept: image/*\r\n", "", 8000);
                    if (h.Ok()) d.img = std::move(h.body);
                }
            }
            ApiResult pr = RestGet(s, L"profiles?select=full_name,phone,governorate,area&id=eq." + s.userId, 1);   // pre-fill the form
            if (pr.ok && !pr.rows.empty()) { JsonRow& x = pr.rows[0]; p.name = x[L"full_name"]; p.phone = x[L"phone"]; p.gov = x[L"governorate"]; p.city = x[L"area"]; }
        }
        return [this, d, p, err] { s_ = d; pre_ = p; error_ = err; img_ = BitmapFromBytes(d.img); loading_ = false; ClearForm(); };
    }, true);
}

bool RequestDonationPage::Validate(std::wstring& phone, SYSTEMTIME& date) {
    ClearErrors();
    std::wstring qs = Val::Digits(Trim(GetText(eQty_))), name = Trim(GetText(eName_)), city = Trim(GetText(eCity_)),
        pickup = Trim(GetText(ePickup_)), msg = GetText(eMsg_);
    int qty = _wtoi(qs.c_str());
    if (qty < 1 || qty > s_.avail) errors_[R_QTY] = Loc::T("rerr_qty", std::to_wstring(std::max(1, s_.avail)));
    if (!Val::PersonName(name)) errors_[R_NAME] = Tr("rerr_name");
    if (!Val::EgPhone(GetText(ePhone_), phone)) errors_[R_PHONE] = Tr("rerr_phone");
    if (SendMessageW(cGov_, CB_GETCURSEL, 0, 0) < 1) errors_[R_GOV] = Tr("gov_required");
    if (city.size() < 2 || city.size() > 60) errors_[R_CITY] = Tr("rerr_city");
    if (pickup.size() < 5 || pickup.size() > 150) errors_[R_PICKUP] = Tr("rerr_pickup");
    if (msg.size() > 500) errors_[R_MSG] = Tr("rerr_msg");
    DateTime_GetSystemtime(dDate_, &date);
    SYSTEMTIME now{}; GetLocalTime(&now);
    auto key = [](const SYSTEMTIME& s) { return (int)s.wYear * 10000 + (int)s.wMonth * 100 + (int)s.wDay; };
    FILETIME ft; SystemTimeToFileTime(&now, &ft); ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    u.QuadPart += 60ULL * 864000000000ULL; ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart; SYSTEMTIME lim{}; FileTimeToSystemTime(&ft, &lim);
    if (key(date) < key(now) || key(date) > key(lim)) errors_[R_DATE] = Tr("rerr_date");
    for (auto& e : errors_) if (!e.empty()) return false;
    return true;
}

void RequestDonationPage::Submit() {
    if (busy_ || !error_.empty() || s_.id.empty()) return;
    std::wstring phone; SYSTEMTIME date{};
    if (!Validate(phone, date)) { Toast(Tr("fix_fields"), true); Invalidate(); return; }
    Session s = Session::Get();
    if (!s.IsLoggedIn()) { Toast(Tr("demo_mode"), true); return; }
    int gi = (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0);
    wchar_t db[16]; swprintf_s(db, L"%04d-%02d-%02d", (int)date.wYear, (int)date.wMonth, (int)date.wDay);
    std::wstring msg = Trim(GetText(eMsg_));
    std::string body = "{\"p_donation_id\":" + JStr(s_.id) + ",\"p_quantity\":" + std::to_string(_wtoi(Val::Digits(Trim(GetText(eQty_))).c_str())) +
        ",\"p_full_name\":" + JStr(Trim(GetText(eName_))) + ",\"p_phone\":" + JStr(phone) + ",\"p_governorate\":" + JStr(Governorates()[gi - 1].key) +
        ",\"p_city\":" + JStr(Trim(GetText(eCity_))) + ",\"p_pickup_location\":" + JStr(Trim(GetText(ePickup_))) +
        ",\"p_pickup_date\":" + JStr(db) + ",\"p_message\":" + (msg.empty() ? std::string("null") : JStr(msg)) + "}";
    busy_ = true; Invalidate();
    Async([this, s, body]() -> std::function<void()> {
        ApiResult r = RpcCall(s, L"create_donation_request", body);
        return [this, r] {
            busy_ = false;
            if (!r.ok) {
                const std::wstring& e = r.error;
                std::wstring m = e.find(L"ERR_OWN") != std::wstring::npos ? Tr("rerr_own")
                    : e.find(L"ERR_QTY") != std::wstring::npos ? Tr("rerr_qtychanged")
                    : e.find(L"ERR_NOT_FOUND") != std::wstring::npos ? Tr("not_found")
                    : e.find(L"ERR_AUTH") != std::wstring::npos ? Tr("login_needed")
                    : (e.find(L"one_pending") != std::wstring::npos || e.find(L"duplicate") != std::wstring::npos) ? Tr("rerr_dup") : e;
                Toast(m, true); Invalidate(); return;
            }
            std::wstring id;                                      // the RPC returns the new request id as a JSON string
            for (wchar_t c : r.raw) if (c != L'"' && !iswspace(c)) id += c;
            Toast(Loc::T("req_success", ShortId(id)));
            if (onNavigate) onNavigate(PageId::MyActivity, L"requests");
        };
    }, false);
}

void RequestDonationPage::OnHit(int id) {
    switch (id) {
    case kConfirm: Submit(); break;
    case kCancel: if (Confirm(Tr("leave_confirm"))) { ClearForm(); if (onBack) onBack(); } break;
    case kQtyDec: { int q = std::max(1, _wtoi(GetText(eQty_).c_str()) - 1); SetWindowTextW(eQty_, std::to_wstring(q).c_str()); break; }
    case kQtyInc: { int q = std::min(std::max(1, s_.avail), _wtoi(GetText(eQty_).c_str()) + 1); SetWindowTextW(eQty_, std::to_wstring(q).c_str()); break; }
    }
}

void RequestDonationPage::Err(Graphics& g, Fld f, RectF below) {
    if (!errors_[f].empty()) P_.Txt(g, errors_[f], *fSmall_, Theme::Danger, below, 0);
}

float RequestDonationPage::DrawBody(Graphics& g, float y) {
    float x = S(32), w = W_ - S(64), gap = S(24);
    if (loading_) return Notice(g, x, y, w, Tr("loading"));
    if (!error_.empty()) return Notice(g, x, y, w, error_, true);

    float lw = std::min(S(380), w * 0.36f), rx = x + lw + gap, rw = w - lw - gap, pad = S(24);

    // ---------------- left: donation summary + donor information
    float lh = S(740);
    Card(g, RectF(x, y, lw, lh));
    RectF pic(x + S(16), y + S(16), lw - S(32), S(210));
    {
        GraphicsState st = g.Save();
        GraphicsPath gp; RectF m = P_.M(pic); float d = S(28);
        gp.AddArc(m.X, m.Y, d, d, 180, 90); gp.AddArc(m.GetRight() - d, m.Y, d, d, 270, 90);
        gp.AddArc(m.GetRight() - d, m.GetBottom() - d, d, d, 0, 90); gp.AddArc(m.X, m.GetBottom() - d, d, d, 90, 90); gp.CloseFigure();
        g.SetClip(&gp, CombineModeIntersect);
        if (img_) Painter::DrawCover(g, img_.get(), m);
        else { LinearGradientBrush br(m, Theme::Cream, Theme::HoverBg, LinearGradientModeVertical); g.FillRectangle(&br, m); }
        g.Restore(st);
        if (!img_) P_.Txt(g, Tr("no_image"), *fBody_, Theme::Muted, pic, 1);
    }
    float cy = y + S(244), ix = x + pad, iw = lw - 2 * pad;
    P_.Txt(g, s_.title, *fH2_, Theme::Teal, RectF(ix, cy, iw, S(34)), 0);
    cy += S(46);
    auto pair = [&](const char* k, const std::wstring& v) {
        P_.Txt(g, Tr(k), *fSmallB_, Theme::Muted, RectF(ix, cy, iw, S(20)), 0);
        P_.Txt(g, v.empty() ? Tr("na") : v, *fBodyB_, Theme::Text, RectF(ix, cy + S(22), iw, S(26)), 0);
        cy += S(58);
    };
    pair("col_id", ShortId(s_.id)); pair("lbl_category", CatText(s_.cat)); pair("avail_qty", std::to_wstring(s_.avail));
    P_.FillRR(g, RectF(ix, cy, iw, 1), 0.5f, Theme::Border);
    cy += S(14);
    P_.Txt(g, Tr("donor_info"), *fH2_, Theme::Teal, RectF(ix, cy, iw, S(30)), 0);
    cy += S(40);
    pair("donor_lbl", s_.donor); pair("location_lbl", s_.donorGov.empty() ? L"" : GovName(s_.donorGov));

    // ---------------- right: request form
    float rh = S(740);
    Card(g, RectF(rx, y, rw, rh));
    float fx = rx + pad, fw = rw - 2 * pad, colW = (fw - S(24)) / 2, c2 = fx + colW + S(24);
    P_.Txt(g, Tr("req_details"), *fH2_, Theme::Text, RectF(fx, y + S(12), fw, S(40)), 0);
    float fy = y + S(58);
    auto lbl = [&](const char* k, float lx, float lw2, bool optional = false) {
        P_.Txt(g, Tr(k) + (optional ? L" " + Tr("optional") : L""), *fSmallB_, Theme::Muted, RectF(lx, fy, lw2, S(20)), 0);
    };
    lbl("col_req_qty", fx, colW);
    RectF qb(fx, fy + S(22), colW, S(46));
    Field(g, eQty_, qb, S(84));
    { Btn(g, kQtyDec, RectF(qb.GetRight() - S(80), qb.Y + S(6), S(34), S(34)), nullptr, L"-", 1);
      Btn(g, kQtyInc, RectF(qb.GetRight() - S(40), qb.Y + S(6), S(34), S(34)), nullptr, L"+", 1); }
    Err(g, R_QTY, RectF(fx, fy + S(70), colW, S(20)));
    lbl("benef_name", c2, colW);  Field(g, eName_, RectF(c2, fy + S(22), colW, S(46)));  Err(g, R_NAME, RectF(c2, fy + S(70), colW, S(20)));
    fy += S(98);
    lbl("phone", fx, colW);       Field(g, ePhone_, RectF(fx, fy + S(22), colW, S(46)));  Err(g, R_PHONE, RectF(fx, fy + S(70), colW, S(20)));
    lbl("lbl_gov", c2, colW);     Place(cGov_, RectF(c2, fy + S(24), colW, S(42)));        Err(g, R_GOV, RectF(c2, fy + S(70), colW, S(20)));
    fy += S(98);
    lbl("area_city", fx, colW);   Field(g, eCity_, RectF(fx, fy + S(22), colW, S(46)));    Err(g, R_CITY, RectF(fx, fy + S(70), colW, S(20)));
    lbl("pickup_date", c2, colW); Place(dDate_, RectF(c2, fy + S(24), colW, S(42)));       Err(g, R_DATE, RectF(c2, fy + S(70), colW, S(20)));
    fy += S(98);
    lbl("pickup_loc", fx, fw);    Field(g, ePickup_, RectF(fx, fy + S(22), fw, S(46)));    Err(g, R_PICKUP, RectF(fx, fy + S(70), fw, S(20)));
    fy += S(98);
    lbl("add_msg", fx, fw, true); Field(g, eMsg_, RectF(fx, fy + S(22), fw, S(110)), 0, true); Err(g, R_MSG, RectF(fx, fy + S(134), fw, S(20)));
    fy += S(170);
    float bw = (fw - S(14)) / 2;
    Btn(g, kConfirm, RectF(fx, fy, bw * 1.1f, S(52)), L"\xE73E", busy_ ? Tr("req_sending") : Tr("confirm_req"), 0, !busy_);
    Btn(g, kCancel, RectF(fx + bw * 1.1f + S(14), fy, fw - bw * 1.1f - S(14), S(52)), L"\xE711", Tr("cancel_req"), 2, !busy_);
    return y + std::max(lh, rh);
}
