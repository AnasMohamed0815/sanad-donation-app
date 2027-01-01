#include "AddDonationPage.h"
#include "Governorates.h"
#include <fstream>
#include <objbase.h>
#include <commdlg.h>

#pragma comment(lib, "comdlg32.lib")

using namespace Gdiplus;

namespace {
    enum { kUpload = 10, kRemove, kSubmit, kClear, kCancel, kQtyDec, kQtyInc };
    const char* const kCats[] = { "food", "clothes", "books", "furniture", "blankets", "appliances" };
    const char* const kConds[] = { "new", "like_new", "good", "fair", "needs_repair" };
    const char* const kAvail[] = { "morning", "afternoon", "evening", "weekend", "anytime" };
    const int kNC = 6, kNCo = 5, kNA = 5;

    std::wstring W(const char* s) { return std::wstring(s, s + strlen(s)); }

    std::wstring NewGuidW() {
        GUID g{}; CoCreateGuid(&g);
        wchar_t b[64]{}; StringFromGUID2(g, b, 64);
        std::wstring s(b); s = s.substr(1, s.size() - 2);
        for (auto& c : s) c = (wchar_t)towlower(c);
        return s;
    }
    std::string DateJson(const SYSTEMTIME& t) {
        char b[24]; snprintf(b, sizeof b, "\"%04d-%02d-%02d\"", (int)t.wYear, (int)t.wMonth, (int)t.wDay);
        return b;
    }
    int Key(const SYSTEMTIME& s) { return (int)s.wYear * 10000 + (int)s.wMonth * 100 + (int)s.wDay; }
}

void AddDonationPage::SetMode(const std::wstring& arg) { editId_ = arg.rfind(L"edit:", 0) == 0 ? arg.substr(5) : L""; }

void AddDonationPage::OnCreate() {
    eName_ = AddEdit(0, 100); eDesc_ = AddEdit(EF_MULTILINE, 1000); eQty_ = AddEdit(EF_NUMBER, 4);
    eCity_ = AddEdit(0, 60); ePickup_ = AddEdit(0, 200);
    cCat_ = AddCombo(); cCond_ = AddCombo(); cGov_ = AddCombo(); cAvail_ = AddCombo();
    dExp_ = AddDate();
    SYSTEMTIME now{}; GetLocalTime(&now);
    SYSTEMTIME range[2] = { now, SYSTEMTIME{} };
    DateTime_SetRange(dExp_, GDTR_MIN, range);
}

void AddDonationPage::FillCombo(HWND c, const char* prefix, const char* const* codes, int n) {
    int sel = std::max(0, (int)SendMessageW(c, CB_GETCURSEL, 0, 0));
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)Tr("select_opt").c_str());
    for (int i = 0; i < n; ++i) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)Tr((std::string(prefix) + codes[i]).c_str()).c_str());
    SendMessageW(c, CB_SETCURSEL, sel, 0);
}

void AddDonationPage::OnLang() {
    FillCombo(cCat_, "cat_", kCats, kNC);
    FillCombo(cCond_, "cond_", kConds, kNCo);
    FillCombo(cAvail_, "avail_", kAvail, kNA);
    int gsel = std::max(0, (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0));
    SendMessageW(cGov_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)Tr("select_opt").c_str());
    for (const Gov& gv : Governorates()) SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)GovName(gv.key).c_str());
    SendMessageW(cGov_, CB_SETCURSEL, gsel, 0);
    ClearErrors();
}

void AddDonationPage::OnOpen() {
    ClearForm();
    if (!editId_.empty()) LoadForEdit();
}

void AddDonationPage::ClearErrors() { for (auto& e : errors_) e.clear(); }

void AddDonationPage::ClearForm() {
    for (HWND h : { eName_, eDesc_, eCity_, ePickup_ }) SetWindowTextW(h, L"");
    SetWindowTextW(eQty_, L"1");
    for (HWND h : { cCat_, cCond_, cGov_, cAvail_ }) SendMessageW(h, CB_SETCURSEL, 0, 0);
    SYSTEMTIME t{}; GetLocalTime(&t);
    FILETIME ft; SystemTimeToFileTime(&t, &ft);
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime; u.QuadPart += 7ULL * 864000000000ULL;
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart; FileTimeToSystemTime(&ft, &t);
    DateTime_SetSystemtime(dExp_, GDT_VALID, &t);
    imageBytes_.clear(); imageUrl_.clear(); preview_.reset();
    ClearErrors(); UpdateExpiryState(); Invalidate();
}

