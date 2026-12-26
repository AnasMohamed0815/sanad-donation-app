#include "AdminPage.h"
#include "Governorates.h"
#include <commdlg.h>
#include <cwchar>
#include <fstream>

#pragma comment(lib, "comdlg32.lib")

using namespace Gdiplus;

namespace {
    enum {
        kExport = 10, kLogout = 11,
        kDonView = 20, kDonApprove, kDonReject, kDonDelete,
        kReqView = 30, kReqAccept, kReqReject, kReqDone,
        kUsrView = 40, kUsrBlock, kUsrUnblock,
        kMore = 50, kDonRow = 1000, kReqRow = 2000, kUsrRow = 3000
    };
    std::wstring Lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
    std::string IdStatus(const std::wstring& id, const char* st) {
        return "{\"p_id\":" + JStr(id) + ",\"p_status\":\"" + st + "\"}";
    }
    const wchar_t* const kFilterKeys[] = { L"", L"available", L"pending", L"reserved", L"completed", L"rejected" };
}

void AdminPage::OnCreate() {
    eDon_ = AddEdit(); eUsr_ = AddEdit(); cFilter_ = AddCombo();
}

void AdminPage::OnLang() {
    int sel = std::max(0, (int)SendMessageW(cFilter_, CB_GETCURSEL, 0, 0));
    SendMessageW(cFilter_, CB_RESETCONTENT, 0, 0);
    SendMessageW(cFilter_, CB_ADDSTRING, 0, (LPARAM)Tr("all_status").c_str());
    for (int i = 1; i < 6; ++i) SendMessageW(cFilter_, CB_ADDSTRING, 0, (LPARAM)StatusText(kFilterKeys[i]).c_str());
    SendMessageW(cFilter_, CB_SETCURSEL, sel, 0);
    SendMessageW(eDon_, EM_SETCUEBANNER, TRUE, (LPARAM)Tr("search_don").c_str());
    SendMessageW(eUsr_, EM_SETCUEBANNER, TRUE, (LPARAM)Tr("search_users").c_str());
}

// ===================================================================== data
void AdminPage::Demo(Snap& n) {
    const int st[7] = { 128, 342, 187, 24, 96, 17, 63 };
    for (int i = 0; i < 7; ++i) n.st[i] = st[i];
    const wchar_t* t[] = { L"Warm winter blankets", L"Rice & pasta pack", L"Kids winter jackets", L"Children's story books", L"Wooden dining table",
        L"Washing machine", L"Fresh bread box", L"School uniform set", L"Electric heater" };
    const wchar_t* c[] = { L"blankets", L"food", L"clothes", L"books", L"furniture", L"appliances", L"food", L"clothes", L"appliances" };
    const wchar_t* s[] = { L"available", L"pending", L"available", L"reserved", L"completed", L"pending", L"available", L"rejected", L"available" };
    const wchar_t* who[] = { L"Nora Hassan", L"Ahmed Samir", L"Mona Adel", L"Youssef Hany", L"Sara Ali", L"Omar Khaled", L"Laila Mostafa" };
    for (int i = 0; i < 9; ++i) {
        Don d; d.id = L"d-" + std::to_wstring(1001 + i); d.title = t[i]; d.donor = who[i % 7]; d.cat = c[i];
        d.qty = std::to_wstring(i % 5 + 1); d.date = L"2026-11-0" + std::to_wstring(i % 9 + 1) + L"T09:00:00"; d.status = s[i];
        n.don.push_back(d);
    }
    const wchar_t* rs[] = { L"pending", L"accepted", L"completed", L"rejected", L"pending", L"accepted", L"pending" };
    for (int i = 0; i < 7; ++i) {
        Req r; r.id = L"r-" + std::to_wstring(2001 + i); r.donationId = L"d-" + std::to_wstring(1001 + i); r.title = t[i];
        r.who = who[(i + 3) % 7]; r.qty = std::to_wstring(i % 3 + 1); r.date = L"2026-11-1" + std::to_wstring(i % 5) + L"T12:00:00"; r.status = rs[i];
        n.req.push_back(r);
    }
    for (int i = 0; i < 7; ++i) {
        Usr u; u.id = L"u-" + std::to_wstring(3001 + i); u.name = who[i]; u.email = L"user" + std::to_wstring(i + 1) + L"@example.com";
        u.phone = L"+20 100 000 00" + std::to_wstring(10 + i); u.date = L"2026-0" + std::to_wstring(i + 1) + L"-15T08:00:00"; u.blocked = (i == 5);
        n.usr.push_back(u);
    }
    n.cat = { { L"food", 80 }, { L"clothes", 62 }, { L"books", 41 }, { L"furniture", 33 }, { L"blankets", 52 }, { L"appliances", 24 } };
    n.gov = { { L"Cairo", 90 }, { L"Giza", 60 }, { L"Alexandria", 55 }, { L"Qalyubia", 28 }, { L"Dakahlia", 22 }, { L"Sharqia", 15 } };
    const int m[] = { 12, 18, 25, 22, 30, 28, 35, 41, 38, 44, 52 };
    for (int i = 0; i < 11; ++i) n.mon.push_back({ L"2026-" + std::wstring(i < 9 ? L"0" : L"") + std::to_wstring(i + 1), m[i] });
}

