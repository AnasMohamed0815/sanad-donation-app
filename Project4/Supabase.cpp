#include "Common.h"
#include "Supabase.h"
#include "Http.h"
#include "Json.h"

namespace {
    std::wstring RestBase() { return std::wstring(Config::SupabaseUrl) + L"/rest/v1/"; }

    std::wstring AuthHeaders(const Session& s, bool count) {
        std::wstring tok = s.accessToken.empty() ? std::wstring(Config::SupabaseAnonKey) : s.accessToken;
        std::wstring h = L"apikey: " + std::wstring(Config::SupabaseAnonKey) +
            L"\r\nAuthorization: Bearer " + tok + L"\r\nAccept: application/json\r\n";
        if (count) h += L"Prefer: count=exact\r\nRange-Unit: items\r\nRange: 0-0\r\n";
        return h;
    }

    // Row Level Security decides what the user may see; this only protects the URL we build.
    bool IsUuid(const std::wstring& s) {
        if (s.size() != 36) return false;
        for (wchar_t c : s) if (!(iswxdigit(c) || c == L'-')) return false;
        return true;
    }

    // Count rows through the Content-Range header ("0-0/42") without downloading them.
    int Count(const Session& s, const std::wstring& query) {
        HttpResponse r = HttpRequest(L"GET", RestBase() + query + L"&select=id", AuthHeaders(s, true));
        if (r.status != 200 && r.status != 206) return -1;
        size_t p = r.contentRange.find(L'/');
        return p == std::wstring::npos ? -1 : _wtoi(r.contentRange.c_str() + p + 1);
    }

    bool Download(const std::wstring& url, std::vector<char>& out) {
        if (url.rfind(L"https://", 0) != 0) return false;
        // No Supabase credentials are sent: images come from public storage / CDN URLs.
        HttpResponse r = HttpRequest(L"GET", url, L"Accept: image/*\r\n", "", 8000);
        if (!r.Ok()) return false;
        out = std::move(r.body);
        return true;
    }

    DashboardData Demo() {
        DashboardData d;
        d.ok = true; d.fullName = L"NORA";
        d.available = 128; d.myDonations = 7; d.myRequests = 3; d.completed = 21; d.unread = 3;
        auto add = [&](const wchar_t* t, const wchar_t* c, int q, const wchar_t* city) {
            Donation x; x.id = L"demo"; x.title = t; x.category = c; x.quantity = q; x.city = city; d.latest.push_back(x);
            };
        add(L"Warm winter blankets", L"blankets", 5, L"Cairo, Nasr City");
        add(L"Children's story books", L"books", 12, L"Giza, Dokki");
        add(L"Rice & canned food box", L"food", 8, L"Alexandria");
        add(L"Men's winter jackets", L"clothes", 4, L"Cairo, Maadi");
        add(L"Wooden dining table", L"furniture", 1, L"Cairo, Heliopolis");
        add(L"School bags & stationery", L"books", 10, L"Giza, Haram");
        return d;
    }
}

DashboardData LoadDashboard(const Session& s)
{
    if (!s.IsLoggedIn()) return Demo();

    DashboardData d;
    if (!IsUuid(s.userId)) { d.error = L"Invalid session."; return d; }
    const std::wstring uid = s.userId;

    d.available = Count(s, L"donations?status=eq.available");
    d.myDonations = Count(s, L"donations?donor_id=eq." + uid);
    d.myRequests = Count(s, L"requests?requester_id=eq." + uid);
    d.completed = Count(s, L"donations?donor_id=eq." + uid + L"&status=eq.completed");
    d.unread = std::max(0, Count(s, L"notifications?user_id=eq." + uid + L"&is_read=eq.false"));
    if (d.available < 0 && d.myDonations < 0) { d.error = L"offline"; return d; }

    HttpResponse p = HttpRequest(L"GET", RestBase() + L"profiles?id=eq." + uid + L"&select=full_name,avatar_url&limit=1",
        AuthHeaders(s, false));
    if (p.Ok()) {
        auto rows = ParseJsonRows(p.body);
        if (!rows.empty()) { d.fullName = rows[0][L"full_name"]; d.avatarUrl = rows[0][L"avatar_url"]; }
    }
    if (d.fullName.empty()) d.fullName = s.fullName;
    if (!d.avatarUrl.empty()) Download(d.avatarUrl, d.avatar);

    HttpResponse l = HttpRequest(L"GET",
        RestBase() + L"donations?select=id,title,category,quantity,city,image_url&status=eq.available&order=created_at.desc&limit=8",
        AuthHeaders(s, false));
    if (l.Ok()) {
        for (auto& row : ParseJsonRows(l.body)) {
            Donation x;
            x.id = row[L"id"]; x.title = row[L"title"]; x.category = row[L"category"];
            x.city = row[L"city"]; x.imageUrl = row[L"image_url"];
            x.quantity = _wtoi(row[L"quantity"].c_str());
            if (!x.imageUrl.empty()) Download(x.imageUrl, x.image);
            d.latest.push_back(std::move(x));
        }
    }
    d.ok = true;
    return d;
}