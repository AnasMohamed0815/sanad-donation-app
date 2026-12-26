#include "ProfilePage.h"
#include "Governorates.h"
#include <commdlg.h>
#include <fstream>

#pragma comment(lib, "comdlg32.lib")

using namespace Gdiplus;

namespace {
    enum { kEdit = 10, kSave, kUpload, kUpdPw, kLogout, kAdmin, kSettings };

    bool ValidEmail(const std::wstring& e) {
        if (e.empty() || e.size() > 120) return false;
        size_t at = e.find(L'@');
        if (at == std::wstring::npos || at == 0 || e.find(L'@', at + 1) != std::wstring::npos) return false;
        size_t dot = e.find(L'.', at);
        if (dot == std::wstring::npos || dot == at + 1 || dot + 1 >= e.size()) return false;
        for (wchar_t c : e) if (iswspace(c)) return false;
        return true;
    }
    bool ValidPhone(const std::wstring& p) {
        if (p.size() < 7 || p.size() > 20) return false;
        for (wchar_t c : p) if (!(iswdigit(c) || c == L'+' || c == L'-' || c == L' ' || c == L'(' || c == L')')) return false;
        return true;
    }
    bool StrongPw(const std::wstring& p) {
        bool l = false, d = false;
        for (wchar_t c : p) { if (iswalpha(c)) l = true; if (iswdigit(c)) d = true; }
        return p.size() >= 8 && l && d;
    }
}

void ProfilePage::OnCreate() {
    eName_ = AddEdit(); eEmail_ = AddEdit(); ePhone_ = AddEdit(); eArea_ = AddEdit();
    eCur_ = AddEdit(true); eNew_ = AddEdit(true); eConf_ = AddEdit(true);
    cGov_ = AddCombo();
    SetEditing(false);
}

void ProfilePage::OnLang() {
    int gsel = std::max(0, (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0));
    SendMessageW(cGov_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)Tr("select_gov").c_str());
    for (const Gov& gv : Governorates()) SendMessageW(cGov_, CB_ADDSTRING, 0, (LPARAM)GovName(gv.key).c_str());
    SendMessageW(cGov_, CB_SETCURSEL, gsel, 0);

}

void ProfilePage::OnOpen() {
    SetEditing(false);
    for (HWND h : { eCur_, eNew_, eConf_ }) SetWindowTextW(h, L"");
    Load();
}

void ProfilePage::SetEditing(bool on) {
    editing_ = on;
    for (HWND h : { eName_, eEmail_, ePhone_, eArea_ }) SendMessageW(h, EM_SETREADONLY, on ? FALSE : TRUE, 0);
    EnableWindow(cGov_, on ? TRUE : FALSE);
    Invalidate();
}

void ProfilePage::Load() {
    loading_ = true; Invalidate();
    Session s = Session::Get();
    Async([this, s]() -> std::function<void()> {
        Prof p;
        p.name = s.fullName; p.email = s.email;
        if (!s.IsLoggedIn()) {
            p.name = L"Nora"; p.email = L"nora@example.com"; p.phone = L"+20 100 000 0000"; p.gov = L"Alexandria"; p.area = L"Smouha";
        }
        else if (IsUuidStr(s.userId)) {
            ApiResult r = RestGet(s, L"profiles?select=full_name,email,phone,governorate,area,avatar_url,role&id=eq." + s.userId, 1);
            if (r.ok && !r.rows.empty()) {
                JsonRow& x = r.rows[0];
                if (!x[L"full_name"].empty()) p.name = x[L"full_name"];
                if (!x[L"email"].empty()) p.email = x[L"email"];
                p.phone = x[L"phone"]; p.gov = x[L"governorate"]; p.area = x[L"area"];
                p.avatarUrl = x[L"avatar_url"]; p.role = x[L"role"];
            }
            if (p.avatarUrl.rfind(L"https://", 0) == 0) {
                HttpResponse h = HttpRequest(L"GET", p.avatarUrl, L"Accept: image/*\r\n", "", 8000);   // no credentials sent
                if (h.Ok()) p.bytes = std::move(h.body);
            }
        }
        return [this, p] {
            loading_ = false;
            SetWindowTextW(eName_, p.name.c_str()); SetWindowTextW(eEmail_, p.email.c_str());
            SetWindowTextW(ePhone_, p.phone.c_str()); SetWindowTextW(eArea_, p.area.c_str());
            int gi = 0, i = 1;
            for (const Gov& gv : Governorates()) { if (p.gov == gv.key) gi = i; ++i; }
            SendMessageW(cGov_, CB_SETCURSEL, gi, 0);
            role_ = p.role;
            if (Session::Get().IsLoggedIn()) Session::Get().isAdmin = (p.role == L"admin");
            avatar_ = BitmapFromBytes(p.bytes);
            Invalidate();
        };
    }, true);
}

