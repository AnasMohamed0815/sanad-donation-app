#include "DonationDetailsPage.h"
#include "Governorates.h"
#include <shellapi.h>

#pragma comment(lib, "shell32.lib")

using namespace Gdiplus;

namespace { enum { kRequest = 10, kReport, kShare }; }

void DonationDetailsPage::Load() {
    loading_ = true; error_.clear(); Invalidate();
    Session s = Session::Get();
    std::wstring id = id_;
    Async([this, s, id]() -> std::function<void()> {
        Det d; std::wstring err;
        if (!s.IsLoggedIn()) {                                  // demo mode: sample donation, no network
            d.id = id.empty() ? L"d-1001" : id; d.title = L"Warm winter blankets"; d.cat = L"blankets"; d.qty = L"6"; d.cond = L"good";
            d.desc = L"Clean, thick wool blankets. Perfect for the winter. Pick-up is easy from the ground floor.";
            d.gov = L"Cairo"; d.area = L"Nasr City"; d.city = d.area; d.pickup = L"12 Abbas El Akkad St., Nasr City";
            d.avail = L"evening"; d.status = L"available"; d.created = L"2026-11-10T09:00:00"; d.donor = L"Nora";
        }
        else if (!IsUuidStr(id)) err = Tr("not_found");
        else {
            ApiResult r = RestGet(s, L"v_donation_details?select=id,title,description,category,quantity,item_condition,governorate,area,city,"
                L"pickup_location,pickup_availability,expiry_date,status,created_at,image_url,donor_id,donor_name,already_requested&id=eq." + id, 1);
            if (!r.ok) err = r.error;
            else if (r.rows.empty()) err = Tr("not_found");
            else {
                JsonRow& x = r.rows[0];
                d.id = x[L"id"]; d.title = x[L"title"]; d.desc = x[L"description"]; d.cat = x[L"category"]; d.qty = x[L"quantity"];
                d.cond = x[L"item_condition"]; d.gov = x[L"governorate"]; d.area = x[L"area"]; d.city = x[L"city"]; d.pickup = x[L"pickup_location"];
                d.avail = x[L"pickup_availability"]; d.expiry = x[L"expiry_date"]; d.status = x[L"status"]; d.created = x[L"created_at"];
                d.imageUrl = x[L"image_url"]; d.donorId = x[L"donor_id"]; d.donor = x[L"donor_name"];
                d.requested = x[L"already_requested"] == L"true";
                if (d.imageUrl.rfind(L"https://", 0) == 0) {          // public image: no credentials are sent
                    HttpResponse h = HttpRequest(L"GET", d.imageUrl, L"Accept: image/*\r\n", "", 8000);
                    if (h.Ok()) d.img = std::move(h.body);
                }
            }
        }
        return [this, d, err] { d_ = d; error_ = err; img_ = BitmapFromBytes(d.img); loading_ = false; Invalidate(); };
    }, true);
}

std::wstring DonationDetailsPage::ShareText() const {
    std::wstring place = d_.area.empty() ? d_.city : d_.area, where = d_.gov.empty() ? std::wstring() : GovName(d_.gov);
    if (!place.empty()) where += (where.empty() ? L"" : L", ") + place;
    std::wstring t = Tr("share_hdr") + L"\r\n\r\n" + d_.title + L"\r\n" + CatText(d_.cat) + L"  |  " + Tr("avail_qty") + L": " + d_.qty + L"\r\n";
    if (!where.empty()) t += where + L"\r\n";
    if (!d_.pickup.empty()) t += Tr("pickup_loc") + L": " + d_.pickup + L"\r\n";
    t += Tr("col_id") + L": " + ShortId(d_.id) + L"\r\n\r\nSanad";
    return t;
}

void DonationDetailsPage::CopyText(const std::wstring& t) {
    if (!OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t));
    if (hg) {
        memcpy(GlobalLock(hg), t.c_str(), (t.size() + 1) * sizeof(wchar_t));
        GlobalUnlock(hg);
        SetClipboardData(CF_UNICODETEXT, hg);
    }
    CloseClipboard();
    Toast(Tr("copied"));
}