void AdminPage::Load() {
    loading_ = true; err_.clear(); Invalidate();
    Session s = Session::Get();
    Async([this, s]() -> std::function<void()> {
        Snap n; std::wstring err;
        if (!s.IsLoggedIn()) Demo(n);
        else {
            ApiResult st = RpcCall(s, L"admin_stats");            // the server refuses non-admins here
            if (!st.ok || st.rows.empty()) err = st.ok ? Tr("no_data") : Tr("access_denied") + L" (" + st.error + L")";
            else {
                const wchar_t* k[7] = { L"total_users", L"total_donations", L"available", L"pending_donations", L"total_requests", L"pending_requests", L"completed" };
                for (int i = 0; i < 7; ++i) n.st[i] = _wtoi(st.rows[0][k[i]].c_str());
                ApiResult d = RestGet(s, L"v_admin_donations?select=id,title,donor_name,category,quantity,status,created_at&order=created_at.desc", 200);
                for (auto& x : d.rows) {
                    Don v; v.id = x[L"id"]; v.title = x[L"title"]; v.donor = x[L"donor_name"]; v.cat = x[L"category"];
                    v.qty = x[L"quantity"]; v.date = x[L"created_at"]; v.status = x[L"status"]; n.don.push_back(v);
                }
                ApiResult q = RestGet(s, L"v_requests?select=id,donation_id,donation_title,requester_name,quantity,status,created_at&order=created_at.desc", 200);
                for (auto& x : q.rows) {
                    Req v; v.id = x[L"id"]; v.donationId = x[L"donation_id"]; v.title = x[L"donation_title"]; v.who = x[L"requester_name"];
                    v.qty = x[L"quantity"]; v.date = x[L"created_at"]; v.status = x[L"status"]; n.req.push_back(v);
                }
                ApiResult u = RestGet(s, L"v_admin_users?select=id,full_name,email,phone,created_at,is_blocked&order=created_at.desc", 200);
                for (auto& x : u.rows) {
                    Usr v; v.id = x[L"id"]; v.name = x[L"full_name"]; v.email = x[L"email"]; v.phone = x[L"phone"];
                    v.date = x[L"created_at"]; v.blocked = x[L"is_blocked"] == L"true"; n.usr.push_back(v);
                }
                auto ch = [&](const wchar_t* view, Chart& out, const wchar_t* order) {
                    ApiResult r = RestGet(s, std::wstring(view) + L"?select=label,cnt&order=" + order, 60);
                    for (auto& x : r.rows) out.push_back({ x[L"label"], _wtoi(x[L"cnt"].c_str()) });
                };
                ch(L"v_admin_by_category", n.cat, L"cnt.desc");
                ch(L"v_admin_by_governorate", n.gov, L"cnt.desc");
                ch(L"v_admin_monthly", n.mon, L"label.asc");
            }
        }
        return [this, n, err] { d_ = n; err_ = err; loading_ = false; loaded_ = err.empty(); Invalidate(); };
    }, true);
}

void AdminPage::Do(const wchar_t* fn, const std::string& body) {
    Session s = Session::Get();
    if (!s.IsLoggedIn()) { Toast(Tr("demo_mode"), true); return; }
    std::wstring f = fn;
    Async([this, s, f, body]() -> std::function<void()> {
        ApiResult r = RpcCall(s, f, body);
        return [this, r] { if (r.ok) { Toast(Tr("done")); Load(); } else Toast(r.error, true); };
    }, false);
}