bool AddDonationPage::Dirty() const {
    return !Trim(GetText(eName_)).empty() || !Trim(GetText(eDesc_)).empty() || !Trim(GetText(eCity_)).empty() ||
        !Trim(GetText(ePickup_)).empty() || !imageBytes_.empty();
}

void AddDonationPage::UpdateExpiryState() {
    bool food = SendMessageW(cCat_, CB_GETCURSEL, 0, 0) == 1;          // index 1 = food
    EnableWindow(dExp_, food ? TRUE : FALSE);
}

void AddDonationPage::OnCombo(HWND c) {
    if (c == cCat_) { UpdateExpiryState(); errors_[F_EXPIRY].clear(); errors_[F_CAT].clear(); }
    else if (c == cCond_) errors_[F_COND].clear();
    else if (c == cGov_) errors_[F_GOV].clear();
    else if (c == cAvail_) errors_[F_AVAIL].clear();
}

void AddDonationPage::OnEdit(HWND c) {
    if (c == eName_) errors_[F_NAME].clear(); else if (c == eDesc_) errors_[F_DESC].clear();
    else if (c == eQty_) errors_[F_QTY].clear(); else if (c == eCity_) errors_[F_CITY].clear();
    else if (c == ePickup_) errors_[F_PICKUP].clear();
}

void AddDonationPage::ReadForm(Form& f) const {
    f.name = Trim(GetText(eName_)); f.desc = Trim(GetText(eDesc_)); f.city = Trim(GetText(eCity_)); f.pickup = Trim(GetText(ePickup_));
    f.cat = (int)SendMessageW(cCat_, CB_GETCURSEL, 0, 0); f.cond = (int)SendMessageW(cCond_, CB_GETCURSEL, 0, 0);
    f.gov = (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0); f.avail = (int)SendMessageW(cAvail_, CB_GETCURSEL, 0, 0);
    f.qty = _wtoi(GetText(eQty_).c_str());
    f.food = f.cat == 1;
    DateTime_GetSystemtime(dExp_, &f.expiry);
}

bool AddDonationPage::Validate(const Form& f) {
    ClearErrors();
    auto bad = [&](Fld k, const char* key) { errors_[k] = Tr(key); };
    if (f.name.empty()) bad(F_NAME, "err_required"); else if (f.name.size() < 3 || f.name.size() > 100) bad(F_NAME, "err_name_len");
    if (f.cat < 1) bad(F_CAT, "err_select");
    if (f.desc.empty()) bad(F_DESC, "err_required"); else if (f.desc.size() < 10 || f.desc.size() > 1000) bad(F_DESC, "err_desc_len");
    if (f.qty < 1 || f.qty > 9999) bad(F_QTY, "err_qty");
    if (f.cond < 1) bad(F_COND, "err_select");
    if (f.gov < 1) bad(F_GOV, "err_select");
    if (f.avail < 1) bad(F_AVAIL, "err_select");
    if (f.city.empty()) bad(F_CITY, "err_required"); else if (f.city.size() < 2 || f.city.size() > 60) bad(F_CITY, "err_city_len");
    if (f.pickup.empty()) bad(F_PICKUP, "err_required"); else if (f.pickup.size() < 5 || f.pickup.size() > 200) bad(F_PICKUP, "err_pickup_len");
    if (f.food) {
        SYSTEMTIME now{}; GetLocalTime(&now);
        if (Key(f.expiry) < Key(now)) bad(F_EXPIRY, "err_expiry_past");
    }
    for (auto& e : errors_) if (!e.empty()) return false;
    return true;
}

void AddDonationPage::ChooseImage() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = GetAncestor(hwnd_, GA_ROOT);
    ofn.lpstrFilter = L"Images (*.png;*.jpg;*.jpeg)\0*.png;*.jpg;*.jpeg\0";
    ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) { Toast(Tr("img_bad"), true); return; }
    std::streamoff sz = f.tellg();
    if (sz <= 0 || sz > 5 * 1024 * 1024) { Toast(Tr("img_bad"), true); return; }
    std::string data((size_t)sz, '\0'); f.seekg(0); f.read(&data[0], sz);
    bool png = data.size() > 8 && (unsigned char)data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G';
    bool jpg = data.size() > 3 && (unsigned char)data[0] == 0xFF && (unsigned char)data[1] == 0xD8 && (unsigned char)data[2] == 0xFF;
    if (!png && !jpg) { Toast(Tr("img_bad"), true); return; }
    std::vector<char> bytes(data.begin(), data.end());
    auto bmp = BitmapFromBytes(bytes);
    if (!bmp) { Toast(Tr("img_bad"), true); return; }
    imageBytes_ = std::move(bytes); preview_ = std::move(bmp);
    imageExt_ = png ? L".png" : L".jpg"; imageMime_ = png ? L"image/png" : L"image/jpeg";
    Invalidate();
}

