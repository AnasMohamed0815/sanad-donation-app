#include "Common.h"
#include "DonationsApi.h"
#include "Http.h"
#include "Json.h"
#include <cwctype>
#include <set>

namespace {
    std::wstring RestBase() { return std::wstring(Config::SupabaseUrl) + L"/rest/v1/"; }

    std::wstring AuthHeaders(const Session& s, const std::wstring& extra) {
        std::wstring tok = s.accessToken.empty() ? std::wstring(Config::SupabaseAnonKey) : s.accessToken;
        return L"apikey: " + std::wstring(Config::SupabaseAnonKey) + L"\r\nAuthorization: Bearer " + tok +
            L"\r\nAccept: application/json\r\n" + extra;
    }

    std::wstring UrlEncode(const std::wstring& w) {
        if (w.empty()) return L"";
        int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
        std::string u((size_t)n, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &u[0], n, nullptr, nullptr);
        static const wchar_t* hex = L"0123456789ABCDEF";
        std::wstring out;
        for (unsigned char c : u) {
            if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.' || c == '~')
                out += (wchar_t)c;
            else { out += L'%'; out += hex[c >> 4]; out += hex[c & 15]; }
        }
        return out;
    }

    // Remove every character that has a special meaning in a PostgREST filter, then trim and cap the length.
    std::wstring SanitizeSearch(const std::wstring& in) {
        std::wstring out;
        for (wchar_t c : in) if (!wcschr(L"*,()%\\\":&#=+;<>", c) && c >= 32) out += c;
        size_t a = out.find_first_not_of(L' '), b = out.find_last_not_of(L' ');
        out = (a == std::wstring::npos) ? L"" : out.substr(a, b - a + 1);
        if (out.size() > 60) out.resize(60);
        return out;
    }

    bool OneOf(const std::wstring& v, std::initializer_list<const wchar_t*> list) {
        for (auto* s : list) if (v == s) return true;
        return false;
    }
    bool IsCategory(const std::wstring& v) { return OneOf(v, { L"food", L"clothes", L"books", L"furniture", L"blankets", L"appliances", L"other" }); }
    bool IsStatus(const std::wstring& v) { return OneOf(v, { L"available", L"reserved", L"completed" }); }

    bool Download(const std::wstring& url, std::vector<char>& out) {
        if (url.rfind(L"https://", 0) != 0) return false;
        HttpResponse r = HttpRequest(L"GET", url, L"Accept: image/*\r\n", "", 8000);   // no Supabase credentials sent
        if (!r.Ok()) return false;
        out = std::move(r.body);
        return true;
    }

    int TotalFromRange(const std::wstring& cr) {
        size_t p = cr.find(L'/');
        return p == std::wstring::npos ? 0 : _wtoi(cr.c_str() + p + 1);
    }

    // ------------------------------------------------------------------ demo data (used when nobody is logged in)
    std::wstring Pad2(int v) { return (v < 10 ? L"0" : L"") + std::to_wstring(v); }

    std::wstring DatePlus(int days) {
        SYSTEMTIME st; GetLocalTime(&st);
        FILETIME ft; SystemTimeToFileTime(&st, &ft);
        ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
        u.QuadPart += (ULONGLONG)days * 864000000000ULL;
        ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
        FileTimeToSystemTime(&ft, &st);
        return std::to_wstring(st.wYear) + L"-" + Pad2(st.wMonth) + L"-" + Pad2(st.wDay);
    }

    const std::vector<DonationItem>& DemoAll() {
        static const std::vector<DonationItem> all = [] {
            struct Tpl { const wchar_t* title; const wchar_t* cat; int qty; };
            static const Tpl t[18] = {
                { L"Rice & pasta pack", L"food", 10 },{ L"Fresh bread box", L"food", 20 },
                { L"Canned beans carton", L"food", 6 },{ L"Kids winter jackets", L"clothes", 8 },
                { L"Men's shoes (size 42)", L"clothes", 3 },{ L"School uniform set", L"clothes", 5 },
                { L"Children's story books", L"books", 12 },{ L"Primary school supplies", L"books", 15 },
                { L"University textbooks", L"books", 9 },{ L"Wooden dining table", L"furniture", 1 },
                { L"Kids bed with mattress", L"furniture", 2 },{ L"Sofa set (3 pieces)", L"furniture", 1 },
                { L"Warm winter blankets", L"blankets", 6 },{ L"Wool blankets", L"blankets", 10 },
                { L"Double blanket", L"blankets", 4 },{ L"Washing machine", L"appliances", 1 },
                { L"Microwave oven", L"appliances", 1 },{ L"Electric heater", L"appliances", 2 } };
            struct Place { const wchar_t* gov; const wchar_t* area; };
            static const Place p[8] = { { L"Cairo", L"Nasr City" },{ L"Cairo", L"Maadi" },{ L"Giza", L"Dokki" },{ L"Giza", L"Haram" },
                                        { L"Alexandria", L"Smouha" },{ L"Alexandria", L"Miami" },{ L"Qalyubia", L"Shubra El Kheima" },{ L"Dakahlia", L"Mansoura" } };
            std::vector<DonationItem> v;
            for (int i = 0; i < 24; ++i) {
                DonationItem d;
                d.id = L"demo-" + std::to_wstring(i + 1);
                d.title = t[i % 18].title; d.category = t[i % 18].cat; d.quantity = t[i % 18].qty + (i / 18) * 2;
                d.governorate = p[i % 8].gov; d.area = p[i % 8].area;
                int m = i % 7;
                d.status = m == 5 ? L"reserved" : m == 6 ? L"completed" : L"available";
                if (d.category == L"food") d.expiry = DatePlus(1 + (i * 3) % 21);
                d.createdAt = L"2026-11-" + Pad2(i + 1);
                v.push_back(std::move(d));
            }
            return v;
            }();
        return all;
    }

