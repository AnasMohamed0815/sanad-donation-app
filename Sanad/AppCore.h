#pragma once
#include <string>

// Your real Supabase URL + public anon key live in "Secrets.h" (NOT committed to GitHub: it is in .gitignore).
// Copy Secrets.example.h to Secrets.h and fill it in. Without Secrets.h the app builds with placeholders (demo mode only).
#if __has_include("Secrets.h")
#include "Secrets.h"
#else
namespace Config {
    inline const wchar_t* const SupabaseUrl = L"https://YOUR-PROJECT-REF.supabase.co";
    inline const wchar_t* const SupabaseAnonKey = L"YOUR-PUBLIC-ANON-KEY";   // only the PUBLIC anon key. NEVER the service_role key.
}
#endif

namespace Config {
    inline const wchar_t* const AppVersion = L"1.0.0";
}

// Filled in by the Login page after Supabase Auth succeeds.
struct Session {
    std::wstring userId;        // auth.users.id (UUID)
    std::wstring accessToken;   // JWT returned by /auth/v1/token
    std::wstring fullName;      // optional
    std::wstring email;         // needed to verify the current password
    bool isAdmin = false;       // UI hint only - the server (RLS / RPC) is what really enforces admin rights
    bool IsLoggedIn() const { return !accessToken.empty() && !userId.empty(); }
    static Session& Get() { static Session s; return s; }
};

// Every page the Dashboard can navigate to.
enum class PageId {
    Home, FindDonations, AddDonation, MyActivity,
    Notifications, Profile, Settings, Logout, DonationDetails,
    Admin, Login, Register, RequestDonation, Exit, ResetPassword
};
