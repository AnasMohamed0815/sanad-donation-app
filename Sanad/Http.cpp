#include "Common.h"
#include "Http.h"
#include <winhttp.h>

namespace {
    constexpr size_t kMaxBody = 6u * 1024 * 1024;   // refuse responses above 6 MB

    struct Handle {
        HINTERNET h;
        explicit Handle(HINTERNET x = nullptr) : h(x) {}
        ~Handle() { if (h) WinHttpCloseHandle(h); }
        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;
        operator HINTERNET() const { return h; }
        bool ok() const { return h != nullptr; }
    };

    HINTERNET SharedSession() {
        static HINTERNET s = WinHttpOpen(L"Sanad/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        return s;
    }
}

HttpResponse HttpRequest(const std::wstring& method, const std::wstring& url,
    const std::wstring& headers, const std::string& body, DWORD timeoutMs)
{
    HttpResponse res;
    wchar_t host[256] = {}, path[2048] = {}, extra[2048] = {};
    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;   uc.dwHostNameLength = _countof(host);
    uc.lpszUrlPath = path;    uc.dwUrlPathLength = _countof(path);
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = _countof(extra);

    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) {
        res.error = L"Only valid HTTPS URLs are allowed.";
        return res;
    }
    HINTERNET ses = SharedSession();
    if (!ses) { res.error = L"WinHttpOpen failed."; return res; }
    WinHttpSetTimeouts(ses, (int)timeoutMs, (int)timeoutMs, (int)timeoutMs, (int)timeoutMs);

    Handle con(WinHttpConnect(ses, host, uc.nPort, 0));
    if (!con.ok()) { res.error = L"Connect failed."; return res; }

    std::wstring full = std::wstring(path) + extra;
    Handle req(WinHttpOpenRequest(con, method.c_str(), full.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!req.ok()) { res.error = L"OpenRequest failed."; return res; }

    if (!headers.empty())
        WinHttpAddRequestHeaders(req, headers.c_str(), (DWORD)-1L,
            WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

    BOOL ok = WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(),
        (DWORD)body.size(), (DWORD)body.size(), 0);
    if (ok) ok = WinHttpReceiveResponse(req, nullptr);
    if (!ok) { res.error = L"Network error " + std::to_wstring(GetLastError()); return res; }

    DWORD status = 0, sz = sizeof(status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
    res.status = status;

    wchar_t cr[128] = {}; DWORD crLen = sizeof(cr);
    if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CUSTOM, L"Content-Range", cr, &crLen, WINHTTP_NO_HEADER_INDEX))
        res.contentRange = cr;

    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0) break;
        if (res.body.size() + avail > kMaxBody) { res.error = L"Response too large."; res.body.clear(); break; }
        size_t old = res.body.size();
        res.body.resize(old + avail);
        DWORD rd = 0;
        if (!WinHttpReadData(req, res.body.data() + old, avail, &rd)) { res.body.resize(old); break; }
        res.body.resize(old + rd);
    }
    return res;
}