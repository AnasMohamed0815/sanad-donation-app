#pragma once
#include "AppCore.h"
#include <string>
#include <vector>

struct Donation {
    std::wstring id, title, category, city, imageUrl;
    int quantity = 0;
    std::vector<char> image;        // downloaded bytes (may be empty)
};

struct DashboardData {
    bool ok = false;
    std::wstring error, fullName, avatarUrl;
    int available = -1, myDonations = -1, myRequests = -1, completed = -1, unread = 0;
    std::vector<char> avatar;
    std::vector<Donation> latest;
};

// Blocking call - run it on a worker thread. If not logged in it returns demo data.
DashboardData LoadDashboard(const Session& s);