void AddDonationPage::RemoveImage() { imageBytes_.clear(); imageUrl_.clear(); preview_.reset(); Invalidate(); }

void AddDonationPage::LoadForEdit() {
    Session s = Session::Get();
    if (!s.IsLoggedIn() || !IsUuidStr(editId_)) return;
    std::wstring id = editId_;
    Async([this, s, id]() -> std::function<void()> {
        ApiResult r = RestGet(s, L"v_donation_details?select=title,description,category,quantity,item_condition,governorate,area,city,"
            L"pickup_location,pickup_availability,expiry_date,image_url&id=eq." + id, 1);
        std::vector<char> img; JsonRow x;
        if (r.ok && !r.rows.empty()) {
            x = r.rows[0];
            if (x[L"image_url"].rfind(L"https://", 0) == 0) {
                HttpResponse h = HttpRequest(L"GET", x[L"image_url"], L"Accept: image/*\r\n", "", 8000);
                if (h.Ok()) img = std::move(h.body);
            }
        }
        bool ok = r.ok && !r.rows.empty();
        return [this, ok, x, img]() mutable {
            if (!ok) { Toast(Tr("not_found"), true); return; }
            SetWindowTextW(eName_, x[L"title"].c_str()); SetWindowTextW(eDesc_, x[L"description"].c_str());
            SetWindowTextW(eQty_, x[L"quantity"].c_str());
            SetWindowTextW(eCity_, (x[L"area"].empty() ? x[L"city"] : x[L"area"]).c_str()); SetWindowTextW(ePickup_, x[L"pickup_location"].c_str());
            auto idx = [](const char* const* a, int n, const std::wstring& v) { for (int i = 0; i < n; ++i) if (v == W(a[i])) return i + 1; return 0; };
            SendMessageW(cCat_, CB_SETCURSEL, idx(kCats, kNC, x[L"category"]), 0);
            SendMessageW(cCond_, CB_SETCURSEL, idx(kConds, kNCo, x[L"item_condition"]), 0);
            SendMessageW(cAvail_, CB_SETCURSEL, idx(kAvail, kNA, x[L"pickup_availability"]), 0);
            int gi = 0, i = 1; for (const Gov& gv : Governorates()) { if (x[L"governorate"] == gv.key) gi = i; ++i; }
            SendMessageW(cGov_, CB_SETCURSEL, gi, 0);
            const std::wstring& e = x[L"expiry_date"];
            if (e.size() >= 10) { SYSTEMTIME t{}; t.wYear = (WORD)_wtoi(e.substr(0, 4).c_str()); t.wMonth = (WORD)_wtoi(e.substr(5, 2).c_str()); t.wDay = (WORD)_wtoi(e.substr(8, 2).c_str()); DateTime_SetSystemtime(dExp_, GDT_VALID, &t); }
            imageUrl_ = x[L"image_url"]; preview_ = BitmapFromBytes(img);
            UpdateExpiryState(); Invalidate();
        };
    }, true);
}