void DonationDetailsPage::OpenUrl(const std::wstring& url, const std::wstring& fallback) {
    HINSTANCE r = ShellExecuteW(GetAncestor(hwnd_, GA_ROOT), L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32 && !fallback.empty()) r = ShellExecuteW(GetAncestor(hwnd_, GA_ROOT), L"open", fallback.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) Toast(Tr("share_failed"), true);
}

// Share button: a menu with WhatsApp, Telegram, Email and Copy.
void DonationDetailsPage::ShareMenu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, 1, Tr("share_whatsapp").c_str());
    AppendMenuW(m, MF_STRING, 2, Tr("share_telegram").c_str());
    AppendMenuW(m, MF_STRING, 3, Tr("share_email").c_str());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 4, Tr("share_copy").c_str());
    POINT pt; GetCursorPos(&pt);
    UINT cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | (Loc::IsRtl() ? (TPM_RIGHTALIGN | TPM_LAYOUTRTL) : 0), pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(m);
    if (!cmd) return;
    std::wstring text = ShareText(), enc = UrlEnc(text);
    switch (cmd) {
    case 1: OpenUrl(L"whatsapp://send?text=" + enc, L"https://wa.me/?text=" + enc); break;               // desktop app, else WhatsApp Web
    case 2: OpenUrl(L"tg://msg?text=" + enc, L"https://t.me/share/url?url=%20&text=" + enc); break;        // Telegram Desktop, else web share
    case 3: OpenUrl(L"mailto:?subject=" + UrlEnc(Tr("share_hdr")) + L"&body=" + enc); break;
    case 4: CopyText(text); break;
    }
}

void DonationDetailsPage::Report() {
    Session s = Session::Get();
    if (!s.IsLoggedIn()) { Toast(Tr("demo_mode"), true); return; }
    if (!Confirm(Tr("report_confirm"))) return;
    std::string body = "{\"p_donation_id\":" + JStr(d_.id) + ",\"p_reason\":\"user_report\"}";
    Async([this, s, body]() -> std::function<void()> {
        ApiResult r = RpcCall(s, L"report_donation", body);
        return [this, r] {
            if (r.ok) Toast(Tr("report_sent"));
            else Toast(r.error.find(L"duplicate") != std::wstring::npos ? Tr("report_dup") : r.error, true);
        };
    }, false);
}

void DonationDetailsPage::OnHit(int id) {
    if (id == kShare) { ShareMenu(); return; }
    if (id == kReport) { Report(); return; }
    if (id == kRequest && onNavigate) onNavigate(PageId::RequestDonation, d_.id);
}

bool DonationDetailsPage::Pair(Graphics& g, RectF r, const char* key, const std::wstring& value) {
    P_.Txt(g, Tr(key), *fSmallB_, Theme::Muted, RectF(r.X, r.Y, r.Width, S(20)), 0);
    P_.Txt(g, value.empty() ? Tr("na") : value, *fBodyB_, Theme::Text, RectF(r.X, r.Y + S(22), r.Width, S(26)), 0);
    return true;
}

