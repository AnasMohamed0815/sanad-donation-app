// Validate.h - input validation shared by Login / Register
#pragma once
#include <cwctype>
#include <string>
#include <windows.h>

namespace Val {
    inline bool Email(const std::wstring& e) {
        if (e.empty() || e.size() > 120) return false;
        size_t at = e.find(L'@');
        if (at == std::wstring::npos || at == 0 || e.find(L'@', at + 1) != std::wstring::npos) return false;
        size_t dot = e.find(L'.', at);
        if (dot == std::wstring::npos || dot == at + 1 || dot + 1 >= e.size()) return false;
        for (wchar_t c : e) if (iswspace(c)) return false;
        return true;
    }
    inline bool Phone(const std::wstring& p) {
        if (p.size() < 7 || p.size() > 20) return false;
        for (wchar_t c : p) if (!(iswdigit(c) || c == L'+' || c == L'-' || c == L' ' || c == L'(' || c == L')')) return false;
        return true;
    }
    inline bool StrongPw(const std::wstring& p) {
        bool l = false, d = false;
        for (wchar_t c : p) { if (iswalpha(c)) l = true; if (iswdigit(c)) d = true; }
        return p.size() >= 8 && p.size() <= 64 && l && d;
    }

    // Arabic-Indic (U+0660..) and Persian (U+06F0..) digits -> ASCII digits
    inline std::wstring Digits(std::wstring s) {
        for (auto& c : s) {
            if (c >= 0x0660 && c <= 0x0669) c = L'0' + (c - 0x0660);
            else if (c >= 0x06F0 && c <= 0x06F9) c = L'0' + (c - 0x06F0);
        }
        return s;
    }
    // Egyptian mobile: 01[0125]xxxxxxxx (also accepts +20 / 0020 prefixes, spaces and dashes). Returns the normalised number.
    inline bool EgPhone(const std::wstring& in, std::wstring& out) {
        std::wstring d;
        for (wchar_t c : Digits(in)) if (c != L' ' && c != L'-') d += c;
        if (d.rfind(L"+20", 0) == 0) d = L"0" + d.substr(3);
        else if (d.rfind(L"0020", 0) == 0) d = L"0" + d.substr(4);
        if (d.size() != 11 || d[0] != L'0' || d[1] != L'1') return false;
        if (!(d[2] == L'0' || d[2] == L'1' || d[2] == L'2' || d[2] == L'5')) return false;
        for (wchar_t c : d) if (c < L'0' || c > L'9') return false;
        out = d;
        return true;
    }
    inline bool IsLetterOrMark(wchar_t c) {
        WORD t1 = 0, t3 = 0;
        GetStringTypeW(CT_CTYPE1, &c, 1, &t1);
        GetStringTypeW(CT_CTYPE3, &c, 1, &t3);
        return (t1 & C1_ALPHA) != 0 || (t3 & C3_NONSPACING) != 0;
    }
    // Full name: 2+ words, letters (any script) / ' / - only, 3..80 characters.
    inline bool PersonName(const std::wstring& n) {
        if (n.size() < 3 || n.size() > 80) return false;
        int words = 0; bool inWord = false;
        for (wchar_t c : n) {
            if (c == L' ') { inWord = false; continue; }
            if (!(IsLetterOrMark(c) || c == L'\'' || c == L'-' || c == L'.')) return false;
            if (!inWord) { ++words; inWord = true; }
        }
        return words >= 2;
    }
}