    std::wstring Lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }

    DonationPage DemoSearch(const DonationQuery& q) {
        std::wstring term = Lower(SanitizeSearch(q.search));
        std::vector<const DonationItem*> r;
        for (const auto& d : DemoAll()) {
            if (!q.category.empty() && d.category != q.category) continue;
            if (!q.governorate.empty() && d.governorate != q.governorate) continue;
            if (!q.area.empty() && d.area != q.area) continue;
            if (!q.status.empty() && d.status != q.status) continue;
            if (!term.empty() && Lower(d.title).find(term) == std::wstring::npos && Lower(d.area).find(term) == std::wstring::npos) continue;
            r.push_back(&d);
        }
        std::sort(r.begin(), r.end(), [&](const DonationItem* a, const DonationItem* b) {
            switch (q.sort) {
            case 1: return a->createdAt < b->createdAt;
            case 2: return a->quantity > b->quantity;
            case 3: return a->quantity < b->quantity;
            case 4: return a->title < b->title;
            case 5: { bool ea = a->expiry.empty(), eb = b->expiry.empty(); if (ea != eb) return eb; return a->expiry < b->expiry; }
            default: return a->createdAt > b->createdAt;
            }
            });
        DonationPage out; out.ok = true; out.total = (int)r.size();
        size_t from = (size_t)q.page * kPageSize;
        for (size_t i = from; i < r.size() && i < from + kPageSize; ++i) out.items.push_back(*r[i]);
        return out;
    }
}

DonationPage SearchDonations(const Session& s, const DonationQuery& q)
{
    if (!s.IsLoggedIn()) return DemoSearch(q);

    DonationPage out;
    std::wstring url = RestBase() + L"donations?select=id,title,category,quantity,governorate,area,city,image_url,status,expiry_date,created_at";
    if (IsCategory(q.category)) url += L"&category=eq." + q.category;
    if (IsStatus(q.status))     url += L"&status=eq." + q.status;
    if (!q.governorate.empty()) url += L"&governorate=eq." + UrlEncode(q.governorate);
    if (!q.area.empty())        url += L"&area=eq." + UrlEncode(q.area);
    std::wstring term = SanitizeSearch(q.search);
    if (!term.empty()) {
        std::wstring e = UrlEncode(term);
        url += L"&or=(title.ilike.*" + e + L"*,area.ilike.*" + e + L"*)";
    }
    switch (q.sort) {
    case 1: url += L"&order=created_at.asc"; break;
    case 2: url += L"&order=quantity.desc,created_at.desc"; break;
    case 3: url += L"&order=quantity.asc,created_at.desc"; break;
    case 4: url += L"&order=title.asc"; break;
    case 5: url += L"&order=expiry_date.asc.nullslast,created_at.desc"; break;
    default: url += L"&order=created_at.desc"; break;
    }

    int from = std::max(0, q.page) * kPageSize;
    std::wstring extra = L"Prefer: count=exact\r\nRange-Unit: items\r\nRange: " + std::to_wstring(from) + L"-" +
        std::to_wstring(from + kPageSize - 1) + L"\r\n";
    HttpResponse r = HttpRequest(L"GET", url, AuthHeaders(s, extra));

    if (r.status == 416) { out.ok = true; out.total = TotalFromRange(r.contentRange); return out; }  // page past the end
    if (r.status != 200 && r.status != 206) { out.error = r.error.empty() ? L"HTTP " + std::to_wstring(r.status) : r.error; return out; }

    out.total = TotalFromRange(r.contentRange);
    for (auto& row : ParseJsonRows(r.body)) {
        DonationItem d;
        d.id = row[L"id"]; d.title = row[L"title"]; d.category = row[L"category"];
        d.governorate = row[L"governorate"]; d.area = row[L"area"]; d.city = row[L"city"];
        d.imageUrl = row[L"image_url"]; d.status = row[L"status"]; d.expiry = row[L"expiry_date"];
        d.createdAt = row[L"created_at"]; d.quantity = _wtoi(row[L"quantity"].c_str());
        if (!d.imageUrl.empty()) Download(d.imageUrl, d.image);
        out.items.push_back(std::move(d));
    }
    out.ok = true;
    return out;
}

std::vector<std::wstring> LoadAreas(const Session& s, const std::wstring& gov)
{
    std::set<std::wstring> uniq;
    if (!s.IsLoggedIn()) {
        for (const auto& d : DemoAll()) if (d.governorate == gov && !d.area.empty()) uniq.insert(d.area);
    }
    else {
        std::wstring url = RestBase() + L"donations?select=area&area=not.is.null&governorate=eq." + UrlEncode(gov) +
            L"&order=area.asc&limit=1000";
        HttpResponse r = HttpRequest(L"GET", url, AuthHeaders(s, L""));
        if (r.Ok()) for (auto& row : ParseJsonRows(r.body)) if (!row[L"area"].empty()) uniq.insert(row[L"area"]);
    }
    return std::vector<std::wstring>(uniq.begin(), uniq.end());
}