std::vector<const AdminPage::Don*> AdminPage::FDon() const {
    std::wstring q = Lower(Trim(GetText(eDon_)));
    int f = std::max(0, (int)SendMessageW(cFilter_, CB_GETCURSEL, 0, 0));
    if (f > 5) f = 0;
    std::vector<const Don*> v;
    for (auto& d : d_.don) {
        if (*kFilterKeys[f] && d.status != kFilterKeys[f]) continue;
        if (!q.empty() && Lower(d.title).find(q) == std::wstring::npos && Lower(d.donor).find(q) == std::wstring::npos &&
            Lower(d.id).find(q) == std::wstring::npos) continue;
        v.push_back(&d);
    }
    return v;
}

std::vector<const AdminPage::Usr*> AdminPage::FUsr() const {
    std::wstring q = Lower(Trim(GetText(eUsr_)));
    std::vector<const Usr*> v;
    for (auto& u : d_.usr) {
        if (!q.empty() && Lower(u.name).find(q) == std::wstring::npos && Lower(u.email).find(q) == std::wstring::npos &&
            Lower(u.phone).find(q) == std::wstring::npos) continue;
        v.push_back(&u);
    }
    return v;
}

// ===================================================================== export (CSV, UTF-8 with BOM, formula-injection safe)
void AdminPage::Export() {
    wchar_t path[MAX_PATH] = L"sanad-report.csv";
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = GetAncestor(hwnd_, GA_ROOT);
    ofn.lpstrFilter = L"CSV (*.csv)\0*.csv\0";
    ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH; ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&ofn)) return;

    std::string o = "\xEF\xBB\xBF";
    auto cell = [](std::wstring t) {
        if (!t.empty() && wcschr(L"=+-@", t[0])) t = L"'" + t;
        std::wstring q = L"\"";
        for (wchar_t c : t) { if (c == L'"') q += L'"'; q += c; }
        q += L'"';
        return ToUtf8(q);
    };
    auto line = [&](std::initializer_list<std::wstring> cells) {
        bool first = true;
        for (auto& c : cells) { if (!first) o += ","; first = false; o += cell(c); }
        o += "\r\n";
    };
    const char* sk[7] = { "s_users", "s_don", "s_avail", "s_pend_don", "s_req", "s_pend_req", "st_completed" };
    line({ Tr("reports"), L"" });
    for (int i = 0; i < 7; ++i) line({ Tr(sk[i]), std::to_wstring(d_.st[i]) });
    line({ L"" });
    line({ Tr("chart_cat"), L"" });
    for (auto& p : d_.cat) line({ CatText(p.first), std::to_wstring(p.second) });
    line({ L"" });
    line({ Tr("chart_gov"), L"" });
    for (auto& p : d_.gov) line({ GovName(p.first), std::to_wstring(p.second) });
    line({ L"" });
    line({ Tr("chart_month"), L"" });
    for (auto& p : d_.mon) line({ p.first, std::to_wstring(p.second) });

    std::ofstream f(path, std::ios::binary);
    if (!f) { Toast(L"Cannot write file", true); return; }
    f.write(o.data(), (std::streamsize)o.size());
    Toast(Tr("exported"));
}

