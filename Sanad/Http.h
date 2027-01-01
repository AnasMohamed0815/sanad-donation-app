#pragma once
#include <string>
#include <vector>
#include <windows.h>

struct HttpResponse {
    DWORD             status = 0;
    std::vector<char> body;
    std::wstring      contentRange;   // e.g. "0-0/42" (used for row counts)
    std::wstring      error;
    bool Ok() const { return status >= 200 && status < 300; }
};

// headers: "Name: value\r\nName2: value2\r\n"
HttpResponse HttpRequest(const std::wstring& method, const std::wstring& url,
    const std::wstring& headers, const std::string& body = "",
    DWORD timeoutMs = 10000);