void ProfilePage::SaveProfile() {
    std::wstring name = Trim(GetText(eName_)), email = Trim(GetText(eEmail_)), phone = Trim(GetText(ePhone_)), area = Trim(GetText(eArea_));
    if (name.empty() || name.size() > 80) { Toast(Tr("name_required"), true); return; }
    if (!ValidEmail(email)) { Toast(Tr("bad_email"), true); return; }
    if (!phone.empty() && !ValidPhone(phone)) { Toast(Tr("bad_phone"), true); return; }
    if (area.size() > 60) area.resize(60);
    int gi = (int)SendMessageW(cGov_, CB_GETCURSEL, 0, 0);
    std::wstring gov = (gi > 0 && gi <= (int)Governorates().size()) ? std::wstring(Governorates()[gi - 1].key) : std::wstring();

    Session s = Session::Get();
    if (!s.IsLoggedIn() || !IsUuidStr(s.userId)) { Toast(Tr("demo_mode"), true); return; }
    bool emailChanged = email != s.email;
    std::string body = "{\"full_name\":" + JStr(name) + ",\"phone\":" + JStr(phone) + ",\"governorate\":" + JStr(gov) +
        ",\"area\":" + JStr(area) + "}";
    Async([this, s, body, email, emailChanged, name]() -> std::function<void()> {
        ApiResult r = RestSend(s, L"PATCH", L"profiles?id=eq." + s.userId, body);
        ApiResult a; a.ok = true;
        if (r.ok && emailChanged) a = AuthCall(L"PUT", L"user", "{\"email\":" + JStr(email) + "}", s.accessToken);
        return [this, r, a, emailChanged, name] {
            if (!r.ok) { Toast(r.error, true); return; }
            Session::Get().fullName = name;
            if (!a.ok) { Toast(a.error, true); return; }
            SetEditing(false);
            Toast(Tr(emailChanged ? "email_confirm_sent" : "profile_saved"));
        };
    }, false);
}

void ProfilePage::UpdatePassword() {
    std::wstring cur = GetText(eCur_), nw = GetText(eNew_), cf = GetText(eConf_);
    if (cur.empty() || !StrongPw(nw)) { Toast(Tr("pw_rules"), true); return; }
    if (nw != cf) { Toast(Tr("pw_mismatch"), true); return; }
    Session s = Session::Get();
    if (!s.IsLoggedIn() || s.email.empty()) { Toast(Tr("demo_mode"), true); return; }
    std::string verify = "{\"email\":" + JStr(s.email) + ",\"password\":" + JStr(cur) + "}";
    std::string change = "{\"password\":" + JStr(nw) + "}";
    SecureZeroMemory(&cur[0], cur.size() * sizeof(wchar_t));
    SecureZeroMemory(&nw[0], nw.size() * sizeof(wchar_t));
    SecureZeroMemory(&cf[0], cf.size() * sizeof(wchar_t));
    Async([this, s, verify, change]() mutable -> std::function<void()> {
        ApiResult v = AuthCall(L"POST", L"token?grant_type=password", verify);          // proves the person knows the current password
        ApiResult u; u.ok = false;
        if (v.ok) u = AuthCall(L"PUT", L"user", change, s.accessToken);
        if (!verify.empty()) SecureZeroMemory(&verify[0], verify.size());
        if (!change.empty()) SecureZeroMemory(&change[0], change.size());
        bool wrong = !v.ok;
        return [this, u, wrong] {
            if (u.ok) { for (HWND h : { eCur_, eNew_, eConf_ }) SetWindowTextW(h, L""); Toast(Tr("pw_updated")); }
            else Toast(wrong ? Tr("pw_wrong") : u.error, true);
        };
    }, false);
}