// ===================================================================== actions
void AdminPage::OnHit(int id) {
    if (id == kExport) { Export(); return; }
    if (id == kLogout) { if (onNavigate) onNavigate(PageId::Logout, L""); return; }
    if (id >= kMore && id < kMore + 3) { exp_[id - kMore] = !exp_[id - kMore]; Invalidate(); return; }
    if (id >= kDonRow && id < kDonRow + 1000) { auto f = FDon(); size_t i = id - kDonRow; if (i < f.size()) selDon_ = f[i]->id; Invalidate(); return; }
    if (id >= kReqRow && id < kReqRow + 1000) { size_t i = id - kReqRow; if (i < d_.req.size()) selReq_ = d_.req[i].id; Invalidate(); return; }
    if (id >= kUsrRow && id < kUsrRow + 1000) { auto f = FUsr(); size_t i = id - kUsrRow; if (i < f.size()) selUsr_ = f[i]->id; Invalidate(); return; }

    const Don* dn = nullptr; for (auto& d : d_.don) if (d.id == selDon_) dn = &d;
    const Req* rq = nullptr; for (auto& r : d_.req) if (r.id == selReq_) rq = &r;
    const Usr* us = nullptr; for (auto& u : d_.usr) if (u.id == selUsr_) us = &u;
    auto ask = [&] { return Confirm(Tr("confirm_action")); };

    switch (id) {
    case kDonView: if (dn && onNavigate) onNavigate(PageId::DonationDetails, dn->id); break;
    case kDonApprove: if (dn && ask()) Do(L"admin_set_donation_status", IdStatus(dn->id, "available")); break;
    case kDonReject: if (dn && ask()) Do(L"admin_set_donation_status", IdStatus(dn->id, "rejected")); break;
    case kDonDelete: if (dn && ask()) Do(L"admin_delete_donation", "{\"p_id\":" + JStr(dn->id) + "}"); break;
    case kReqView: if (rq && onNavigate) onNavigate(PageId::DonationDetails, rq->donationId); break;
    case kReqAccept: if (rq && ask()) Do(L"admin_set_request_status", IdStatus(rq->id, "accepted")); break;
    case kReqReject: if (rq && ask()) Do(L"admin_set_request_status", IdStatus(rq->id, "rejected")); break;
    case kReqDone: if (rq && ask()) Do(L"admin_set_request_status", IdStatus(rq->id, "completed")); break;
    case kUsrView:
        if (us) {
            std::wstring m = us->name + L"\n" + us->email + L"\n" + us->phone + L"\n" + Tr("col_regdate") + L": " + DateOnly(us->date) +
                L"\n" + Tr("col_acc_status") + L": " + StatusText(us->blocked ? L"blocked" : L"active");
            MessageBoxW(GetAncestor(hwnd_, GA_ROOT), m.c_str(), L"Sanad", MB_OK | MB_ICONINFORMATION | (Loc::IsRtl() ? MB_RTLREADING | MB_RIGHT : 0));
        }
        break;
    case kUsrBlock:
        if (us && us->id == Session::Get().userId) { Toast(Tr("no_self_block"), true); break; }
        if (us && ask()) Do(L"admin_set_user_blocked", "{\"p_id\":" + JStr(us->id) + ",\"p_blocked\":true}");
        break;
    case kUsrUnblock: if (us && ask()) Do(L"admin_set_user_blocked", "{\"p_id\":" + JStr(us->id) + ",\"p_blocked\":false}"); break;
    }
}

// ===================================================================== drawing
float AdminPage::TableMore(Graphics& g, float x, float y, float w, const std::vector<TCol>& cols, std::vector<TRow> rows,
    int sel, int idBase, int moreId, bool expanded) {
    size_t total = rows.size(), lim = expanded ? 200 : 6;
    if (rows.size() > lim) rows.resize(lim);
    float b = Table(g, x, y, w, cols, rows, sel, idBase, Tr("no_rows"));
    if (total > 6) {
        Btn(g, moreId, RectF(x + w / 2 - S(90), b + S(10), S(180), S(38)), nullptr, Tr(expanded ? "show_less" : "show_more"), 1);
        b += S(58);
    }
    return b;
}

void AdminPage::HBars(Graphics& g, RectF r, const std::wstring& title, Chart d, Color c, bool gov) {
    Card(g, r);
    P_.Txt(g, title, *fH2_, Theme::Text, RectF(r.X + S(18), r.Y + S(12), r.Width - S(36), S(30)), 0);
    if (d.empty()) { P_.Txt(g, Tr("no_data"), *fBody_, Theme::Muted, RectF(r.X, r.Y + S(70), r.Width, S(40)), 1); return; }
    std::sort(d.begin(), d.end(), [](const std::pair<std::wstring, int>& a, const std::pair<std::wstring, int>& b) { return a.second > b.second; });
    if (d.size() > 6) d.resize(6);
    int mx = std::max(1, d[0].second);
    float rowH = S(38), y0 = r.Y + S(58), labW = S(104), numW = S(44);
    for (size_t i = 0; i < d.size(); ++i) {
        float ly = y0 + i * rowH;
        P_.Txt(g, gov ? GovName(d[i].first) : CatText(d[i].first), *fSmall_, Theme::Text, RectF(r.X + S(18), ly, labW, rowH), 0);
        RectF tr(r.X + S(18) + labW + S(6), ly + S(12), r.Width - S(36) - labW - numW - S(12), S(14));
        P_.FillRR(g, tr, S(7), Theme::Bg);
        P_.FillRR(g, RectF(tr.X, tr.Y, std::max(S(14), tr.Width * d[i].second / mx), tr.Height), S(7), c);
        P_.Txt(g, std::to_wstring(d[i].second), *fSmallB_, Theme::Text, RectF(tr.GetRight() + S(6), ly, numW, rowH), 0);
    }
}

