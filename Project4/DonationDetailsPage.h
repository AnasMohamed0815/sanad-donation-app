// DonationDetailsPage.h - Page 5: Donation Details
#pragma once
#include "PageBase.h"

class DonationDetailsPage : public PageBase {
public:
    void SetDonation(const std::wstring& id) { id_ = id; }

protected:
    const char* TitleKey() const override { return "title_details"; }
    void  OnOpen() override { Load(); }
    void  OnRefresh() override { Load(); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    struct Det {
        std::wstring id, title, desc, cat, qty, cond, gov, area, city, pickup, avail, expiry, status, created, imageUrl, donorId, donor;
        bool requested = false;
        std::vector<char> img;
    };
    void Load();
    void Report();
    void ShareMenu();
    std::wstring ShareText() const;
    void CopyText(const std::wstring& t);
    void OpenUrl(const std::wstring& url, const std::wstring& fallback = L"");
    bool Pair(Gdiplus::Graphics& g, RectF r, const char* labelKey, const std::wstring& value);

    std::wstring id_, error_;
    bool loading_ = false;
    Det d_;
    std::unique_ptr<Gdiplus::Bitmap> img_;
};
