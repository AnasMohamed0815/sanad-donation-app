#include "ActivityPage.h"

using namespace Gdiplus;

namespace { enum { kTab = 10, kView = 20, kEdit, kCancelDon, kCancelReq, kConfirm, kRow = 1000 }; }

void ActivityPage::Demo(std::vector<Row>& d, std::vector<Row>& r) {
    const wchar_t* t[] = { L"Warm winter blankets", L"Rice & pasta pack", L"Kids winter jackets", L"Children's story books", L"Wooden dining table" };
    const wchar_t* c[] = { L"blankets", L"food", L"clothes", L"books", L"furniture" };
    const wchar_t* st[] = { L"available", L"reserved", L"completed", L"available", L"cancelled" };
    for (int i = 0; i < 5; ++i)
        d.push_back({ L"d-" + std::to_wstring(1001 + i), L"d-" + std::to_wstring(1001 + i), t[i], c[i], std::to_wstring(i + 2),
            L"2026-11-0" + std::to_wstring(i + 1) + L"T10:00:00", st[i], L"" });
    const wchar_t* rs[] = { L"pending", L"accepted", L"received", L"rejected" };
    const wchar_t* who[] = { L"Ahmed Samir", L"Mona Adel", L"Youssef Hany", L"Sara Ali" };
    for (int i = 0; i < 4; ++i)
        r.push_back({ L"r-" + std::to_wstring(2001 + i), L"d-" + std::to_wstring(1001 + i), t[i + 1], c[i + 1], std::to_wstring(i + 1),
            L"2026-11-1" + std::to_wstring(i) + L"T12:00:00", rs[i], who[i] });
}

void ActivityPage::Load() {
    loading_ = true; error_.clear(); sel_ = -1; Invalidate();
    Session s = Session::Get();
    Async([this, s]() -> std::function<void()> {
        std::vector<Row> d, r;
        std::wstring err;
        if (!s.IsLoggedIn()) Demo(d, r);
        else if (!IsUuidStr(s.userId)) err = L"Invalid session.";
        else {
            ApiResult a = RestGet(s, L"donations?select=id,title,category,quantity,status,created_at&donor_id=eq." + s.userId +
                L"&order=created_at.desc", 200);
            ApiResult b = RestGet(s, L"v_requests?select=id,donation_id,donation_title,quantity,status,created_at,donor_name&requester_id=eq." +
                s.userId + L"&order=created_at.desc", 200);
            if (!a.ok) err = a.error; else if (!b.ok) err = b.error;
            for (auto& x : a.rows)
                d.push_back({ x[L"id"], x[L"id"], x[L"title"], x[L"category"], x[L"quantity"], x[L"created_at"], x[L"status"], L"" });
            for (auto& x : b.rows)
                r.push_back({ x[L"id"], x[L"donation_id"], x[L"donation_title"], L"", x[L"quantity"], x[L"created_at"], x[L"status"], x[L"donor_name"] });
        }
        return [this, d, r, err] { don_ = d; req_ = r; error_ = err; loading_ = false; Invalidate(); };
    }, true);
}

std::vector<const ActivityPage::Row*> ActivityPage::View() const {
    std::vector<const Row*> v;
    if (tab_ == 0) for (auto& r : don_) v.push_back(&r);
    else if (tab_ == 1) for (auto& r : req_) v.push_back(&r);
    else for (auto& r : req_) if (r.status == L"accepted" || r.status == L"received" || r.status == L"completed") v.push_back(&r);
    return v;
}

void ActivityPage::Mutate(const wchar_t* fn, const std::wstring& id) {
    Session s = Session::Get();
    if (!s.IsLoggedIn()) { Toast(Tr("demo_mode"), true); return; }
    std::wstring f = fn;
    std::string body = "{\"p_id\":" + JStr(id) + "}";
    Async([this, s, f, body]() -> std::function<void()> {
        ApiResult r = RpcCall(s, f, body);
        return [this, r] { if (r.ok) { Toast(Tr("done")); Load(); } else Toast(r.error, true); };
    }, false);
}

void ActivityPage::OnHit(int id) {
    if (id >= kTab && id < kTab + 3) { tab_ = id - kTab; sel_ = -1; Invalidate(); return; }
    if (id >= kRow) { sel_ = id - kRow; Invalidate(); return; }
    auto v = View();
    if (sel_ < 0 || sel_ >= (int)v.size()) return;
    Row r = *v[sel_];                                   // copy: Load() may replace the vectors
    switch (id) {
    case kView: if (onNavigate) onNavigate(PageId::DonationDetails, r.ref); break;
    case kEdit: if (onNavigate) onNavigate(PageId::AddDonation, L"edit:" + r.id); break;
    case kCancelDon: if (Confirm(Tr("confirm_action"))) Mutate(L"cancel_donation", r.id); break;
    case kCancelReq: if (Confirm(Tr("confirm_action"))) Mutate(L"cancel_request", r.id); break;
    case kConfirm:   if (Confirm(Tr("confirm_action"))) Mutate(L"confirm_received", r.id); break;
    }
}

