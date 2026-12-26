#include "Common.h"
#include "Rest.h"
#include <cstdio>
#include <cwchar>

namespace {
    std::wstring Base() { return std::wstring(Config::SupabaseUrl); }

    std::wstring Hdr(const std::wstring& token) {
        // New-style "sb_publishable_..." keys are not JWTs: send them in `apikey` only. Legacy anon keys (eyJ...) also go in Authorization.
        bool newKey = wcsncmp(Config::SupabaseAnonKey, L"sb_", 3) == 0;
        std::wstring h = L"apikey: " + std::wstring(Config::SupabaseAnonKey) + L"\r\n";
        if (!token.empty()) h += L"Authorization: Bearer " + token + L"\r\n";
        else if (!newKey) h += L"Authorization: Bearer " + std::wstring(Config::SupabaseAnonKey) + L"\r\n";
        return h + L"Accept: application/json\r\n";
    }
    std::wstring SessTok(const Session& s) { return s.accessToken; }

    std::wstring ErrText(const HttpResponse& r) {
        if (!r.error.empty()) return r.error;
        std::wstring b = Utf8ToW(r.body.data(), r.body.size());
        for (const wchar_t* k : { L"\"message\"", L"\"msg\"", L"\"error_description\"" }) {
            size_t p = b.find(k);
            if (p == std::wstring::npos) continue;
            p = b.find(L':', p); if (p == std::wstring::npos) continue;
            p = b.find(L'"', p); if (p == std::wstring::npos) continue;
            std::wstring out;
            for (size_t q = p + 1; q < b.size() && b[q] != L'"'; ++q) {
                if (b[q] == L'\\' && q + 1 < b.size()) ++q;
                out += b[q];
            }
            if (!out.empty()) return out;
        }
        return L"HTTP " + std::to_wstring(r.status);
    }

    ApiResult Wrap(const HttpResponse& r, bool keepRaw = false) {
        ApiResult a;
        a.status = r.status;
        a.ok = r.Ok();
        if (!a.ok) { a.error = ErrText(r); return a; }
        a.rows = ParseJsonRows(r.body);
        if (keepRaw) a.raw = Utf8ToW(r.body.data(), r.body.size());
        return a;
    }
}

std::string ToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string u((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &u[0], n, nullptr, nullptr);
    return u;
}

std::string JStr(const std::wstring& w) {
    std::string u = ToUtf8(w), o = "\"";
    for (unsigned char c : u) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; sprintf_s(b, "\\u%04x", (unsigned)c); o += b; }
            else o += (char)c;
        }
    }
    return o + "\"";
}

std::wstring UrlEnc(const std::wstring& w) {
    std::string u = ToUtf8(w);
    static const wchar_t* hex = L"0123456789ABCDEF";
    std::wstring out;
    for (unsigned char c : u) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.' || c == '~')
            out += (wchar_t)c;
        else { out += L'%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

ApiResult RestGet(const Session& s, const std::wstring& pq, int limit) {
    std::wstring url = Base() + L"/rest/v1/" + pq;
    if (limit > 0) url += L"&limit=" + std::to_wstring(limit);
    return Wrap(HttpRequest(L"GET", url, Hdr(SessTok(s))));
}

ApiResult RestSend(const Session& s, const std::wstring& method, const std::wstring& pq, const std::string& json) {
    return Wrap(HttpRequest(method, Base() + L"/rest/v1/" + pq,
        Hdr(SessTok(s)) + L"Content-Type: application/json\r\nPrefer: return=minimal\r\n", json));
}

ApiResult RpcCall(const Session& s, const std::wstring& fn, const std::string& json) {
    return Wrap(HttpRequest(L"POST", Base() + L"/rest/v1/rpc/" + fn,
        Hdr(SessTok(s)) + L"Content-Type: application/json\r\n", json), true);
}

ApiResult AuthCall(const std::wstring& method, const std::wstring& path, const std::string& json, const std::wstring& token) {
    return Wrap(HttpRequest(method, Base() + L"/auth/v1/" + path, Hdr(token) + L"Content-Type: application/json\r\n", json), true);
}

ApiResult StorageUpload(const Session& s, const std::wstring& objectPath, const std::string& bytes, const std::wstring& mime) {
    return Wrap(HttpRequest(L"POST", Base() + L"/storage/v1/object/" + objectPath,
        Hdr(SessTok(s)) + L"Content-Type: " + mime + L"\r\nx-upsert: true\r\n", bytes, 30000));
}
