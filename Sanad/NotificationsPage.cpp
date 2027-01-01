#include "NotificationsPage.h"

using namespace Gdiplus;

namespace { enum { kTab = 10, kMarkAll = 20, kClearAll = 21, kMark = 2000, kDel = 4000 }; }

void NotificationsPage::Load() {
    loading_ = true; error_.clear(); Invalidate();
    Session s = Session::Get();
    Async([this, s]() -> std::function<void()> {
        std::vector<N> v;
        std::wstring err;
        if (!s.IsLoggedIn()) {
            const wchar_t* t[] = { L"Request accepted", L"New donation nearby", L"Welcome to Sanad", L"Donation expires soon", L"Request received", L"Thank you!" };
            const wchar_t* m[] = { L"Your request for 'Warm winter blankets' was accepted.", L"Someone donated 'Kids winter jackets' in your area.",
                L"Thanks for joining. Share what you don't need and brighten someone's day.", L"Your food donation expires in 2 days.",
                L"A user requested 'Rice & pasta pack'.", L"Your donation was marked as received. Thank you for giving!" };
            const wchar_t* ty[] = { L"success", L"donation", L"system", L"warning", L"request", L"success" };
            for (int i = 0; i < 6; ++i) {
                N n; n.id = L"n-" + std::to_wstring(i + 1); n.title = t[i]; n.msg = m[i]; n.type = ty[i];
                n.date = L"2026-11-1" + std::to_wstring(i % 4) + L"T0" + std::to_wstring(8 + i) + L":30:00"; n.read = i >= 3;
                v.push_back(n);
            }
        }
        else if (!IsUuidStr(s.userId)) err = L"Invalid session.";
        else {
            ApiResult r = RestGet(s, L"notifications?select=id,title,message,type,is_read,created_at&user_id=eq." + s.userId +
                L"&order=created_at.desc", 100);
            if (!r.ok) err = r.error;
            for (auto& x : r.rows) {
                N n; n.id = x[L"id"]; n.title = x[L"title"]; n.msg = x[L"message"]; n.type = x[L"type"];
                n.date = x[L"created_at"]; n.read = x[L"is_read"] == L"true";
                v.push_back(n);
            }
        }
        return [this, v, err] { items_ = v; error_ = err; loading_ = false; Invalidate(); };
    }, true);
}

void NotificationsPage::Act(int kind, const std::wstring& id) {
    auto apply = [this, kind, id] {
        switch (kind) {
        case 0: for (auto& n : items_) if (n.id == id) n.read = true; break;
        case 1: items_.erase(std::remove_if(items_.begin(), items_.end(), [&](const N& n) { return n.id == id; }), items_.end()); break;
        case 2: for (auto& n : items_) n.read = true; break;
        case 3: items_.clear(); break;
        }
        Invalidate();
    };
    Session s = Session::Get();
    if (!s.IsLoggedIn()) { apply(); return; }                     // demo: change the local copy only
    std::wstring uid = UrlEnc(s.userId), eid = UrlEnc(id);
    Async([this, s, kind, uid, eid, apply]() -> std::function<void()> {
        ApiResult r;
        const std::string readBody = "{\"is_read\":true}";
        if (kind == 0) r = RestSend(s, L"PATCH", L"notifications?id=eq." + eid, readBody);
        else if (kind == 1) r = RestSend(s, L"DELETE", L"notifications?id=eq." + eid, "");
        else if (kind == 2) r = RestSend(s, L"PATCH", L"notifications?user_id=eq." + uid + L"&is_read=eq.false", readBody);
        else r = RestSend(s, L"DELETE", L"notifications?user_id=eq." + uid, "");
        return [this, r, apply] { if (r.ok) apply(); else Toast(r.error, true); };
    }, false);
}

void NotificationsPage::OnHit(int id) {
    if (id >= kTab && id < kTab + 3) { tab_ = id - kTab; scrollY_ = 0; Invalidate(); return; }
    if (id == kMarkAll) { Act(2, L""); return; }
    if (id == kClearAll) { if (Confirm(Tr("clear_confirm"))) Act(3, L""); return; }
    if (id >= kDel && id < kDel + 1000) { size_t i = id - kDel; if (i < items_.size()) Act(1, items_[i].id); return; }
    if (id >= kMark && id < kMark + 1000) { size_t i = id - kMark; if (i < items_.size()) Act(0, items_[i].id); return; }
}

