#include "Common.h"
#include <wincrypt.h>
#include "Auth.h"
#include "Loc.h"
#include "Settings.h"
#include "Rest.h"

#pragma comment(lib, "crypt32.lib")

namespace {
    bool IsUuid(const std::wstring& s) {
        if (s.size() != 36) return false;
        for (wchar_t c : s) if (!(iswxdigit(c) || c == L'-')) return false;
        return true;
    }

    // First "key":"value" string found in `json` (after the object named `after`, if given). The auth reply is one object, not a row array.
    std::wstring JGet(const std::wstring& j, const std::wstring& key, const std::wstring& after = L"") {
        size_t from = 0;
        if (!after.empty()) { from = j.find(L"\"" + after + L"\""); if (from == std::wstring::npos) return L""; }
        std::wstring k = L"\"" + key + L"\"";
        size_t p = j.find(k, from);
        if (p == std::wstring::npos) return L"";
        p = j.find(L':', p + k.size());
        if (p == std::wstring::npos) return L"";
        ++p;
        while (p < j.size() && iswspace(j[p])) ++p;
        if (p >= j.size() || j[p] != L'"') return L"";
        std::wstring out;
        for (size_t q = p + 1; q < j.size() && j[q] != L'"'; ++q) {
            if (j[q] == L'\\' && q + 1 < j.size()) ++q;
            out += j[q];
        }
        return out;
    }

    void Wipe(std::string& s) { if (!s.empty()) SecureZeroMemory(&s[0], s.size()); }

    AuthData Fail(const char* key) { AuthData d; d.errKey = key; return d; }

    // Turns a successful token reply into AuthData and loads the profile with the new token.
    AuthData FromToken(const ApiResult& r) {
        AuthData d;
        d.token = JGet(r.raw, L"access_token");
        d.refresh = JGet(r.raw, L"refresh_token");
        d.userId = JGet(r.raw, L"id", L"user");
        d.email = JGet(r.raw, L"email", L"user");
        if (d.token.empty() || !IsUuid(d.userId)) return Fail("login_failed");

        Session tmp; tmp.userId = d.userId; tmp.accessToken = d.token;
        ApiResult p = RestGet(tmp, L"profiles?select=full_name,role,is_blocked,preferred_language,theme&id=eq." + d.userId, 1);
        if (p.ok && !p.rows.empty()) {
            JsonRow& x = p.rows[0];
            if (x[L"is_blocked"] == L"true") {
                AuthCall(L"POST", L"logout", "", d.token);               // do not leave a live session behind
                return Fail("acct_blocked");
            }
            d.name = x[L"full_name"]; d.admin = x[L"role"] == L"admin"; d.lang = x[L"preferred_language"]; d.theme = x[L"theme"];
        }
        d.ok = true;
        return d;
    }

    AuthData FromError(const ApiResult& r) {
        AuthData d;
        if (r.error.find(L"not confirmed") != std::wstring::npos) return Fail("email_unconfirmed");
        if (r.status == 400 || r.status == 401 || r.status == 422) return Fail("login_failed");
        d.error = r.error;
        return d;
    }
}

AuthData AuthSignIn(const std::wstring& email, const std::wstring& password) {
    std::string body = "{\"email\":" + JStr(email) + ",\"password\":" + JStr(password) + "}";
    ApiResult r = AuthCall(L"POST", L"token?grant_type=password", body);
    Wipe(body);
    return r.ok ? FromToken(r) : FromError(r);
}

AuthData AuthRefresh(const std::wstring& refreshToken) {
    std::string body = "{\"refresh_token\":" + JStr(refreshToken) + "}";
    ApiResult r = AuthCall(L"POST", L"token?grant_type=refresh_token", body);
    Wipe(body);
    return r.ok ? FromToken(r) : FromError(r);
}

AuthData AuthSignUp(const std::wstring& email, const std::wstring& password, const std::wstring& name, const std::wstring& phone,
    const std::wstring& gov, const std::wstring& area, const std::wstring& lang) {
    std::string body = "{\"email\":" + JStr(email) + ",\"password\":" + JStr(password) + ",\"data\":{\"full_name\":" + JStr(name) +
        ",\"phone\":" + JStr(phone) + ",\"governorate\":" + JStr(gov) + ",\"area\":" + JStr(area) +
        ",\"preferred_language\":" + JStr(lang) + "}}";
    ApiResult r = AuthCall(L"POST", L"signup", body);
    Wipe(body);
    if (!r.ok) {
        AuthData d;
        if (r.error.find(L"already") != std::wstring::npos) d.errKey = "email_exists";
        else d.error = r.error;
        return d;
    }
    if (r.raw.find(L"\"access_token\"") != std::wstring::npos) return FromToken(r);   // e-mail confirmation is switched off
    AuthData d; d.ok = true; d.needConfirm = true; d.email = email;
    return d;
}