namespace {
    const wchar_t* MonthShort(int m) {
        static const wchar_t* en[12] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };
        static const wchar_t* ar[12] = { L"\u064A\u0646\u0627\u064A\u0631", L"\u0641\u0628\u0631\u0627\u064A\u0631", L"\u0645\u0627\u0631\u0633", L"\u0623\u0628\u0631\u064A\u0644", L"\u0645\u0627\u064A\u0648", L"\u064A\u0648\u0646\u064A\u0648", L"\u064A\u0648\u0644\u064A\u0648", L"\u0623\u063A\u0633\u0637\u0633", L"\u0633\u0628\u062A\u0645\u0628\u0631", L"\u0623\u0643\u062A\u0648\u0628\u0631", L"\u0646\u0648\u0641\u0645\u0628\u0631", L"\u062F\u064A\u0633\u0645\u0628\u0631" };
        static const wchar_t* fr[12] = { L"janv.", L"f\u00E9vr.", L"mars", L"avr.", L"mai", L"juin", L"juil.", L"ao\u00FBt", L"sept.", L"oct.", L"nov.", L"d\u00E9c." };
        if (m < 1 || m > 12) return L"";
        return Loc::Current() == Lang::Ar ? ar[m - 1] : Loc::Current() == Lang::Fr ? fr[m - 1] : en[m - 1];
    }
}

void AdminPage::VBars(Graphics& g, RectF r, const std::wstring& title, const Chart& d, Color c) {
    Card(g, r);
    P_.Txt(g, title, *fH2_, Theme::Text, RectF(r.X + S(18), r.Y + S(12), r.Width - S(36), S(30)), 0);
    if (d.empty()) { P_.Txt(g, Tr("no_data"), *fBody_, Theme::Muted, RectF(r.X, r.Y + S(70), r.Width, S(40)), 1); return; }
    size_t n = std::min<size_t>(d.size(), 12), from = d.size() - n;
    int mx = 1;
    for (size_t i = 0; i < n; ++i) mx = std::max(mx, d[from + i].second);
    int top = ((mx + 2) / 3) * 3;                                   // axis maximum: a multiple of 3 so the 3 grid lines are whole numbers
    float ax = r.X + S(18), aw = r.Width - S(36), axisW = S(30), base = r.Y + r.Height - S(42), topY = r.Y + S(70);
    for (int k = 0; k <= 3; ++k) {                                  // grid + axis numbers
        float gy = base - (base - topY) * k / 3.f;
        FillR(g, RectF(ax + axisW, gy, aw - axisW, k == 0 ? 1.5f : 1.f), k == 0 ? Theme::Border : Theme::Alpha(Theme::Border, 120));
        P_.Txt(g, std::to_wstring(top * k / 3), *fSmall_, Theme::Muted, RectF(ax, gy - S(10), axisW - S(6), S(20)), 2);
    }
    size_t slots = std::max<size_t>(n, 6);                          // few months: bars stay slim instead of filling the card
    float slot = (aw - axisW) / slots, x0 = ax + axisW + (slots - n) * slot / 2, barW = std::min(S(40), slot * 0.58f);
    for (size_t i = 0; i < n; ++i) {
        int v = d[from + i].second;
        float bh = (base - topY) * v / (float)std::max(1, top), cx = x0 + i * slot + slot / 2;
        if (v > 0) P_.FillRR(g, RectF(cx - barW / 2, base - bh, barW, bh), std::min(S(6), std::min(barW, bh) / 2), c);
        P_.Txt(g, std::to_wstring(v), *fSmallB_, Theme::Text, RectF(cx - slot / 2, base - bh - S(22), slot, S(20)), 1);
        const std::wstring& lb = d[from + i].first;                 // "YYYY-MM"
        std::wstring name = lb.size() >= 7 ? MonthShort(_wtoi(lb.substr(5, 2).c_str())) : lb;
        if (n <= 7 && lb.size() >= 7) name += L" " + lb.substr(2, 2);
        P_.Txt(g, name, *fSmall_, Theme::Muted, RectF(cx - slot / 2, base + S(6), slot, S(22)), 1);
    }
}