void AddDonationPage::Submit() {
    if (busy_) return;
    Form f; ReadForm(f);
    if (!Validate(f)) { Toast(Tr("fix_fields"), true); Invalidate(); return; }
    Session s = Session::Get();
    if (!s.IsLoggedIn() || !IsUuidStr(s.userId)) { Toast(Tr("demo_mode"), true); return; }

    std::string json = "{";
    if (editId_.empty()) json += "\"donor_id\":" + JStr(s.userId) + ",\"status\":\"pending\",";
    json += "\"title\":" + JStr(f.name) + ",\"category\":" + JStr(W(kCats[f.cat - 1])) + ",\"description\":" + JStr(f.desc) +
        ",\"quantity\":" + std::to_string(f.qty) + ",\"item_condition\":" + JStr(W(kConds[f.cond - 1])) +
        ",\"expiry_date\":" + (f.food ? DateJson(f.expiry) : std::string("null")) +
        ",\"governorate\":" + JStr(Governorates()[f.gov - 1].key) + ",\"area\":" + JStr(f.city) + ",\"city\":" + JStr(f.city) +
        ",\"pickup_location\":" + JStr(f.pickup) + ",\"pickup_availability\":" + JStr(W(kAvail[f.avail - 1]));
    std::vector<char> bytes = imageBytes_;
    std::wstring ext = imageExt_, mime = imageMime_, keepUrl = imageUrl_, editId = editId_;
    busy_ = true; Invalidate();
    Async([this, s, json, bytes, ext, mime, keepUrl, editId]() mutable -> std::function<void()> {
        std::wstring url = keepUrl;
        if (!bytes.empty()) {                                      // 1) image -> Storage, inside <user id>/ (enforced by a storage policy)
            std::wstring obj = L"donations/" + s.userId + L"/" + NewGuidW() + ext;
            ApiResult u = StorageUpload(s, obj, std::string(bytes.begin(), bytes.end()), mime);
            if (!u.ok) return [this, u] { busy_ = false; Toast(u.error, true); Invalidate(); };
            url = std::wstring(Config::SupabaseUrl) + L"/storage/v1/object/public/" + obj;
        }
        json += ",\"image_url\":" + (url.empty() ? std::string("null") : JStr(url)) + "}";       // 2) the donation row (status = pending)
        ApiResult r = editId.empty() ? RestSend(s, L"POST", L"donations", json)
                                     : RestSend(s, L"PATCH", L"donations?id=eq." + UrlEnc(editId), json);
        bool edit = !editId.empty();
        return [this, r, edit] {
            busy_ = false;
            if (!r.ok) { Toast(r.error, true); Invalidate(); return; }
            Toast(Tr(edit ? "don_updated" : "don_submitted"));
            ClearForm();
            if (onNavigate) onNavigate(PageId::MyActivity, L"donations");
        };
    }, false);
}

void AddDonationPage::OnHit(int id) {
    switch (id) {
    case kUpload: ChooseImage(); break;
    case kRemove: RemoveImage(); break;
    case kSubmit: Submit(); break;
    case kClear: if (!Dirty() || Confirm(Tr("leave_confirm"))) { ClearForm(); Toast(Tr("form_cleared")); } break;
    case kCancel: if (!Dirty() || Confirm(Tr("leave_confirm"))) { ClearForm(); if (onBack) onBack(); } break;
    case kQtyDec: { int q = std::max(1, _wtoi(GetText(eQty_).c_str()) - 1); SetWindowTextW(eQty_, std::to_wstring(q).c_str()); break; }
    case kQtyInc: { int q = std::min(9999, _wtoi(GetText(eQty_).c_str()) + 1); SetWindowTextW(eQty_, std::to_wstring(q).c_str()); break; }
    }
}

void AddDonationPage::Err(Graphics& g, Fld f, RectF below) {
    if (!errors_[f].empty()) P_.Txt(g, errors_[f], *fSmall_, Theme::Danger, below, 0);
}

