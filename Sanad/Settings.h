// Settings.h - user settings kept on this PC (%APPDATA%\Sanad\settings.ini): language, theme, notifications, stay signed in.
#pragma once
#include "Common.h"
#include <winreg.h>
#include "Loc.h"
#include "Theme.h"

#pragma comment(lib, "advapi32.lib")

namespace AppSettings {
    enum class ThemeMode { Light = 0, Dark = 1, System = 2 };

    inline ThemeMode theme = ThemeMode::Light;
    inline bool notifApp = true, notifEmail = true, staySignedIn = true;

    inline std::wstring IniPath() {
        wchar_t b[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", b, MAX_PATH);
        if (!n || n >= MAX_PATH) return L"";
        std::wstring dir = std::wstring(b) + L"\\Sanad";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\settings.ini";
    }

    inline bool SystemIsDark() {          // Windows "app mode" setting
        DWORD v = 1, sz = sizeof(v);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS) return v == 0;
        return false;
    }
    inline bool ResolveDark() { return theme == ThemeMode::Dark || (theme == ThemeMode::System && SystemIsDark()); }

    inline void Save() {
        std::wstring p = IniPath();
        if (p.empty()) return;
        const wchar_t* lang = Loc::Current() == Lang::Ar ? L"ar" : Loc::Current() == Lang::Fr ? L"fr" : L"en";
        WritePrivateProfileStringW(L"Sanad", L"Language", lang, p.c_str());
        WritePrivateProfileStringW(L"Sanad", L"Theme", theme == ThemeMode::Dark ? L"dark" : theme == ThemeMode::System ? L"system" : L"light", p.c_str());
        WritePrivateProfileStringW(L"Sanad", L"NotifApp", notifApp ? L"1" : L"0", p.c_str());
        WritePrivateProfileStringW(L"Sanad", L"NotifEmail", notifEmail ? L"1" : L"0", p.c_str());
        WritePrivateProfileStringW(L"Sanad", L"StaySignedIn", staySignedIn ? L"1" : L"0", p.c_str());
    }

    // Call once at start-up, BEFORE any window is created.
    inline void Load() {
        std::wstring p = IniPath();
        if (!p.empty()) {
            wchar_t b[32];
            GetPrivateProfileStringW(L"Sanad", L"Language", L"en", b, 32, p.c_str());
            Loc::Set(!wcscmp(b, L"ar") ? Lang::Ar : !wcscmp(b, L"fr") ? Lang::Fr : Lang::En);
            GetPrivateProfileStringW(L"Sanad", L"Theme", L"light", b, 32, p.c_str());
            theme = !wcscmp(b, L"dark") ? ThemeMode::Dark : !wcscmp(b, L"system") ? ThemeMode::System : ThemeMode::Light;
            notifApp = GetPrivateProfileIntW(L"Sanad", L"NotifApp", 1, p.c_str()) != 0;
            notifEmail = GetPrivateProfileIntW(L"Sanad", L"NotifEmail", 1, p.c_str()) != 0;
            staySignedIn = GetPrivateProfileIntW(L"Sanad", L"StaySignedIn", 1, p.c_str()) != 0;
        }
        Theme::Apply(ResolveDark());
    }
}