float AdminPage::DrawBody(Graphics& g, float y) {
    float x = S(32), w = W_ - S(64), gap = S(16);

    // ---- admin profile
    Card(g, RectF(x, y, w, S(100)));
    RectF av(x + S(20), y + S(20), S(60), S(60));
    P_.Circle(g, av, Theme::Deep);
    std::wstring nm = Session::Get().fullName.empty() ? std::wstring(L"Admin") : Session::Get().fullName;
    P_.Txt(g, nm.substr(0, 1), *fH2_, Theme::White, av, 1);
    P_.Txt(g, nm, *fH2_, Theme::Text, RectF(x + S(96), y + S(16), S(420), S(28)), 0);
    P_.Txt(g, Session::Get().email, *fSmall_, Theme::Muted, RectF(x + S(96), y + S(44), S(420), S(20)), 0);
    Pill(g, RectF(x + S(96), y + S(64), S(200), S(30)), Tr("role_admin"), Theme::Gold);
    Btn(g, kLogout, RectF(x + w - S(20) - S(160), y + S(28), S(160), S(44)), L"\xE7E8", Tr("nav_logout"), 2);
    Btn(g, kExport, RectF(x + w - S(20) - S(160) - S(10) - S(210), y + S(28), S(210), S(44)), L"\xE896", Tr("export"), 1, loaded_);
    y += S(100) + S(24);

    if (loading_ && !loaded_) return Notice(g, x, y, w, Tr("loading"));
    if (!err_.empty()) return Notice(g, x, y, w, err_, true);

    // ---- statistics (4 + 3 cards)
    const wchar_t* gl[7] = { L"\xE716", L"\xE734", L"\xE73E", L"\xE823", L"\xE715", L"\xE823", L"\xE735" };
    const char* lk[7] = { "s_users", "s_don", "s_avail", "s_pend_don", "s_req", "s_pend_req", "st_completed" };
    const Color cc[7] = { Theme::Teal, Theme::Gold, Theme::Olive, Theme::Brown, Theme::Teal, Theme::Gold, Theme::Olive };
    float ch = S(88);
    float c4 = (w - 3 * gap) / 4;
    for (int i = 0; i < 4; ++i) Stat(g, RectF(x + i * (c4 + gap), y, c4, ch), gl[i], Tr(lk[i]), std::to_wstring(d_.st[i]), cc[i]);
    y += ch + gap;
    float c3 = (w - 2 * gap) / 3;
    for (int i = 0; i < 3; ++i) Stat(g, RectF(x + i * (c3 + gap), y, c3, ch), gl[4 + i], Tr(lk[4 + i]), std::to_wstring(d_.st[4 + i]), cc[4 + i]);
    y += ch + S(32);

    struct B { int id; const wchar_t* gl; const char* key; int st; bool en; };
    auto row = [&](std::initializer_list<B> bs) {
        float bx = x;
        for (const B& b : bs) { Btn(g, b.id, RectF(bx, y, S(176), S(40)), b.gl, Tr(b.key), b.st, b.en); bx += S(184); }
        y += S(54);
    };
    auto sec = [&](const char* k) { P_.Txt(g, Tr(k), *fH2_, Theme::Teal, RectF(x, y, w, S(32)), 0); y += S(44); };

    // ---- manage donations
    sec("manage_don");
    Field(g, eDon_, RectF(x, y, S(340), S(44)));
    Place(cFilter_, RectF(x + S(356), y + S(2), S(230), S(40)));
    y += S(60);
    auto fd = FDon(); int si = -1;
    for (size_t i = 0; i < fd.size(); ++i) if (fd[i]->id == selDon_) si = (int)i;
    const Don* sd = si >= 0 ? fd[si] : nullptr;
    row({ { kDonView, L"\xE7B3", "view", 1, sd != nullptr },
          { kDonApprove, L"\xE73E", "approve", 0, sd && sd->status == L"pending" },
          { kDonReject, L"\xE711", "reject", 1, sd && (sd->status == L"pending" || sd->status == L"available") },
          { kDonDelete, L"\xE74D", "delete", 2, sd != nullptr } });
    {
        std::vector<TCol> cols = { { Tr("col_id"), 1.1f }, { Tr("col_name"), 2.6f }, { Tr("col_donor"), 2.f }, { Tr("col_cat"), 1.8f },
                                   { Tr("col_qty"), 1.f }, { Tr("col_date"), 1.5f }, { Tr("col_status"), 1.5f } };
        std::vector<TRow> rows;
        for (auto* p : fd) rows.push_back({ { ShortId(p->id), p->title, p->donor.empty() ? std::wstring(L"-") : p->donor, CatText(p->cat), p->qty,
            DateOnly(p->date), StatusText(p->status) }, 6, StatusColor(p->status) });
        y = TableMore(g, x, y, w, cols, rows, si, kDonRow, kMore, exp_[0]) + S(36);
    }

    // ---- manage requests
    sec("manage_req");
    int ri = -1;
    for (size_t i = 0; i < d_.req.size(); ++i) if (d_.req[i].id == selReq_) ri = (int)i;
    const Req* sr = ri >= 0 ? &d_.req[ri] : nullptr;
    row({ { kReqView, L"\xE7B3", "view", 1, sr != nullptr },
          { kReqAccept, L"\xE73E", "accept", 0, sr && sr->status == L"pending" },
          { kReqReject, L"\xE711", "reject", 1, sr && sr->status == L"pending" },
          { kReqDone, L"\xE73E", "mark_completed", 0, sr && sr->status == L"accepted" } });
    {
        std::vector<TCol> cols = { { Tr("col_req_id"), 1.1f }, { Tr("col_name"), 2.8f }, { Tr("col_beneficiary"), 2.2f },
                                   { Tr("col_req_qty"), 1.8f }, { Tr("col_req_date"), 1.5f }, { Tr("col_status"), 1.5f } };
        std::vector<TRow> rows;
        for (auto& p : d_.req) rows.push_back({ { ShortId(p.id), p.title, p.who.empty() ? std::wstring(L"-") : p.who, p.qty, DateOnly(p.date),
            StatusText(p.status) }, 5, StatusColor(p.status) });
        y = TableMore(g, x, y, w, cols, rows, ri, kReqRow, kMore + 1, exp_[1]) + S(36);
    }

    // ---- manage users
    sec("manage_users");
    Field(g, eUsr_, RectF(x, y, S(340), S(44)));
    y += S(60);
    auto fu = FUsr(); int ui = -1;
    for (size_t i = 0; i < fu.size(); ++i) if (fu[i]->id == selUsr_) ui = (int)i;
    const Usr* su = ui >= 0 ? fu[ui] : nullptr;
    row({ { kUsrView, L"\xE7B3", "view_user", 1, su != nullptr },
          { kUsrBlock, L"\xE72E", "block", 2, su && !su->blocked },
          { kUsrUnblock, L"\xE73E", "unblock", 0, su && su->blocked } });
    {
        std::vector<TCol> cols = { { Tr("col_user_id"), 1.1f }, { Tr("col_fullname"), 2.f }, { Tr("col_email"), 2.6f },
                                   { Tr("col_phone"), 1.8f }, { Tr("col_regdate"), 1.5f }, { Tr("col_acc_status"), 1.5f } };
        std::vector<TRow> rows;
        for (auto* p : fu) rows.push_back({ { ShortId(p->id), p->name, p->email, p->phone, DateOnly(p->date),
            StatusText(p->blocked ? L"blocked" : L"active") }, 5, StatusColor(p->blocked ? L"blocked" : L"active") });
        y = TableMore(g, x, y, w, cols, rows, ui, kUsrRow, kMore + 2, exp_[2]) + S(36);
    }

    // ---- reports & statistics
    sec("reports");
    float rows = (float)std::min<size_t>(6, std::max(d_.cat.size(), d_.gov.size()));
    float ph = std::max(S(270), S(78) + rows * S(38) + S(24));          // card height follows the number of bars (no big empty cards)
    HBars(g, RectF(x, y, c3, ph), Tr("chart_cat"), d_.cat, Theme::Teal, false);
    HBars(g, RectF(x + c3 + gap, y, c3, ph), Tr("chart_gov"), d_.gov, Theme::Gold, true);
    VBars(g, RectF(x + 2 * (c3 + gap), y, c3, ph), Tr("chart_month"), d_.mon, Theme::Olive);
    return y + ph;
}
