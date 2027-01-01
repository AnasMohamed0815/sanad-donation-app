// Auth.h - Supabase Auth (sign in / sign up / refresh / password recovery) + "Remember me" storage (Windows DPAPI).
// The Auth* functions are BLOCKING: call them from a worker thread. ApplyAuth must run on the UI thread.
#pragma once
#include <string>
#include "AppCore.h"

struct AuthData {
    bool ok = false;
    bool needConfirm = false;            // sign-up worked but the e-mail must be confirmed first
    const char* errKey = nullptr;        // Loc key for a friendly error (preferred) ...
    std::wstring error;                  // ... or raw server text
    std::wstring userId, token, refresh, email, name, lang, theme;   // lang: "ar" | "en" | "fr" (from the profile)
    bool admin = false;
};

AuthData AuthSignIn(const std::wstring& email, const std::wstring& password);
AuthData AuthRefresh(const std::wstring& refreshToken);
AuthData AuthSignUp(const std::wstring& email, const std::wstring& password, const std::wstring& name, const std::wstring& phone,
    const std::wstring& governorateKey, const std::wstring& area, const std::wstring& lang);
bool     AuthRecover(const std::wstring& email);

// Password reset WITHOUT a web page: Supabase e-mails a numeric code, the app verifies it and sets the new password.
struct ResetResult { bool ok = false; const char* errKey = nullptr; std::wstring error; };
int         AuthSendRecoveryCode(const std::wstring& email);                                   // HTTP status: 200 ok, 429 too often, 0 network
ResetResult AuthResetPassword(const std::wstring& email, const std::wstring& code, const std::wstring& newPassword);
void     ApplyAuth(const AuthData& d);                  // fills Session::Get() and the UI language (UI thread only)

void RememberSave(const std::wstring& email, const std::wstring& refreshToken);   // encrypted with DPAPI (current Windows user only)
bool RememberLoad(std::wstring& email, std::wstring& refreshToken);
void RememberClear();