float ActivityPage::DrawBody(Graphics& g, float y) {
    float x = S(32), w = W_ - S(64), gap = S(16);
    int comp = 0, acc = 0;
    for (auto& d : don_) if (d.status == L"completed") ++comp;
    for (auto& r : req_) if (r.status == L"accepted" || r.status == L"received" || r.status == L"completed") ++acc;

    // statistics cards
    float cw = (w - 3 * gap) / 4, ch = S(92);
    Stat(g, RectF(x, y, cw, ch), L"\xE734", Tr("stat_total_don"), std::to_wstring(don_.size()), Theme::Teal);
    Stat(g, RectF(x + (cw + gap), y, cw, ch), L"\xE716", Tr("stat_total_req"), std::to_wstring(req_.size()), Theme::Gold);
    Stat(g, RectF(x + 2 * (cw + gap), y, cw, ch), L"\xE73E", Tr("stat_accepted"), std::to_wstring(acc), Theme::Olive);
    Stat(g, RectF(x + 3 * (cw + gap), y, cw, ch), L"\xE735", Tr("st_completed"), std::to_wstring(comp), Theme::Brown);
    y += ch + S(24);

    // tabs
    Tabs(g, kTab, x, y, { Tr("st_mydon"), Tr("st_myreq"), Tr("tab_received") }, tab_);
    y += S(42) + S(18);

    auto v = View();
    bool has = sel_ >= 0 && sel_ < (int)v.size();
    const Row* r = has ? v[sel_] : nullptr;

    // action buttons
    float bw = S(176), bx = x;
    auto b = [&](int id, const wchar_t* gl, const char* key, int st, bool en) {
        Btn(g, id, RectF(bx, y, bw, S(42)), gl, Tr(key), st, en); bx += bw + S(10);
    };
    b(kView, L"\xE7B3", "details", 1, has);
    if (tab_ == 0) {
        bool live = has && r->status != L"completed" && r->status != L"cancelled";
        b(kEdit, L"\xE70F", "edit_don", 1, live);
        b(kCancelDon, L"\xE711", "cancel_don", 2, live);
    }
    else if (tab_ == 1) b(kCancelReq, L"\xE711", "cancel_req", 2, has && (r->status == L"pending" || r->status == L"accepted"));
    else b(kConfirm, L"\xE73E", "confirm_recv", 0, has && r->status == L"accepted");
    y += S(42) + S(18);

    if (loading_) return Notice(g, x, y, w, Tr("loading"));
    if (!error_.empty()) return Notice(g, x, y, w, error_, true);

    std::vector<TCol> cols; std::vector<TRow> rows;
    if (tab_ == 0) {
        cols = { { Tr("col_id"), 1.1f }, { Tr("col_name"), 3.f }, { Tr("col_cat"), 2.f }, { Tr("col_qty"), 1.2f }, { Tr("col_date"), 1.6f }, { Tr("col_status"), 1.7f } };
        for (auto* p : v) rows.push_back({ { ShortId(p->id), p->name, CatText(p->cat), p->qty, DateOnly(p->date), StatusText(p->status) }, 5, StatusColor(p->status) });
    }
    else if (tab_ == 1) {
        cols = { { Tr("col_req_id"), 1.1f }, { Tr("col_name"), 3.f }, { Tr("col_req_qty"), 1.8f }, { Tr("col_req_date"), 1.6f }, { Tr("col_status"), 1.7f } };
        for (auto* p : v) rows.push_back({ { ShortId(p->id), p->name, p->qty, DateOnly(p->date), StatusText(p->status) }, 4, StatusColor(p->status) });
    }
    else {
        cols = { { Tr("col_name"), 3.f }, { Tr("col_qty_recv"), 1.8f }, { Tr("col_donor"), 2.2f }, { Tr("col_recv_date"), 1.6f }, { Tr("col_status"), 1.7f } };
        for (auto* p : v) rows.push_back({ { p->name, p->qty, p->who.empty() ? L"-" : p->who, DateOnly(p->date), StatusText(p->status) }, 4, StatusColor(p->status) });
    }
    return Table(g, x, y, w, cols, rows, sel_, kRow, Tr("no_rows"));
}