void ProfilePage::UploadAvatar() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = GetAncestor(hwnd_, GA_ROOT);
    ofn.lpstrFilter = L"Images (*.png;*.jpg;*.jpeg)\0*.png;*.jpg;*.jpeg\0";
    ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;

    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) { Toast(Tr("avatar_bad"), true); return; }
    std::streamoff sz = f.tellg();
    if (sz <= 0 || sz > 2 * 1024 * 1024) { Toast(Tr("avatar_big"), true); return; }
    std::string data((size_t)sz, '\0');
    f.seekg(0); f.read(&data[0], sz);
    bool png = data.size() > 8 && (unsigned char)data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G';
    bool jpg = data.size() > 3 && (unsigned char)data[0] == 0xFF && (unsigned char)data[1] == 0xD8 && (unsigned char)data[2] == 0xFF;
    if (!png && !jpg) { Toast(Tr("avatar_bad"), true); return; }
    std::vector<char> bytes(data.begin(), data.end());
    auto bmp = BitmapFromBytes(bytes);
    if (!bmp) { Toast(Tr("avatar_bad"), true); return; }

    Session s = Session::Get();
    if (!s.IsLoggedIn() || !IsUuidStr(s.userId)) { avatar_ = std::move(bmp); Invalidate(); Toast(Tr("demo_mode"), true); return; }
    std::wstring obj = L"avatars/" + s.userId + (png ? L"/avatar.png" : L"/avatar.jpg"), mime = png ? L"image/png" : L"image/jpeg";
    Async([this, s, data, obj, mime, bytes]() -> std::function<void()> {
        ApiResult u = StorageUpload(s, obj, data, mime);
        if (!u.ok) return [this, u] { Toast(u.error, true); };
        std::wstring url = std::wstring(Config::SupabaseUrl) + L"/storage/v1/object/public/" + obj + L"?v=" + std::to_wstring(GetTickCount());
        ApiResult p = RestSend(s, L"PATCH", L"profiles?id=eq." + s.userId, "{\"avatar_url\":" + JStr(url) + "}");
        return [this, p, bytes] {
            if (p.ok) { avatar_ = BitmapFromBytes(bytes); Toast(Tr("avatar_done")); Invalidate(); }
            else Toast(p.error, true);
        };
    }, false);
}

void ProfilePage::OnHit(int id) {
    switch (id) {
    case kEdit: SetEditing(true); break;
    case kSave: SaveProfile(); break;
    case kUpload: UploadAvatar(); break;
    case kUpdPw: UpdatePassword(); break;
    case kLogout: if (onNavigate) onNavigate(PageId::Logout, L""); break;
    case kAdmin: if (onNavigate) onNavigate(PageId::Admin, L""); break;
    case kSettings: if (onNavigate) onNavigate(PageId::Settings, L""); break;
    }
}