float NotificationsPage::DrawBody(Graphics& g, float y) {
    float x = S(32), w = W_ - S(64);
    int unread = 0;
    for (auto& n : items_) if (!n.read) ++unread;

    // counter
    P_.Icon(g, L"\xE7E7", *fIconL_, Theme::Gold, RectF(x, y, S(30), S(34)));
    P_.Txt(g, Loc::T("notif_counter", std::to_wstring(unread), std::to_wstring(items_.size())),
        *fH2_, Theme::Text, RectF(x + S(40), y, w - S(40), S(34)), 0);
    y += S(50);

    // tabs + bulk buttons
    float tabsEnd = Tabs(g, kTab, x, y, { Tr("tab_all"), Tr("tab_unread"), Tr("tab_read") }, tab_);
    float bw = S(200);
    bool sameRow = tabsEnd + S(16) <= x + w - 2 * bw - S(10);       // otherwise the buttons go to their own row (no overlap)
    float by = sameRow ? y : y + S(54);
    Btn(g, kClearAll, RectF(x + w - bw, by, bw, S(42)), L"\xE74D", Tr("clear_all"), 2, !items_.empty());
    Btn(g, kMarkAll, RectF(x + w - 2 * bw - S(10), by, bw, S(42)), L"\xE73E", Tr("mark_all_read"), 1, unread > 0);
    y += (sameRow ? S(42) : S(96)) + S(20);

    if (loading_) return Notice(g, x, y, w, Tr("loading"));
    if (!error_.empty()) return Notice(g, x, y, w, error_, true);

    int shown = 0;
    float ch = S(108), rb = S(330);
    for (size_t i = 0; i < items_.size() && i < 100; ++i) {
        const N& n = items_[i];
        if ((tab_ == 1 && n.read) || (tab_ == 2 && !n.read)) continue;
        ++shown;
        RectF r(x, y, w, ch);
        Card(g, r);
        if (!n.read) P_.FillRR(g, RectF(x, y + S(14), S(5), ch - S(28)), S(2.5f), Theme::Gold);

        Color tc = n.type == L"success" ? Theme::Olive : n.type == L"warning" ? Theme::Danger :
            n.type == L"request" ? Theme::Teal : n.type == L"donation" ? Theme::Gold : Theme::Brown;
        RectF ic(x + S(20), y + (ch - S(52)) / 2, S(52), S(52));
        P_.Circle(g, ic, Theme::Alpha(tc, 40));
        P_.Icon(g, n.type == L"success" ? L"\xE73E" : n.type == L"warning" ? L"\xE7BA" : L"\xE7E7", *fIconL_, tc, ic);

        float tx = x + S(88), tw = w - S(88) - rb - S(16);
        P_.Txt(g, n.title, *fBodyB_, Theme::Text, RectF(tx, y + S(14), tw, S(26)), 0);
        P_.Txt(g, n.msg, *fBody_, Theme::Muted, RectF(tx, y + S(42), tw, S(52)), 0, true);

        float rx = x + w - rb - S(18);
        Pill(g, RectF(rx, y + S(12), S(120), S(30)), n.read ? Tr("read_lbl") : Tr("unread_lbl"), n.read ? Theme::Muted : Theme::Gold);
        P_.Txt(g, DateTimeShort(n.date), *fSmall_, Theme::Muted, RectF(rx + S(120), y + S(12), rb - S(120), S(30)), 2);
        float by = y + ch - S(50);
        Btn(g, kDel + (int)i, RectF(rx + rb - S(120), by, S(120), S(36)), L"\xE74D", Tr("delete"), 2);
        Btn(g, kMark + (int)i, RectF(rx + rb - S(120) - S(160) - S(8), by, S(160), S(36)), L"\xE73E", Tr("mark_read"), 1, !n.read);
        y += ch + S(12);
    }
    if (shown == 0) return Notice(g, x, y, w, Tr("no_notif"));
    return y;
}
