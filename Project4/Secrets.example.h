// Secrets.example.h  ->  copy this file, rename the copy to  Secrets.h  and put YOUR values.
// Secrets.h is ignored by git, so your keys never reach GitHub.
//
// Supabase dashboard > Project Settings > API:
//   * Project URL        -> SupabaseUrl
//   * anon / public key  -> SupabaseAnonKey   (the public one. NEVER paste the service_role key in a desktop app.)
#pragma once

namespace Config {
    inline const wchar_t* const SupabaseUrl = L"https://YOUR-PROJECT-REF.supabase.co";
    inline const wchar_t* const SupabaseAnonKey = L"YOUR-PUBLIC-ANON-KEY";
}
