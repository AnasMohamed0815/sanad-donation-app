// DonationsApi.h - search / filter / sort / paginate donations (Supabase PostgREST, or demo data when not logged in)
#pragma once
#include "AppCore.h"
#include <string>
#include <vector>

constexpr int kPageSize = 8;

struct DonationQuery {
    std::wstring search, category, governorate, area, status;   // "" = no filter
    int sort = 0;   // 0 newest, 1 oldest, 2 qty high->low, 3 qty low->high, 4 name A-Z, 5 expiry soonest
    int page = 0;   // zero based
};

struct DonationItem {
    std::wstring id, title, category, governorate, area, city, imageUrl, status, expiry, createdAt;
    int quantity = 0;
    std::vector<char> image;     // downloaded bytes (may be empty)
};

struct DonationPage {
    bool ok = false;
    std::wstring error;
    int total = 0;               // total rows matching the filters (all pages)
    std::vector<DonationItem> items;
};

// Blocking calls: run them on a worker thread.
DonationPage SearchDonations(const Session& s, const DonationQuery& q);
std::vector<std::wstring> LoadAreas(const Session& s, const std::wstring& governorateKey);