float ProfilePage::DrawBody(Graphics& g, float y) {
    float x = S(32), w = W_ - S(64), gap = S(24), lw = S(300), rx = x + lw + gap, rw = w - lw - gap;
    bool admin = Session::Get().isAdmin || !Session::Get().IsLoggedIn();
    std::wstring name = Trim(GetText(eName_)), email = GetText(eEmail_);

    // ---------------- left: picture card
    Card(g, RectF(x, y, lw, S(500)));
    RectF av(x + (lw - S(128)) / 2, y + S(28), S(128), S(128));
    if (avatar_) {
        GraphicsState st = g.Save();
        GraphicsPath gp; gp.AddEllipse(P_.M(av));
        g.SetClip(&gp, CombineModeIntersect);
        Painter::DrawCover(g, avatar_.get(), P_.M(av));
        g.Restore(st);
    }
    else {
        P_.Circle(g, av, Theme::Deep);
        std::wstring ini = name.empty() ? Tr("guest").substr(0, 1) : name.substr(0, 1);
        P_.Txt(g, ini, *fTitle_, Theme::White, av, 1);
    }
    { Pen ring(Theme::Gold, S(3)); g.DrawEllipse(&ring, P_.M(av)); }
    P_.Txt(g, name.empty() ? Tr("guest") : name, *fH2_, Theme::Text, RectF(x + S(16), y + S(168), lw - S(32), S(30)), 1);
    P_.Txt(g, email, *fSmall_, Theme::Muted, RectF(x + S(16), y + S(198), lw - S(32), S(22)), 1);
    Btn(g, kUpload, RectF(x + S(24), y + S(246), lw - S(48), S(44)), L"\xE898", Tr("upload_pic"), 1);
    float by = y + S(300);
    Btn(g, kSettings, RectF(x + S(24), by, lw - S(48), S(44)), L"\xE713", Tr("title_settings"), 1); by += S(54);
    if (admin) { Btn(g, kAdmin, RectF(x + S(24), by, lw - S(48), S(44)), L"\xE7EF", Tr("admin_btn"), 0); by += S(54); }
    Btn(g, kLogout, RectF(x + S(24), by, lw - S(48), S(44)), L"\xE7E8", Tr("nav_logout"), 2);

    // ---------------- right: personal information
    float c1x = rx + S(24), cw2 = (rw - S(48) - S(20)) / 2, c2x = c1x + cw2 + S(20);
    auto lbl = [&](const std::wstring& t, float cx, float cy, float cw) { P_.Txt(g, t, *fSmallB_, Theme::Muted, RectF(cx, cy, cw, S(20)), 0); };
    float y1 = y, h1 = S(330);
    Card(g, RectF(rx, y1, rw, h1));
    P_.Txt(g, Tr("personal_info"), *fH2_, Theme::Text, RectF(c1x, y1 + S(10), rw - S(420), S(50)), 0);
    Btn(g, kSave, RectF(rx + rw - S(16) - S(170), y1 + S(12), S(170), S(42)), L"\xE74E", Tr("save_changes"), 0, editing_);
    Btn(g, kEdit, RectF(rx + rw - S(16) - S(170) - S(10) - S(170), y1 + S(12), S(170), S(42)), L"\xE70F", Tr("edit_profile"), 1, !editing_);
    float ry = y1 + S(76);
    lbl(Tr("full_name"), c1x, ry, cw2); Field(g, eName_, RectF(c1x, ry + S(22), cw2, S(44)));
    lbl(Tr("email"), c2x, ry, cw2);     Field(g, eEmail_, RectF(c2x, ry + S(22), cw2, S(44)));
    ry += S(84);
    lbl(Tr("phone"), c1x, ry, cw2);     Field(g, ePhone_, RectF(c1x, ry + S(22), cw2, S(44)));
    lbl(Tr("lbl_gov"), c2x, ry, cw2);   Place(cGov_, RectF(c2x, ry + S(24), cw2, S(40)));
    ry += S(84);
    lbl(Tr("area_city"), c1x, ry, cw2); Field(g, eArea_, RectF(c1x, ry + S(22), cw2, S(44)));

    // ---------------- change password
    float y2 = y1 + h1 + gap, h2 = S(218), cw3 = (rw - S(48) - 2 * S(16)) / 3;
    Card(g, RectF(rx, y2, rw, h2));
    P_.Txt(g, Tr("change_pw"), *fH2_, Theme::Text, RectF(c1x, y2 + S(10), rw - S(48), S(44)), 0);
    float py = y2 + S(62);
    lbl(Tr("cur_pw"), c1x, py, cw3);                       Field(g, eCur_, RectF(c1x, py + S(22), cw3, S(44)));
    lbl(Tr("new_pw"), c1x + cw3 + S(16), py, cw3);         Field(g, eNew_, RectF(c1x + cw3 + S(16), py + S(22), cw3, S(44)));
    lbl(Tr("conf_pw"), c1x + 2 * (cw3 + S(16)), py, cw3);  Field(g, eConf_, RectF(c1x + 2 * (cw3 + S(16)), py + S(22), cw3, S(44)));
    Btn(g, kUpdPw, RectF(c1x, py + S(86), S(210), S(44)), L"\xE72E", Tr("update_pw"), 0);
    P_.Txt(g, Tr("pw_rules"), *fSmall_, Theme::Muted, RectF(c1x + S(224), py + S(86), rw - S(48) - S(224), S(44)), 0);

    return std::max(y2 + h2, y + S(500));
}