float DonationDetailsPage::DrawBody(Graphics& g, float y) {
    float x = S(32), w = W_ - S(64), gap = S(24);
    if (loading_) return Notice(g, x, y, w, Tr("loading"));
    if (!error_.empty()) return Notice(g, x, y, w, error_, true);

    float lw = std::min(S(430), w * 0.4f), rx = x + lw + gap, rw = w - lw - gap, pad = S(26);

    // wrapped description height (clamped) so the card can be sized before drawing
    float descH = S(24);
    if (!d_.desc.empty()) {
        StringFormat sf; RectF b;
        g.MeasureString(d_.desc.c_str(), -1, fBody_.get(), RectF(0, 0, rw - 2 * pad, 10000), &sf, &b);
        descH = std::min(S(170), b.Height + S(6));
    }
    float h = S(104) + 6 * S(58) + S(26) + descH + S(30) + S(50) + S(48);

    // ---------------- left: image card
    RectF ic(x, y, lw, std::min(h, S(470)));
    Card(g, ic);
    RectF pic(ic.X + S(16), ic.Y + S(16), ic.Width - S(32), ic.Height - S(32) - S(46));
    {
        GraphicsState st = g.Save();
        GraphicsPath gp; RectF m = P_.M(pic);
        float rad = S(14), d = rad * 2;
        gp.AddArc(m.X, m.Y, d, d, 180, 90); gp.AddArc(m.GetRight() - d, m.Y, d, d, 270, 90);
        gp.AddArc(m.GetRight() - d, m.GetBottom() - d, d, d, 0, 90); gp.AddArc(m.X, m.GetBottom() - d, d, d, 90, 90); gp.CloseFigure();
        g.SetClip(&gp, CombineModeIntersect);
        if (img_) Painter::DrawCover(g, img_.get(), m);
        else {
            LinearGradientBrush br(m, Theme::Cream, Theme::HoverBg, LinearGradientModeVertical);
            g.FillRectangle(&br, m);
            P_.Icon(g, L"\xE8B9", *fIconL_, Theme::Muted, pic);
        }
        g.Restore(st);
    }
    Pill(g, RectF(ic.X + S(16), ic.GetBottom() - S(50), ic.Width - S(32), S(40)), StatusText(d_.status), StatusColor(d_.status));

    // ---------------- right: details card
    Card(g, RectF(rx, y, rw, h));
    float cx = rx + pad, cw = rw - 2 * pad;
    P_.Txt(g, d_.title, *fTitle_, Theme::Teal, RectF(cx, y + S(14), cw, S(46)), 0);
    Pill(g, RectF(cx, y + S(58), cw, S(34)), CatText(d_.cat), Theme::Gold);

    float colW = (cw - S(24)) / 2, ry = y + S(104);
    std::wstring place = d_.area.empty() ? d_.city : d_.area;
    Pair(g, RectF(cx, ry, colW, S(52)), "col_id", ShortId(d_.id));
    Pair(g, RectF(cx + colW + S(24), ry, colW, S(52)), "avail_qty", d_.qty);
    ry += S(58);
    Pair(g, RectF(cx, ry, colW, S(52)), "lbl_condition", d_.cond.empty() ? L"" : LookupText("cond_", d_.cond));
    Pair(g, RectF(cx + colW + S(24), ry, colW, S(52)), "lbl_donor", d_.donor);
    ry += S(58);
    Pair(g, RectF(cx, ry, colW, S(52)), "lbl_gov", d_.gov.empty() ? L"" : GovName(d_.gov));
    Pair(g, RectF(cx + colW + S(24), ry, colW, S(52)), "area_city", place);
    ry += S(58);
    Pair(g, RectF(cx, ry, colW, S(52)), "pickup_loc", d_.pickup);
    Pair(g, RectF(cx + colW + S(24), ry, colW, S(52)), "lbl_availability", d_.avail.empty() ? L"" : LookupText("avail_", d_.avail));
    ry += S(58);
    Pair(g, RectF(cx, ry, colW, S(52)), "lbl_created", DateOnly(d_.created));
    Pair(g, RectF(cx + colW + S(24), ry, colW, S(52)), "lbl_expiry", d_.expiry);
    ry += S(58);
    Pair(g, RectF(cx, ry, colW, S(52)), "lbl_dstatus", StatusText(d_.status));
    ry += S(58);

    P_.Txt(g, Tr("lbl_desc"), *fSmallB_, Theme::Muted, RectF(cx, ry, cw, S(20)), 0);
    P_.Txt(g, d_.desc.empty() ? Tr("na") : d_.desc, *fBody_, Theme::Text, RectF(cx, ry + S(22), cw, descH), 0, true);

    // ---------------- actions
    Session& s = Session::Get();
    bool demo = !s.IsLoggedIn(), mine = !demo && !d_.donorId.empty() && d_.donorId == s.userId;
    const char* why = nullptr;
    if (mine) why = "why_own"; else if (d_.status != L"available") why = "why_unavail"; else if (d_.requested) why = "why_requested";
    float by = y + h - S(24) - S(50), bw = std::min(S(220), (cw - 2 * S(10)) / 3);
    Btn(g, kRequest, RectF(cx, by, bw, S(50)), L"\xE716", Tr("request_don"), 0, why == nullptr);
    Btn(g, kReport, RectF(cx + bw + S(10), by, bw, S(50)), L"\xE7BA", Tr("report_don"), 2, !mine);
    Btn(g, kShare, RectF(cx + 2 * (bw + S(10)), by, bw, S(50)), L"\xE72D", Tr("share_don"), 1);
    if (why) P_.Txt(g, Tr(why), *fSmall_, Theme::Muted, RectF(cx, by - S(26), cw, S(22)), 0);
    return y + h;
}
