// Tiny parser for PostgREST responses: an array of FLAT objects. Nested values are skipped.
#pragma once
#include <map>
#include <string>
#include <vector>
#include <windows.h>

using JsonRow = std::map<std::wstring, std::wstring>;

inline std::wstring Utf8ToW(const char* p, size_t n) {
    if (!n) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, p, (int)n, nullptr, 0);
    std::wstring w((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, p, (int)n, &w[0], len);
    return w;
}

namespace json_detail {
    inline void Ws(const std::wstring& s, size_t& i) { while (i < s.size() && iswspace(s[i])) ++i; }

    inline std::wstring Str(const std::wstring& s, size_t& i) {   // s[i] == '"'
        std::wstring r; ++i;
        while (i < s.size() && s[i] != L'"') {
            if (s[i] == L'\\' && i + 1 < s.size()) {
                ++i;
                switch (s[i]) {
                case L'n': r += L'\n'; break;
                case L't': r += L'\t'; break;
                case L'r': break;
                case L'u': if (i + 4 < s.size()) { r += (wchar_t)wcstoul(s.substr(i + 1, 4).c_str(), nullptr, 16); i += 4; } break;
                default: r += s[i];
                }
            }
            else r += s[i];
            ++i;
        }
        ++i;
        return r;
    }

    inline void Skip(const std::wstring& s, size_t& i) {
        if (i >= s.size()) return;
        if (s[i] == L'"') { Str(s, i); return; }
        if (s[i] == L'{' || s[i] == L'[') {
            int d = 0;
            while (i < s.size()) {
                if (s[i] == L'"') { Str(s, i); continue; }
                if (s[i] == L'{' || s[i] == L'[') ++d;
                else if (s[i] == L'}' || s[i] == L']') { if (--d == 0) { ++i; return; } }
                ++i;
            }
            return;
        }
        while (i < s.size() && s[i] != L',' && s[i] != L'}' && s[i] != L']') ++i;
    }
}

inline std::vector<JsonRow> ParseJsonRows(const std::vector<char>& body) {
    using namespace json_detail;
    std::vector<JsonRow> rows;
    if (body.empty()) return rows;
    std::wstring s = Utf8ToW(body.data(), body.size());
    size_t i = 0; Ws(s, i);
    if (i >= s.size() || s[i] != L'[') return rows;
    ++i;
    while (true) {
        Ws(s, i);
        if (i >= s.size() || s[i] == L']') break;
        if (s[i] != L'{') { ++i; continue; }
        ++i;
        JsonRow row;
        while (true) {
            Ws(s, i);
            if (i >= s.size()) break;
            if (s[i] == L'}') { ++i; break; }
            if (s[i] != L'"') { ++i; continue; }
            std::wstring key = Str(s, i);
            Ws(s, i); if (i < s.size() && s[i] == L':') ++i;
            Ws(s, i); if (i >= s.size()) break;
            if (s[i] == L'"') row[key] = Str(s, i);
            else if (s[i] == L'{' || s[i] == L'[') Skip(s, i);
            else {
                size_t st = i; Skip(s, i);
                std::wstring v = s.substr(st, i - st);
                while (!v.empty() && iswspace(v.back())) v.pop_back();
                if (v == L"null") v.clear();
                row[key] = v;
            }
        }
        rows.push_back(std::move(row));
    }
    return rows;
}