float AddDonationPage::DrawBody(Graphics& g, float y) {
    float cw = std::min(W_ - S(64), S(1000)), x = (W_ - cw) / 2, pad = S(28);
    float ix = x + pad, iw = cw - 2 * pad, colW = (iw - S(24)) / 2, c2 = ix + colW + S(24);
    P_.Txt(g, Tr("add_sub"), *fBody_, Theme::Muted, RectF(x, y, cw, S(28)), 0);
    y += S(40);
    Card(g, RectF(x, y, cw, S(990)));
    float cy = y + S(24);
    auto lbl = [&](const char* k, float lx, float w, bool star = true) { P_.Txt(g, Tr(k), *fSmallB_, Theme::Muted, RectF(lx, cy, w, S(20)), 0); };

    // name | category
    lbl("don_name", ix, colW);  Field(g, eName_, RectF(ix, cy + S(22), colW, S(46)));  Err(g, F_NAME, RectF(ix, cy + S(70), colW, S(20)));
    lbl("lbl_category", c2, colW); Place(cCat_, RectF(c2, cy + S(24), colW, S(42)));    Err(g, F_CAT, RectF(c2, cy + S(70), colW, S(20)));
    cy += S(98);
    // description
    lbl("lbl_desc", ix, iw);
    Field(g, eDesc_, RectF(ix, cy + S(22), iw, S(112)), 0, true);   Err(g, F_DESC, RectF(ix, cy + S(136), iw, S(20)));
    cy += S(166);
    // quantity | condition
    lbl("don_qty", ix, colW);
    RectF qb(ix, cy + S(22), colW, S(46));
    Field(g, eQty_, qb, S(84));
    {
        RectF dec(qb.GetRight() - S(80), qb.Y + S(6), S(34), S(34)), inc(qb.GetRight() - S(40), qb.Y + S(6), S(34), S(34));
        Btn(g, kQtyDec, dec, nullptr, L"-", 1); Btn(g, kQtyInc, inc, nullptr, L"+", 1);
    }
    Err(g, F_QTY, RectF(ix, cy + S(70), colW, S(20)));
    lbl("lbl_condition", c2, colW); Place(cCond_, RectF(c2, cy + S(24), colW, S(42)));  Err(g, F_COND, RectF(c2, cy + S(70), colW, S(20)));
    cy += S(98);
    // expiry | governorate
    P_.Txt(g, Tr("lbl_expiry") + L" " + Tr("don_exp_note"), *fSmallB_, Theme::Muted, RectF(ix, cy, colW, S(20)), 0);
    Place(dExp_, RectF(ix, cy + S(24), colW, S(42)));                                  Err(g, F_EXPIRY, RectF(ix, cy + S(70), colW, S(20)));
    lbl("lbl_gov", c2, colW);   Place(cGov_, RectF(c2, cy + S(24), colW, S(42)));       Err(g, F_GOV, RectF(c2, cy + S(70), colW, S(20)));
    cy += S(98);
    // city | availability
    lbl("area_city", ix, colW); Field(g, eCity_, RectF(ix, cy + S(22), colW, S(46)));   Err(g, F_CITY, RectF(ix, cy + S(70), colW, S(20)));
    lbl("lbl_availability", c2, colW); Place(cAvail_, RectF(c2, cy + S(24), colW, S(42))); Err(g, F_AVAIL, RectF(c2, cy + S(70), colW, S(20)));
    cy += S(98);
    // pickup location
    lbl("pickup_loc", ix, iw);  Field(g, ePickup_, RectF(ix, cy + S(22), iw, S(46)));   Err(g, F_PICKUP, RectF(ix, cy + S(70), iw, S(20)));
    cy += S(98);

    // image upload + preview
    P_.Txt(g, Tr("upload_img"), *fSmallB_, Theme::Muted, RectF(ix, cy, colW, S(20)), 0);
    Btn(g, kUpload, RectF(ix, cy + S(26), std::min(colW, S(260)), S(46)), L"\xE898", Tr("upload_img"), 1);
    Btn(g, kRemove, RectF(ix, cy + S(80), std::min(colW, S(260)), S(40)), L"\xE74D", Tr("remove_img"), 2, preview_ != nullptr);
    P_.Txt(g, Tr("img_hint"), *fSmall_, Theme::Muted, RectF(ix, cy + S(126), colW, S(22)), 0);
    P_.Txt(g, Tr("img_preview"), *fSmallB_, Theme::Muted, RectF(c2, cy, colW, S(20)), 0);
    RectF pr(c2, cy + S(24), std::min(colW, S(300)), S(130));
    P_.FillRR(g, pr, S(12), Theme::Bg); P_.StrokeRR(g, pr, S(12), Theme::Border);
    if (preview_) {
        GraphicsState st = g.Save();
        GraphicsPath gp; RectF m = P_.M(pr); float d = S(24);
        gp.AddArc(m.X, m.Y, d, d, 180, 90); gp.AddArc(m.GetRight() - d, m.Y, d, d, 270, 90);
        gp.AddArc(m.GetRight() - d, m.GetBottom() - d, d, d, 0, 90); gp.AddArc(m.X, m.GetBottom() - d, d, d, 90, 90); gp.CloseFigure();
        g.SetClip(&gp, CombineModeIntersect);
        Painter::DrawCover(g, preview_.get(), m);
        g.Restore(st);
    }
    else P_.Txt(g, Tr("no_image"), *fBody_, Theme::Muted, pr, 1);
    cy += S(176);

    // actions
    float bw = (iw - 2 * S(14)) / 3;
    Btn(g, kSubmit, RectF(ix, cy, bw * 1.3f, S(52)), L"\xE74E", busy_ ? Tr("loading") : Tr("submit_don"), 0, !busy_);
    Btn(g, kClear, RectF(ix + bw * 1.3f + S(14), cy, bw * 0.85f, S(52)), L"\xE894", Tr("clear_form"), 1, !busy_);
    Btn(g, kCancel, RectF(ix + bw * 2.15f + S(28), cy, bw * 0.85f - S(0), S(52)), L"\xE711", Tr("cancel"), 2, !busy_);
    return y + S(990);
}