bool AuthRecover(const std::wstring& email) {
    return AuthCall(L"POST", L"recover", "{\"email\":" + JStr(email) + "}").ok;
}

int AuthSendRecoveryCode(const std::wstring& email) {
    ApiResult r = AuthCall(L"POST", L"recover", "{\"email\":" + JStr(email) + "}");
    return r.ok ? 200 : (int)r.status;
}

ResetResult AuthResetPassword(const std::wstring& email, const std::wstring& code, const std::wstring& pw) {
    ResetResult out;
    ApiResult v = AuthCall(L"POST", L"verify", "{\"type\":\"recovery\",\"email\":" + JStr(email) + ",\"token\":" + JStr(code) + "}");
    std::wstring token = v.ok ? JGet(v.raw, L"access_token") : L"";
    if (token.empty()) {
        if (v.ok || v.status == 400 || v.status == 401 || v.status == 403 || v.status == 404 || v.status == 410 || v.status == 422) out.errKey = "reset_code_bad";
        else out.error = v.error;
        return out;
    }
    std::string body = "{\"password\":" + JStr(pw) + "}";
    ApiResult u = AuthCall(L"PUT", L"user", body, token);        // the verified code gives a short session that may change the password
    Wipe(body);
    if (!u.ok) {
        if (u.error.find(L"different") != std::wstring::npos) out.errKey = "reset_same_pw";
        else out.error = u.error;
        return out;
    }
    AuthCall(L"POST", L"logout", "", token);                      // do not leave that session open
    out.ok = true;
    return out;
}

void ApplyAuth(const AuthData& d) {
    Session& s = Session::Get();
    s.userId = d.userId; s.accessToken = d.token; s.email = d.email; s.fullName = d.name; s.isAdmin = d.admin;
    if (d.lang == L"ar") Loc::Set(Lang::Ar);
    else if (d.lang == L"fr") Loc::Set(Lang::Fr);
    else if (d.lang == L"en") Loc::Set(Lang::En);
    if (AppSettings::theme != AppSettings::ThemeMode::System) {       // the account's saved theme (kept in sync by the Settings page)
        if (d.theme == L"dark") AppSettings::theme = AppSettings::ThemeMode::Dark;
        else if (d.theme == L"light") AppSettings::theme = AppSettings::ThemeMode::Light;
    }
    Theme::Apply(AppSettings::ResolveDark());
    AppSettings::Save();
}

// ---------------------------------------------------------------- Remember me (DPAPI: only this Windows user can decrypt the file)
namespace {
    std::wstring StorePath() {
        wchar_t b[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", b, MAX_PATH);
        if (!n || n >= MAX_PATH) return L"";
        std::wstring dir = std::wstring(b) + L"\\Sanad";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\remember.dat";
    }
}

void RememberSave(const std::wstring& email, const std::wstring& refresh) {
    std::wstring path = StorePath();
    if (path.empty() || refresh.empty()) return;
    std::string plain = ToUtf8(email + L"\n" + refresh);
    DATA_BLOB in = { (DWORD)plain.size(), (BYTE*)plain.data() }, out = {};
    if (CryptProtectData(&in, L"Sanad", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) { DWORD w = 0; WriteFile(f, out.pbData, out.cbData, &w, nullptr); CloseHandle(f); }
        LocalFree(out.pbData);
    }
    Wipe(plain);
}

bool RememberLoad(std::wstring& email, std::wstring& refresh) {
    std::wstring path = StorePath();
    if (path.empty()) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD sz = GetFileSize(f, nullptr), rd = 0;
    if (sz == 0 || sz > 16384) { CloseHandle(f); return false; }
    std::vector<BYTE> buf(sz);
    BOOL ok = ReadFile(f, buf.data(), sz, &rd, nullptr);
    CloseHandle(f);
    if (!ok || rd != sz) return false;
    DATA_BLOB in = { sz, buf.data() }, out = {};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    std::wstring w = Utf8ToW((const char*)out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    size_t nl = w.find(L'\n');
    if (nl == std::wstring::npos) return false;
    email = w.substr(0, nl); refresh = w.substr(nl + 1);
    if (!w.empty()) SecureZeroMemory(&w[0], w.size() * sizeof(wchar_t));
    return !refresh.empty();
}

void RememberClear() {
    std::wstring path = StorePath();
    if (!path.empty()) DeleteFileW(path.c_str());
}
